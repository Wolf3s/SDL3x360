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

#if defined(SDL_PLATFORM_XBOX360)

#include "SDL_xbox360.h"

#include "../../video/SDL_surface_c.h"


bool XBOX360_SetErrorFromCode(const char *prefix, DWORD code)
{
    if (prefix && *prefix) {
        return SDL_SetError("%s: error 0x%08lx", prefix, (unsigned long)code);
    }
    return SDL_SetError("error 0x%08lx", (unsigned long)code);
}

bool XBOX360_SetError(const char *prefix)
{
    return XBOX360_SetErrorFromCode(prefix, GetLastError());
}

HRESULT
XBOX360_CoInitialize(void)
{
    /* SDL handles any threading model, so initialize with the default, which
       is compatible with OLE and if that doesn't work, try multi-threaded mode.

       If you need multi-threaded mode, call CoInitializeEx() before SDL_Init()
    */
    // On Xbox 360, there's no need to call CoInitializeEx (and it's not implemented)
    return S_OK;
}

void XBOX360_CoUninitialize(void)
{

}

HRESULT
XBOX360_RoInitialize(void)
{
    return E_NOINTERFACE;
}

void XBOX360_RoUninitialize(void)
{
}


// apply some static variables so we only call into the Win32 API once per process for each check.
#define CHECKWINVER(notdesktop_platform_result, test) return (notdesktop_platform_result);


/*
WAVExxxCAPS gives you 31 bytes for the device name, and just truncates if it's
longer. However, since WinXP, you can use the WAVExxxCAPS2 structure, which
will give you a name GUID. The full name is in the Windows Registry under
that GUID, located here: HKLM\System\CurrentControlSet\Control\MediaCategories

Note that drivers can report GUID_NULL for the name GUID, in which case,
Windows makes a best effort to fill in those 31 bytes in the usual place.
This info summarized from MSDN:

http://web.archive.org/web/20131027093034/http://msdn.microsoft.com/en-us/library/windows/hardware/ff536382(v=vs.85).aspx

Always look this up in the registry if possible, because the strings are
different! At least on Win10, I see "Yeti Stereo Microphone" in the
Registry, and a unhelpful "Microphone(Yeti Stereo Microph" in winmm. Sigh.

(Also, DirectSound shouldn't be limited to 32 chars, but its device enum
has the same problem.)

WASAPI doesn't need this. This is just for DirectSound/WinMM.
*/
char *XBOX360_LookupAudioDeviceName(const WCHAR *name, const GUID *guid)
{
    return XBOX360_StringToUTF8W(name); // No registry access on Xbox, go with what we've got.
}

BOOL XBOX360_IsEqualGUID(const GUID *a, const GUID *b)
{
    return (SDL_memcmp(a, b, sizeof(*a)) == 0);
}

BOOL XBOX360_IsEqualIID(REFIID a, REFIID b)
{
    return (SDL_memcmp(a, b, sizeof(*a)) == 0);
}

void XBOX360_RECTToRect(const RECT *winrect, SDL_Rect *sdlrect)
{
    sdlrect->x = winrect->left;
    sdlrect->w = (winrect->right - winrect->left) + 1;
    sdlrect->y = winrect->top;
    sdlrect->h = (winrect->bottom - winrect->top) + 1;
}

void XBOX360_RectToRECT(const SDL_Rect *sdlrect, RECT *winrect)
{
    winrect->left = sdlrect->x;
    winrect->right = sdlrect->x + sdlrect->w - 1;
    winrect->top = sdlrect->y;
    winrect->bottom = sdlrect->y + sdlrect->h - 1;
}

bool XBOX360_WindowRectValid(const RECT *rect)
{
    // A window can be resized to zero height, but not zero width
    return (rect->right > 0);
}

void XBOX360_UpdateDarkModeForHWND(HWND hwnd)
{
}

HICON XBOX360_CreateIconFromSurface(SDL_Surface *surface)
{
    return NULL;
}

int XBOX360_WideCharToMultiByte(UINT CodePage, DWORD dwFlags, LPCWCH lpWideCharStr, int cchWideChar, LPSTR lpMultiByteStr, int cbMultiByte, LPCCH lpDefaultChar, LPBOOL lpUsedDefaultChar)
{
    return WideCharToMultiByte(CodePage, dwFlags, lpWideCharStr, cchWideChar, lpMultiByteStr, cbMultiByte, lpDefaultChar, lpUsedDefaultChar);
}

bool XBOX360_HasBrokenEZFRD64DLL(void)
{
    return false;
}

#endif // defined(SDL_PLATFORM_XBOX360)
