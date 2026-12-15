/*
  Simple DirectMedia Layer
  Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/
#include "SDL_internal.h"

#ifdef SDL_VIDEO_DRIVER_XBOX360

// Original Xbox video: one display whose modes follow the dashboard's video
// settings, and one full-screen window that owns the console's Direct3D 8
// device. The device is published as a window property for titles that render
// with D3D8 directly; the window framebuffer (SDL's software renderer and
// window surfaces) is copied into its back buffer and presented.

#include "../../events/SDL_events_c.h"
#include "../../events/SDL_keyboard_c.h"
#include "../SDL_pixels_c.h"
#include "SDL_xbox360video.h"

#define XBOX360VID_DRIVER_NAME "xbox360"

static void XBOX360_AddMode(SDL_VideoDisplay *display, int w, int h, UINT hz, DWORD flags)
{
    SDL_DisplayMode mode;
    SDL_DisplayModeData *data = (SDL_DisplayModeData *)SDL_malloc(sizeof(*data));
    if (!data) {
        return;
    }
    data->present_flags = flags;
    data->refresh_rate = hz;

    SDL_zero(mode);
    mode.w = w;
    mode.h = h;
    mode.refresh_rate = (float)hz;
    mode.format = SDL_PIXELFORMAT_XRGB8888;
    mode.internal = data;
    if (!SDL_AddFullscreenDisplayMode(display, &mode)) {
        SDL_free(data);
    }
}

static bool XBOX360_GetDisplayModes(SDL_VideoDevice *_this, SDL_VideoDisplay *display)
{
    XVIDEO_MODE VideoMode;
    SDL_DisplayMode mode;

    XMemSet(&VideoMode, 0, sizeof(XVIDEO_MODE));
    XGetVideoMode(&VideoMode);

    // These are common across all modes
    mode.format = SDL_PIXELFORMAT_ARGB8888;
    mode.w = VideoMode.dwDisplayWidth;
    mode.h = VideoMode.dwDisplayHeight;

    /* Cap advertised modes at 720p: a 1080p ARGB8888 back buffer plus depth is
       16.6 MB against 10 MB of EDRAM, so CreateDevice fails with E_OUTOFMEMORY. */
    if (mode.w > 1280 || mode.h > 720) {
        mode.w = 1280;
        mode.h = 720;
    }
    mode.refresh_rate = (int)VideoMode.RefreshRate;

    XBOX360_AddMode(display, mode.w, mode.h, 60, 0);

    return true;
}

static bool XBOX360_VideoInit(SDL_VideoDevice *_this)
{
    SDL_VideoData *data = _this->internal;
    SDL_VideoDisplay display;
    SDL_DisplayMode mode;
    SDL_DisplayModeData *modedata;

    data->d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!data->d3d) {
        return SDL_SetError("Direct3DCreate8 failed");
    }

    modedata->refresh_rate = 60;

    SDL_zero(mode);
    mode.w = 1280;
    mode.h = 720;
    mode.refresh_rate = (float)modedata->refresh_rate;
    mode.format = SDL_PIXELFORMAT_XRGB8888;
    mode.internal = modedata;

    SDL_zero(display);
    display.name = "Xbox 360";
    display.desktop_mode = mode;
    if (!SDL_AddVideoDisplay(&display, false)) {
        SDL_free(modedata);
        return false;
    }

    return true;
}

static void XBOX360_VideoQuit(SDL_VideoDevice *_this)
{
    SDL_VideoData *data = _this->internal;

    if (data->d3d) {
        IDirect3D9_Release(data->d3d);
        data->d3d = NULL;
    }
}

bool XBOX360_ApplyWindowMode(SDL_VideoDevice *_this, SDL_Window *window)
{
    SDL_VideoData *data = _this->internal;
    SDL_WindowData *wdata = window->internal;
    SDL_VideoDisplay *display = SDL_GetVideoDisplayForWindow(window);
    const SDL_DisplayMode *mode = (window->current_fullscreen_mode.w && window->current_fullscreen_mode.internal)
                                      ? &window->current_fullscreen_mode
                                      : &display->desktop_mode;
    const SDL_DisplayModeData *modedata = mode->internal;
    D3DPRESENT_PARAMETERS *pp = &wdata->present;
    HRESULT hr;

    SDL_zerop(pp);
    pp->BackBufferWidth = (UINT)mode->w;
    pp->BackBufferHeight = (UINT)mode->h;
    pp->BackBufferFormat = D3DFMT_X8R8G8B8;
    pp->BackBufferCount = 1;
    pp->SwapEffect = D3DSWAPEFFECT_DISCARD;
    // Titles rendering 3D through the published device need depth.
    pp->EnableAutoDepthStencil = TRUE;
    pp->AutoDepthStencilFormat = D3DFMT_D24S8;
    pp->Flags = 0;
    pp->FullScreen_RefreshRateInHz = 60;

    if (!data->device) {
        hr = IDirect3D9_CreateDevice(data->d3d, 0, D3DDEVTYPE_HAL, NULL, D3DCREATE_HARDWARE_VERTEXPROCESSING, pp,
                                     &data->device);
        if (FAILED(hr)) {
            data->device = NULL;
            return SDL_SetError("Direct3D CreateDevice %dx%d failed (0x%08lx)", mode->w, mode->h, (unsigned long)hr);
        }
        data->device_window = window;
    } else {
        hr = IDirect3DDevice9_Reset(data->device, pp);
        if (FAILED(hr)) {
            return SDL_SetError("Direct3D Reset %dx%d failed (0x%08lx)", mode->w, mode->h, (unsigned long)hr);
        }
    }

    SDL_SetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_XBOX360_D3DDEVICE_POINTER, data->device);
    return true;
}

static bool XBOX360_SetDisplayMode(SDL_VideoDevice *_this, SDL_VideoDisplay *display, SDL_DisplayMode *mode)
{
    SDL_VideoData *data = _this->internal;

    // The mode becomes the window's on its next ApplyWindowMode; nothing is
    // shown until a window owns the device.
    if (data->device_window && SDL_GetVideoDisplayForWindow(data->device_window) == display) {
        SDL_Window *window = data->device_window;
        const SDL_DisplayModeData *modedata = mode->internal;
        D3DPRESENT_PARAMETERS pp = window->internal->present;
        HRESULT hr;

        pp.BackBufferWidth = (UINT)mode->w;
        pp.BackBufferHeight = (UINT)mode->h;
        pp.Flags = modedata ? modedata->present_flags : 0;
        pp.FullScreen_RefreshRateInHz = modedata ? modedata->refresh_rate : 60;
        hr = IDirect3DDevice9_Reset(data->device, &pp);
        if (FAILED(hr)) {
            return SDL_SetError("Direct3D Reset %dx%d failed (0x%08lx)", mode->w, mode->h, (unsigned long)hr);
        }
        window->internal->present = pp;
    }
    return true;
}

static bool XBOX360_GetDisplayBounds(SDL_VideoDevice *_this, SDL_VideoDisplay *display, SDL_Rect *rect)
{
    rect->x = 0;
    rect->y = 0;
    rect->w = display->current_mode->w;
    rect->h = display->current_mode->h;
    return true;
}

static bool XBOX360_CreateWindow(SDL_VideoDevice *_this, SDL_Window *window, SDL_PropertiesID create_props)
{
    SDL_VideoData *data = _this->internal;
    SDL_WindowData *wdata;

    // There is one screen and one D3D device.
    if (data->device_window) {
        return SDL_SetError("The Xbox 360 supports only one window");
    }

    wdata = (SDL_WindowData *)SDL_calloc(1, sizeof(*wdata));
    if (!wdata) {
        return false;
    }
    window->internal = wdata;

    if (!XBOX360_ApplyWindowMode(_this, window)) {
        SDL_free(wdata);
        window->internal = NULL;
        return false;
    }

    SDL_SetMouseFocus(window);
    SDL_SetKeyboardFocus(window);
    return true;
}

static void XBOX360_DestroyWindow(SDL_VideoDevice *_this, SDL_Window *window)
{
    SDL_VideoData *data = _this->internal;

    if (data->device_window == window) {
        SDL_ClearProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_XBOX360_D3DDEVICE_POINTER);
        IDirect3DDevice9_Release(data->device);
        data->device = NULL;
        data->device_window = NULL;
    }
    SDL_free(window->internal);
    window->internal = NULL;
}

static SDL_FullscreenResult XBOX360_SetWindowFullscreen(SDL_VideoDevice *_this, SDL_Window *window, SDL_VideoDisplay *display, SDL_FullscreenOp fullscreen)
{
    // Always full screen; apply the mode SDL picked for the window.
    if (window->internal && !XBOX360_ApplyWindowMode(_this, window)) {
        return SDL_FULLSCREEN_FAILED;
    }
    return SDL_FULLSCREEN_SUCCEEDED;
}

static void XBOX360_PumpEvents(SDL_VideoDevice *_this)
{
    // There is no pump events on Xbox 360.
}

static void XBOX360_DeleteDevice(SDL_VideoDevice *device)
{
    SDL_free(device->internal);
    SDL_free(device);
}

static SDL_VideoDevice *XBOX360_CreateDevice(void)
{
    SDL_VideoDevice *device = (SDL_VideoDevice *)SDL_calloc(1, sizeof(SDL_VideoDevice));
    if (!device) {
        return NULL;
    }
    device->internal = (SDL_VideoData *)SDL_calloc(1, sizeof(SDL_VideoData));
    if (!device->internal) {
        SDL_free(device);
        return NULL;
    }

    device->VideoInit = XBOX360_VideoInit;
    device->VideoQuit = XBOX360_VideoQuit;
    device->GetDisplayModes = XBOX360_GetDisplayModes;
    device->SetDisplayMode = XBOX360_SetDisplayMode;
    device->GetDisplayBounds = XBOX360_GetDisplayBounds;
    device->CreateSDLWindow = XBOX360_CreateWindow;
    device->DestroyWindow = XBOX360_DestroyWindow;
    device->SetWindowFullscreen = XBOX360_SetWindowFullscreen;
    device->PumpEvents = XBOX360_PumpEvents;
    device->CreateWindowFramebuffer = XBOX360_CreateWindowFramebuffer;
    device->UpdateWindowFramebuffer = XBOX360_UpdateWindowFramebuffer;
    device->DestroyWindowFramebuffer = XBOX360_DestroyWindowFramebuffer;
    device->free = XBOX360_DeleteDevice;
    device->device_caps = VIDEO_DEVICE_CAPS_FULLSCREEN_ONLY;
    return device;
}

// There is no system UI to show a message box with; write it to the debug
// output (xbWatson / the devkit's debugger, or serial on an emulator) and take
// the default button.
static bool XBOX360_ShowMessageBox(const SDL_MessageBoxData *messageboxdata, int *buttonID)
{
    OutputDebugStringA(messageboxdata->title ? messageboxdata->title : "SDL message box");
    OutputDebugStringA(": ");
    OutputDebugStringA(messageboxdata->message ? messageboxdata->message : "");
    OutputDebugStringA("\n");

    *buttonID = -1;
    for (int i = 0; i < messageboxdata->numbuttons; ++i) {
        if (messageboxdata->buttons[i].flags & SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT) {
            *buttonID = messageboxdata->buttons[i].buttonID;
            break;
        }
    }
    if (*buttonID == -1 && messageboxdata->numbuttons > 0) {
        *buttonID = messageboxdata->buttons[0].buttonID;
    }
    return true;
}

VideoBootStrap XBOX360_bootstrap = {
    XBOX360VID_DRIVER_NAME, "Xbox 360 Direct3D 9 video driver",
    XBOX360_CreateDevice,
    XBOX360_ShowMessageBox,
    false
};

#endif // SDL_VIDEO_DRIVER_XBOX360
