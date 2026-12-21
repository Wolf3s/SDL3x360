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

#ifdef SDL_VIDEO_RENDER_D3D

#include "../../core/xbox360/SDL_xbox360.h"

#include <d3d9.h>

#include "SDL_shaders_d3d.h"

// The shaders here were compiled with compile_shaders.bat

#define g_xps_main D3D9_PixelShader_Palette_Nearest
#include "D3D9_PixelShader_Palette_Nearest.h"
#undef g_xps_main

#define g_xps_main D3D9_PixelShader_Palette_Linear
#include "D3D9_PixelShader_Palette_Linear.h"
#undef g_xps_main

#define g_xps_main D3D9_PixelShader_YUV
#include "D3D9_PixelShader_YUV.h"
#undef g_xps_main

static const DWORD *D3D9_shaders[] = {
    NULL,
    D3D9_PixelShader_Palette_Nearest,
    D3D9_PixelShader_Palette_Linear,
    D3D9_PixelShader_YUV
};
SDL_COMPILE_TIME_ASSERT(D3D9_shaders, SDL_arraysize(D3D9_shaders) == NUM_SHADERS);

#include <d3dx9.h>


#ifdef SDL_PLATFORM_XBOX360

/* The XDK declares ID3DXBuffer but ships none of the ID3DXBuffer_* wrappers
 * the PC SDK has, so calling one links against a function that does not
 * exist. Go through the vtable, which is what those wrappers expand to.
 */

#define ID3DXBuffer_GetBufferPointer(p) ((p)->lpVtbl->GetBufferPointer(p))
#define ID3DXBuffer_Release(p)          ((p)->lpVtbl->Release(p))

HRESULT D3D9_CreatePixelShader(IDirect3DDevice9 *d3dDevice, D3D9_Shader shader, IDirect3DPixelShader9 **pixelShader)
{
    const char *source = (const char*)D3D9_shaders[shader];
    ID3DXBuffer *code = NULL;
    ID3DXBuffer *errors = NULL;
    HRESULT result;

    result = D3DXCompileShader(source, (UINT)SDL_strlen(source), NULL, NULL,
                               "main", "ps_2_0", 0, &code, &errors, NULL);
    if (FAILED(result) || !code) {
        char line[96];
        SDL_snprintf(line, sizeof(line),
                     "[d3d] D3DXCompileShader failed, hr 0x%08x%s\r\n",
                     (unsigned)result, errors ? ":" : " (no message)");
        OutputDebugStringA(line);
        if (errors) {
            OutputDebugStringA((const char *)ID3DXBuffer_GetBufferPointer(errors));
            OutputDebugStringA("\r\n");
            ID3DXBuffer_Release(errors);
        }
        if (code) {
            ID3DXBuffer_Release(code);
        }
        return FAILED(result) ? result : E_FAIL;
    }
    if (errors) {
        ID3DXBuffer_Release(errors);
    }

    result = IDirect3DDevice9_CreatePixelShader(
        d3dDevice, (const DWORD *)ID3DXBuffer_GetBufferPointer(code), pixelShader);
    ID3DXBuffer_Release(code);
    return result;
}
#else
HRESULT D3D9_CreatePixelShader(IDirect3DDevice9 *d3dDevice, D3D9_Shader shader, IDirect3DPixelShader9 **pixelShader)
{
    return IDirect3DDevice9_CreatePixelShader(d3dDevice, (const DWORD *)D3D9_shaders[shader], pixelShader);
}
#endif

#endif // SDL_VIDEO_RENDER_D3D
