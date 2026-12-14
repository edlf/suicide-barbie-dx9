//--------------------------------------------------------------------------------------
// File: BasicHLSL.cpp
//
// This sample shows a simple example of the Microsoft Direct3D's High-Level
// Shader Language (HLSL) using the Effect interface.
//
// Copyright (c) Microsoft Corporation. All rights reserved.
//--------------------------------------------------------------------------------------
#include <iostream>
#include "resource.h"

#include "cfg.h"

// #define DEBUG_VS   // Uncomment this line to debug vertex shaders
// #define DEBUG_PS   // Uncomment this line to debug pixel shaders

#include <d3d9.h>

#include <Common\dxstdafx.h>
#include <Common\DXUT.h>
#include <Common\DXUTmisc.h>
#include <Common\DXUTgui.h>
#include <Common\DXUTsettingsdlg.h>

#include <memory>
#include <Modules/mutant/mutant.h>
#include <Modules/mutant/reader.h>
#include <Modules/mutant/io_factory.h>

#include <Modules/mutalisk/dx9Platform.h>
#include <Modules/mutalisk/mutalisk.h>
#include <Modules/player/ScenePlayer.h>
#include <Modules/player/dx9ScenePlayer.h>

#include "guicon.h"

#include "TestDemo.h"
#include "DemoParts.h"
#include "Blinky.h"
#include "Intro.h"
#include "D3DLeakCheck.h"
#include <Modules/player/MusicPlayer.h>
#include <Modules/player/DemoClock.h>
#include <Modules/player/dx9ScreenEffects.h>

#include <shellapi.h>
#pragma comment(lib, "shell32.lib")

namespace
{
  // whether the demo was started with the option, such as --preload-textures, which loads every texture before the
  // demo starts instead of at the load points
bool hasCommandLineOption(wchar_t const *option)
{
    int count = 0;
    LPWSTR *const arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    bool found = false;
    for (int q = 1; arguments && q < count && !found; ++q)
    {
        found = wcscmp(arguments[q], option) == 0;
    }
    LocalFree(arguments);
    return found;
}

  // the build copies the effect files next to the executable
std::wstring pathBesideExecutable(std::wstring const &fileName)
{
    WCHAR executable[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, executable, MAX_PATH);
    std::wstring const path(executable);
    return path.substr(0, path.find_last_of(L'\\') + 1) + fileName;
}

void splitFilename(std::string const &fullPath, std::string &path, std::string &fileName)
{
    size_t offset0 = fullPath.find_last_of('/');
    size_t offset1 = fullPath.find_last_of('\\');

    size_t offset = max(offset0, offset1);

    if (offset == std::string::npos)
    {
        offset = min(offset0, offset1);
    }

    path = "";
    fileName = fullPath;
    if (offset == std::string::npos)
    {
        return;
    }

    ++offset;
    path = fullPath.substr(0, offset);
    fileName = fullPath.substr(offset);
}
} // namespace

// Global variables
ID3DXFont *g_pFont = NULL;         // Font for drawing text
ID3DXSprite *g_pSprite = NULL;       // Sprite for batching draw text calls
#if D3D_LEAK_CHECK
// everything created in OnCreateDevice must be gone after OnDestroyDevice, and likewise for OnResetDevice and OnLostDevice
leakcheck::DeviceBalance gCreateBalance("OnCreateDevice/OnDestroyDevice");
leakcheck::DeviceBalance gResetBalance("OnResetDevice/OnLostDevice");
#endif
ID3DXEffect *g_pEffect = NULL;       // D3DX effect interface
CDXUTDialogResourceManager g_DialogResourceManager;
CD3DSettingsDlg g_SettingsDlg;
CDXUTDialog g_HUD;
D3DXMATRIXA16 g_mCenterWorld;

// GUI
bool g_bEnablePreshader;
bool g_bShowHelp = false;
bool g_bShowOverlay = false;  // the text and the buttons, Tab shows them

// Demo
std::auto_ptr<TestDemo> gDemo;
mutalisk::ScreenEffects gScreenEffects;
Intro gIntro;
mutalisk::MusicPlayer gMusic;
mutalisk::DemoClock gClock(gMusic);

//--------------------------------------------------------------------------------------
// UI control IDs
//--------------------------------------------------------------------------------------
enum
{
    IDC_TOGGLEFULLSCREEN,
    IDC_CHANGEDEVICE,
    IDC_PAUSE,
    IDC_RESTART,
    IDC_JUMPTO
};

//--------------------------------------------------------------------------------------
// Forward declarations
//--------------------------------------------------------------------------------------
bool CALLBACK IsDeviceAcceptable(D3DCAPS9 *pCaps, D3DFORMAT AdapterFormat, D3DFORMAT BackBufferFormat, bool bWindowed, void *pUserContext);
bool CALLBACK ModifyDeviceSettings(DXUTDeviceSettings *pDeviceSettings, const D3DCAPS9 *pCaps, void *pUserContext);
HRESULT CALLBACK OnCreateDevice(IDirect3DDevice9 *pd3dDevice, const D3DSURFACE_DESC *pBackBufferSurfaceDesc, void *pUserContext);
HRESULT CALLBACK OnResetDevice(IDirect3DDevice9 *pd3dDevice, const D3DSURFACE_DESC *pBackBufferSurfaceDesc, void *pUserContext);
void CALLBACK OnFrameMove(IDirect3DDevice9 *pd3dDevice, double fTime, float fElapsedTime, void *pUserContext);
void CALLBACK OnFrameRender(IDirect3DDevice9 *pd3dDevice, double fTime, float fElapsedTime, void *pUserContext);
LRESULT CALLBACK MsgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, bool *pbNoFurtherProcessing, void *pUserContext);
void CALLBACK KeyboardProc(UINT nChar, bool bKeyDown, bool bAltDown, void *pUserContext);
void CALLBACK OnGUIEvent(UINT nEvent, int nControlID, CDXUTControl *pControl, void *pUserContext);
void CALLBACK OnLostDevice(void *pUserContext);
void CALLBACK OnDestroyDevice(void *pUserContext);

void InitApp();
HRESULT LoadMesh(IDirect3DDevice9 *pd3dDevice, WCHAR *strFileName, ID3DXMesh **ppMesh);
void RenderText(double fTime);
void renderScreenEffects();
void loadMusic();
void jumpToPart(unsigned part);
void updateHUD();

//--------------------------------------------------------------------------------------
// Entry point to the program. Initializes everything and goes into a message processing
// loop. Idle time is used to render the scene.
//--------------------------------------------------------------------------------------
INT WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR cmdLine, int)
{
  // Enable run-time memory check for debug builds. Only they show the console window with the messages.
#if defined(DEBUG) | defined(_DEBUG)
    RedirectIOToConsole();
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif

  // Set the callback functions. These functions allow DXUT to notify
  // the application about device changes, user input, and windows messages.  The
  // callbacks are optional so you need only set callbacks for events you're interested
  // in. However, if you don't handle the device reset/lost callbacks then the sample
  // framework won't be able to reset your device since the application must first
  // release all device resources before resetting.  Likewise, if you don't handle the
  // device created/destroyed callbacks then DXUT won't be able to
  // recreate your device resources.
    DXUTSetCallbackDeviceCreated(OnCreateDevice);
    DXUTSetCallbackDeviceReset(OnResetDevice);
    DXUTSetCallbackDeviceLost(OnLostDevice);
    DXUTSetCallbackDeviceDestroyed(OnDestroyDevice);
    DXUTSetCallbackMsgProc((LPDXUTCALLBACKMSGPROC)MsgProc);
    DXUTSetCallbackKeyboard((LPDXUTCALLBACKKEYBOARD)KeyboardProc);
    DXUTSetCallbackFrameRender(OnFrameRender);
    DXUTSetCallbackFrameMove(OnFrameMove);

  // Show the cursor and clip it when in full screen
    DXUTSetCursorSettings(true, true);

    InitApp();
    loadMusic();

  // Initialize DXUT and create the desired Win32 window and Direct3D
  // device for the application. Calling each of these functions is optional, but they
  // allow you to set several options which control the behavior of the framework.
    DXUTInit(true, true, true); // Parse the command line, handle the default hotkeys, and show msgboxes
    DXUTCreateWindow(L"Suicide Barbie");

    // full screen at the desktop resolution; the window, after Alt + Enter or with -windowed, is three times the PSP screen
    unsigned const screenScaler = 3;
    DXUTSetWindowedSize(480 * screenScaler, 272 * screenScaler);

    DXUTCreateDevice(D3DADAPTER_DEFAULT,
                     false,
                     0,
                     0,
                     (LPDXUTCALLBACKISDEVICEACCEPTABLE)IsDeviceAcceptable,
                     (LPDXUTCALLBACKMODIFYDEVICESETTINGS)ModifyDeviceSettings);

  // Pass control to DXUT for handling the message pump and
  // dispatching render calls. DXUT will call your FrameMove
  // and FrameRender callback when there is idle time between handling window messages.
    DXUTMainLoop();

  // Perform any application-level cleanup here. Direct3D device resources are released within the
  // appropriate callback functions and therefore don't require any cleanup code here.

    return DXUTGetExitCode();
}

//--------------------------------------------------------------------------------------
// Initialize the app
//--------------------------------------------------------------------------------------
void InitApp()
{
    g_bEnablePreshader = true;

  // Initialize dialogs
    g_SettingsDlg.Init(&g_DialogResourceManager);
    g_HUD.Init(&g_DialogResourceManager);

    g_HUD.SetCallback(OnGUIEvent);
    int iY = 10;
    g_HUD.AddButton(IDC_TOGGLEFULLSCREEN, L"Toggle full screen", 35, iY, 125, 22);
    g_HUD.AddButton(IDC_CHANGEDEVICE, L"Change device (F2)", 35, iY += 24, 125, 22, VK_F2);

  // the demo
    g_HUD.AddButton(IDC_PAUSE, L"Pause (Space)", 35, iY += 34, 125, 22);
    g_HUD.AddButton(IDC_RESTART, L"Restart (R)", 35, iY += 24, 125, 22);
    g_HUD.AddStatic(-1, L"Jump to scene (PgUp / PgDn)", 0, iY += 28, 160, 18);
    CDXUTComboBox *jumpTo = NULL;
    g_HUD.AddComboBox(IDC_JUMPTO, 35, iY += 20, 125, 22, 0, false, &jumpTo);
    if (jumpTo)
    {
        jumpTo->SetDropHeight(15 * 16);
        for (unsigned part = 0; part < demo_parts::Count; ++part)
        {
            char const *const name = demo_parts::parts()[part].name;
            std::wstring const text(name, name + strlen(name));
            jumpTo->AddItem(text.c_str(), (void *)(size_t)part);
        }
    }
    g_HUD.SetVisible(g_bShowOverlay);
}

// plays from the start of the part
void jumpToPart(unsigned part)
{
    if (part >= demo_parts::Count)
    {
        return;
    }
    gClock.setTime(demo_parts::parts()[part].time);
    if (gClock.isPaused())
    {
        gClock.togglePause();
    }
}

// the buttons show the state of the demo
void updateHUD()
{
    if (CDXUTButton *pause = g_HUD.GetButton(IDC_PAUSE))
    {
        pause->SetText(gClock.isPaused() ? L"Play (Space)" : L"Pause (Space)");
    }
    CDXUTComboBox *jumpTo = g_HUD.GetComboBox(IDC_JUMPTO);
  // not while the list is open
    if (jumpTo && !jumpTo->m_bHasFocus)
    {
        unsigned const part = demo_parts::partAt(gClock.time());
        if (jumpTo->GetSelectedData() != (void *)(size_t)part)
        {
            jumpTo->SetSelectedByData((void *)(size_t)part);
        }
    }
}

//--------------------------------------------------------------------------------------
// Called during device initialization, this code checks the device for some
// minimum set of capabilities, and rejects those that don't pass by returning E_FAIL.
//--------------------------------------------------------------------------------------
bool CALLBACK IsDeviceAcceptable(D3DCAPS9 *pCaps, D3DFORMAT AdapterFormat, D3DFORMAT BackBufferFormat, bool bWindowed, void *pUserContext)
{
  // No fallback defined by this app, so reject any device that doesn't support at least ps2.0
    if (pCaps->PixelShaderVersion < D3DPS_VERSION(2, 0))
    {
        return false;
    }

  // Skip backbuffer formats that don't support alpha blending
    IDirect3D9 *pD3D = DXUTGetD3DObject();
    if (FAILED(pD3D->CheckDeviceFormat(
            pCaps->AdapterOrdinal, pCaps->DeviceType, AdapterFormat, D3DUSAGE_QUERY_POSTPIXELSHADER_BLENDING, D3DRTYPE_TEXTURE, BackBufferFormat)))
    {
        return false;
    }

    return true;
}

//--------------------------------------------------------------------------------------
// This callback function is called immediately before a device is created to allow the
// application to modify the device settings. The supplied pDeviceSettings parameter
// contains the settings that the framework has selected for the new device, and the
// application can make any desired changes directly to this structure.  Note however that
// DXUT will not correct invalid device settings so care must be taken
// to return valid device settings, otherwise IDirect3D9::CreateDevice() will fail.
//--------------------------------------------------------------------------------------
bool CALLBACK ModifyDeviceSettings(DXUTDeviceSettings *pDeviceSettings, const D3DCAPS9 *pCaps, void *pUserContext)
{
  // If device doesn't support HW T&L or doesn't support 1.1 vertex shaders in HW then switch to SWVP.
    if ((pCaps->DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) == 0 || pCaps->VertexShaderVersion < D3DVS_VERSION(1, 1))
    {
        pDeviceSettings->BehaviorFlags = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
    }

  // Debugging vertex shaders requires either REF or software vertex processing
  // and debugging pixel shaders requires REF.
#ifdef DEBUG_VS
    if (pDeviceSettings->DeviceType != D3DDEVTYPE_REF)
    {
        pDeviceSettings->BehaviorFlags &= ~D3DCREATE_HARDWARE_VERTEXPROCESSING;
        pDeviceSettings->BehaviorFlags &= ~D3DCREATE_PUREDEVICE;
        pDeviceSettings->BehaviorFlags |= D3DCREATE_SOFTWARE_VERTEXPROCESSING;
    }
#endif
#ifdef DEBUG_PS
    pDeviceSettings->DeviceType = D3DDEVTYPE_REF;
#endif

    if (pDeviceSettings->DeviceType == D3DDEVTYPE_REF)
    {
        std::cerr << "Using Software rendering" << std::endl;
    }

  // the mirror needs a stencil buffer
    pDeviceSettings->pp.AutoDepthStencilFormat = D3DFMT_D24S8;

  // anti aliasing: the most samples the device supports, picked once so that the settings dialog can still change it
    static bool multisampleChosen = false;
    if (!multisampleChosen)
    {
        multisampleChosen = true;
        D3DPRESENT_PARAMETERS &pp = pDeviceSettings->pp;
        if (pp.SwapEffect == D3DSWAPEFFECT_DISCARD && (pp.Flags & D3DPRESENTFLAG_LOCKABLE_BACKBUFFER) == 0)
        {
            IDirect3D9 *const d3d = DXUTGetD3DObject();
            D3DMULTISAMPLE_TYPE const candidates[] = {D3DMULTISAMPLE_8_SAMPLES, D3DMULTISAMPLE_4_SAMPLES, D3DMULTISAMPLE_2_SAMPLES};
            for (int i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i)
            {
                DWORD qualityLevels = 0;
                if (SUCCEEDED(d3d->CheckDeviceMultiSampleType(
                        pDeviceSettings->AdapterOrdinal, pDeviceSettings->DeviceType, pp.BackBufferFormat, pp.Windowed, candidates[i], &qualityLevels)) &&
                    SUCCEEDED(d3d->CheckDeviceMultiSampleType(
                        pDeviceSettings->AdapterOrdinal, pDeviceSettings->DeviceType, pp.AutoDepthStencilFormat, pp.Windowed, candidates[i], NULL)))
                {
                    pp.MultiSampleType = candidates[i];
                    pp.MultiSampleQuality = 0;
                    break;
                }
            }
        }
    }

    return true;
}

//--------------------------------------------------------------------------------------
// This callback function will be called immediately after the Direct3D device has been
// created, which will happen during application initialization and windowed/full screen
// toggles. This is the best location to create D3DPOOL_MANAGED resources since these
// resources need to be reloaded whenever the device is destroyed. Resources created
// here should be released in the OnDestroyDevice callback.
//--------------------------------------------------------------------------------------
static HRESULT CreateDeviceObjects(IDirect3DDevice9 *pd3dDevice)
{
    HRESULT hr;

#if D3D_LEAK_CHECK
    gCreateBalance.mark(pd3dDevice);
#endif
    V_RETURN(g_DialogResourceManager.OnCreateDevice(pd3dDevice));
    V_RETURN(g_SettingsDlg.OnCreateDevice(pd3dDevice));
  // Initialize the font
    V_RETURN(D3DXCreateFont(
        pd3dDevice, 15, 0, FW_BOLD, 1, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Arial", &g_pFont));

    D3DXVECTOR3 vCenter;
    FLOAT fObjectRadius;

    static float newRadius = 250.0f;
    if (newRadius > 0)
    {
        vCenter.x = 0;
        vCenter.y = 0;
        vCenter.z = 0;
        fObjectRadius = newRadius;
    }

    D3DXMatrixTranslation(&g_mCenterWorld, -vCenter.x, -vCenter.y, -vCenter.z);
    D3DXMATRIXA16 m;
    D3DXMatrixRotationY(&m, D3DX_PI);
    g_mCenterWorld *= m;
    D3DXMatrixRotationX(&m, D3DX_PI / 2.0f);
    g_mCenterWorld *= m;

  // Define DEBUG_VS and/or DEBUG_PS to debug vertex and/or pixel shaders with the
  // shader debugger. Debugging vertex shaders requires either REF or software vertex
  // processing, and debugging pixel shaders requires REF.  The
  // D3DXSHADER_FORCE_*_SOFTWARE_NOOPT flag improves the debug experience in the
  // shader debugger.  It enables source level debugging, prevents instruction
  // reordering, prevents dead code elimination, and forces the compiler to compile
  // against the next higher available software target, which ensures that the
  // unoptimized shaders do not exceed the shader model limitations.  Setting these
  // flags will cause slower rendering since the shaders will be unoptimized and
  // forced into software.  See the DirectX documentation for more information about
  // using the shader debugger.
    DWORD dwShaderFlags = D3DXFX_NOT_CLONEABLE;
#ifdef DEBUG_VS
    dwShaderFlags |= D3DXSHADER_FORCE_VS_SOFTWARE_NOOPT;
#endif
#ifdef DEBUG_PS
    dwShaderFlags |= D3DXSHADER_FORCE_PS_SOFTWARE_NOOPT;
#endif

  // Preshaders are parts of the shader that the effect system pulls out of the
  // shader and runs on the host CPU. They should be used if you are GPU limited.
  // The D3DXSHADER_NO_PRESHADER flag disables preshaders.
    if (!g_bEnablePreshader)
    {
        dwShaderFlags |= D3DXSHADER_NO_PRESHADER;
    }

  // Read the D3DX effect file
    WCHAR str[MAX_PATH];
    V_RETURN(DXUTFindDXSDKMediaFileCch(str, MAX_PATH, L"MutaliskUberShader.fx"));

  // If this fails, there should be debug output as to why the .fx file failed to compile
    com_ptr<ID3DXBuffer> errorBuffer;
    HRESULT hr2 = D3DXCreateEffectFromFile(pd3dDevice, str, NULL, NULL, dwShaderFlags, NULL, &g_pEffect, &errorBuffer);
    if (errorBuffer)
    {
        std::string errorStr = std::string((char *)errorBuffer->GetBufferPointer(), errorBuffer->GetBufferSize());
    }
    V_RETURN(hr2);

    V_RETURN(gScreenEffects.onCreateDevice(*pd3dDevice, pathBesideExecutable(L"ScreenEffects.fx").c_str()));

    try
    {
        gIntro.onCreateDevice(*pd3dDevice, "intro\\");
    }
    catch (std::exception const &error)
    {
        std::cerr << error.what() << std::endl;
        return E_FAIL;
    }

    gClock.setTime(0.0);
    mutalisk::setTextureStreaming(!hasCommandLineOption(L"--preload-textures"));
    gDemo.reset(new TestDemo());
    gDemo->platformSetup(*pd3dDevice, *g_pEffect);
    gDemo->start();
    return S_OK;
}

// Warning: DXUT calls OnDestroyDevice only after a successful OnCreateDevice, so a failure
// (missing data files, for example) must release what was created before it.
HRESULT CALLBACK OnCreateDevice(IDirect3DDevice9 *pd3dDevice, const D3DSURFACE_DESC *pBackBufferSurfaceDesc, void *pUserContext)
{
    HRESULT const hr = CreateDeviceObjects(pd3dDevice);
    if (FAILED(hr))
    {
        OnDestroyDevice(pUserContext);
    }
    return hr;
}

//--------------------------------------------------------------------------------------
// This function loads the mesh and ensures the mesh has normals; it also optimizes the
// mesh for the graphics card's vertex cache, which improves performance by organizing
// the internal triangle list for less cache misses.
//--------------------------------------------------------------------------------------
HRESULT LoadMesh(IDirect3DDevice9 *pd3dDevice, WCHAR *strFileName, ID3DXMesh **ppMesh)
{
    ID3DXMesh *pMesh = NULL;
    WCHAR str[MAX_PATH];
    HRESULT hr;

  // Load the mesh with D3DX and get back a ID3DXMesh*.  For this
  // sample we'll ignore the X file's embedded materials since we know
  // exactly the model we're loading.  See the mesh samples such as
  // "OptimizedMesh" for a more generic mesh loading example.
    V_RETURN(DXUTFindDXSDKMediaFileCch(str, MAX_PATH, strFileName));
    V_RETURN(D3DXLoadMeshFromX(str, D3DXMESH_MANAGED, pd3dDevice, NULL, NULL, NULL, NULL, &pMesh));

    DWORD *rgdwAdjacency = NULL;

  // Make sure there are normals which are required for lighting
    if (!(pMesh->GetFVF() & D3DFVF_NORMAL))
    {
        ID3DXMesh *pTempMesh;
        V(pMesh->CloneMeshFVF(pMesh->GetOptions(), pMesh->GetFVF() | D3DFVF_NORMAL, pd3dDevice, &pTempMesh));
        V(D3DXComputeNormals(pTempMesh, NULL));

        SAFE_RELEASE(pMesh);
        pMesh = pTempMesh;
    }

  // Optimize the mesh for this graphics card's vertex cache
  // so when rendering the mesh's triangle list the vertices will
  // cache hit more often so it won't have to re-execute the vertex shader
  // on those vertices so it will improve perf.
    rgdwAdjacency = new DWORD[pMesh->GetNumFaces() * 3];
    if (rgdwAdjacency == NULL)
    {
        return E_OUTOFMEMORY;
    }
    V(pMesh->GenerateAdjacency(1e-6f, rgdwAdjacency));
    V(pMesh->OptimizeInplace(D3DXMESHOPT_VERTEXCACHE, rgdwAdjacency, NULL, NULL, NULL));
    delete[] rgdwAdjacency;

    *ppMesh = pMesh;

    return S_OK;
}

//--------------------------------------------------------------------------------------
// This callback function will be called immediately after the Direct3D device has been
// reset, which will happen after a lost device scenario. This is the best location to
// create D3DPOOL_DEFAULT resources since these resources need to be reloaded whenever
// the device is lost. Resources created here should be released in the OnLostDevice
// callback.
//--------------------------------------------------------------------------------------
static HRESULT ResetDeviceObjects(IDirect3DDevice9 *pd3dDevice, const D3DSURFACE_DESC *pBackBufferSurfaceDesc)
{
    HRESULT hr;

#if D3D_LEAK_CHECK
    gResetBalance.mark(pd3dDevice);
#endif
    V_RETURN(g_DialogResourceManager.OnResetDevice());
    V_RETURN(g_SettingsDlg.OnResetDevice());
    V_RETURN(gScreenEffects.onResetDevice());
    V_RETURN(gIntro.onResetDevice());

    if (g_pFont)
    {
        V_RETURN(g_pFont->OnResetDevice());
    }
    if (g_pEffect)
    {
        V_RETURN(g_pEffect->OnResetDevice());
    }

  // Create a sprite to help batch calls when drawing many lines of text
    V_RETURN(D3DXCreateSprite(pd3dDevice, &g_pSprite));

    g_HUD.SetLocation(pBackBufferSurfaceDesc->Width - 170, 0);
    g_HUD.SetSize(170, 240);

    return S_OK;
}

// Warning: likewise DXUT calls OnLostDevice only after a successful OnResetDevice.
HRESULT CALLBACK OnResetDevice(IDirect3DDevice9 *pd3dDevice, const D3DSURFACE_DESC *pBackBufferSurfaceDesc, void *pUserContext)
{
    HRESULT const hr = ResetDeviceObjects(pd3dDevice, pBackBufferSurfaceDesc);
    if (FAILED(hr))
    {
        OnLostDevice(pUserContext);
    }
    return hr;
}

//--------------------------------------------------------------------------------------
// This callback function will be called once at the beginning of every frame. This is the
// best location for your application to handle updates to the scene, but is not
// intended to contain actual rendering calls, which should instead be placed in the
// OnFrameRender callback.
//--------------------------------------------------------------------------------------
// the release packs only the Ogg Vorbis file; a working copy may still have the WAV
void loadMusic()
{
    char const *const oggPath = "music/suicidebarbie.ogg";
    char const *const wavPath = "music/suicidebarbie.wav";
    try
    {
        gMusic.load((GetFileAttributesA(oggPath) != INVALID_FILE_ATTRIBUTES) ? oggPath : wavPath);
    }
    catch (std::exception const &error)
    {
        std::cerr << error.what() << std::endl;   // the demo still runs, silently
    }
}

void CALLBACK OnFrameMove(IDirect3DDevice9 *pd3dDevice, double fTime, float fElapsedTime, void *pUserContext)
{
    mutalisk::updateTextureLoading(*pd3dDevice);
    if (!gIntro.isFinished())
    {
    // the first frame after loading reports the whole loading time
        gIntro.advance(min(fElapsedTime, 0.1f));
        return;
    }
    gClock.advance(fElapsedTime);
    if (gClock.hasJumped())
    {
        gDemo->jumpTo((float)gClock.time());
    }
    gDemo->updateFrame((float)gClock.time());
    if (gDemo->isFinished())
    {
        PostMessage(DXUTGetHWND(), WM_CLOSE, 0, 0);
    }
}

void renderScreenEffects()
{
    D3DCOLOR color;
    float const intensity = blinkyIntensity(static_cast<float>(gClock.time()), color);
    if (intensity > 0.0f)
    {
        bool const replace = intensity == 1.0f && color != D3DCOLOR_XRGB(0xff, 0xff, 0xff);
        gScreenEffects.flash(color, intensity, replace);
    }
    else if (intensity < 0.0f)
    {
        gScreenEffects.fade(-intensity);
    }
    gScreenEffects.bloom(gDemo->ppSettings());
}

void CALLBACK OnFrameRender(IDirect3DDevice9 *pd3dDevice, double fTime, float fElapsedTime, void *pUserContext)
{
  // If the settings dialog is being shown, then
  // render it instead of rendering the app's scene
    if (g_SettingsDlg.IsActive())
    {
        g_SettingsDlg.OnRender(fElapsedTime);
        return;
    }

    HRESULT hr;
    D3DXMATRIXA16 mWorldViewProjection;
    D3DXMATRIXA16 mWorld;
    D3DXMATRIXA16 mView;
    D3DXMATRIXA16 mProj;

  // Clear the render target and the zbuffer
    V(pd3dDevice->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0));

  // Render the scene
    if (SUCCEEDED(pd3dDevice->BeginScene()))
    {
        if (!gIntro.isFinished())
        {
            gIntro.render();
            V(pd3dDevice->EndScene());
            return;
        }

        gDemo->renderFrame();
        renderScreenEffects();

    // GUI Stuff
        if (g_bShowOverlay)
        {
            updateHUD();
            g_HUD.OnRender(fElapsedTime);
            RenderText(fTime);
        }

        V(pd3dDevice->EndScene());
    }
}

void RenderText(double fTime)
{
  // The helper object simply helps keep track of text position, and color
  // and then it calls pFont->DrawText( m_pSprite, strMsg, -1, &rc, DT_NOCLIP, m_clr );
  // If NULL is passed in as the sprite object, then it will work fine however the
  // pFont->DrawText() will not be batched together.  Batching calls will improves perf.
    CDXUTTextHelper txtHelper(g_pFont, g_pSprite, 15);

  // Output statistics
    txtHelper.Begin();
    txtHelper.SetInsertionPos(2, 0);
    txtHelper.SetForegroundColor(D3DXCOLOR(1.0f, 1.0f, 0.0f, 1.0f));
    txtHelper.DrawTextLine(DXUTGetFrameStats());
    txtHelper.DrawTextLine(DXUTGetDeviceStats());

    txtHelper.SetForegroundColor(D3DXCOLOR(1.0f, 1.0f, 1.0f, 1.0f));
    double const time = gClock.time();
    int const minutes = (int)(time / 60.0);
    txtHelper.DrawFormattedTextLine(
        L"demo time: %d:%05.2f  speed: %0.2fx%s", minutes, time - minutes * 60.0, gClock.speed(), gClock.isPaused() ? L"  (paused)" : L"");

    unsigned const part = demo_parts::partAt(time);
    std::wstring scene = L"None";
    if (gDemo.get() != NULL)
    {
        scene = gDemo->getSceneName();
    }
    txtHelper.DrawFormattedTextLine(L"scene: %s (%u of %u)", scene.c_str(), part + 1, demo_parts::Count);
    txtHelper.DrawFormattedTextLine(L"music: %s", gMusic.isPlaying() ? L"playing" : L"stopped");

  // Draw help
    const D3DSURFACE_DESC *pd3dsdBackBuffer = DXUTGetBackBufferSurfaceDesc();
    if (g_bShowHelp)
    {
        int const top = pd3dsdBackBuffer->Height - 15 * 7;
        txtHelper.SetInsertionPos(2, top);
        txtHelper.SetForegroundColor(D3DXCOLOR(1.0f, 0.75f, 0.0f, 1.0f));
        txtHelper.DrawTextLine(L"Controls:");

        txtHelper.SetInsertionPos(20, top + 15);
        txtHelper.DrawTextLine(L"Pause: Space bar\n"
                               L"Scrub: Left and right keys (Alt: a hundredth of a second)\n"
                               L"Speed: Up and down keys\n"
                               L"Previous and next scene: Page up and page down\n"
                               L"Restart: R\n");

        txtHelper.SetInsertionPos(420, top + 15);
        txtHelper.DrawTextLine(L"Hide help: F1\n"
                               L"Hide this text and the buttons: Tab\n"
                               L"Full screen: Alt + Enter\n"
                               L"Quit: ESC\n");
    }
    else
    {
        txtHelper.SetInsertionPos(2, pd3dsdBackBuffer->Height - 15 * 2);
        txtHelper.SetForegroundColor(D3DXCOLOR(1.0f, 1.0f, 1.0f, 1.0f));
        txtHelper.DrawTextLine(L"Press F1 for help");
    }
    txtHelper.End();
}

//--------------------------------------------------------------------------------------
// Before handling window messages, DXUT passes incoming windows
// messages to the application through this callback function. If the application sets
// *pbNoFurtherProcessing to TRUE, then DXUT will not process this message.
//--------------------------------------------------------------------------------------
LRESULT CALLBACK MsgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, bool *pbNoFurtherProcessing, void *pUserContext)
{
  // Always allow dialog resource manager calls to handle global messages
  // so GUI state is updated correctly
    *pbNoFurtherProcessing = g_DialogResourceManager.MsgProc(hWnd, uMsg, wParam, lParam);
    if (*pbNoFurtherProcessing)
    {
        return 0;
    }

    if (g_SettingsDlg.IsActive())
    {
        g_SettingsDlg.MsgProc(hWnd, uMsg, wParam, lParam);
        return 0;
    }

  // Give the dialogs a chance to handle the message first
    *pbNoFurtherProcessing = g_HUD.MsgProc(hWnd, uMsg, wParam, lParam);
    if (*pbNoFurtherProcessing)
    {
        return 0;
    }

    return 0;
}

void CALLBACK KeyboardProc(UINT nChar, bool bKeyDown, bool bAltDown, void *pUserContext)
{
    if (bKeyDown)
    {
        if (!gIntro.isFinished())
        {
            gIntro.skip();
            return;
        }

        double speedModifier = 1.0;
        if (bAltDown)
        {
            speedModifier = 0.01;
        }

        switch (nChar)
        {
        case VK_F1:
            g_bShowHelp = !g_bShowHelp;
            break;
        case VK_UP:
            gClock.faster();
            break;
        case VK_DOWN:
            gClock.slower();
            break;
        case VK_LEFT:
            gClock.back(1.0 * speedModifier);
            break;
        case VK_RIGHT:
            gClock.forward(1.0 * speedModifier);
            break;
        case VK_SPACE:
            gClock.togglePause();
            break;
        case VK_NUMPAD3:
            break;
        case VK_NUMPAD9:
            break;
        case 'R':
            gClock.restart();
            break;
        case VK_PRIOR: {
      // the start of the part playing, or the previous part when just after its start
            double const time = gClock.time();
            unsigned part = demo_parts::partAt(time);
            if (part > 0 && time - demo_parts::parts()[part].time < 1.0)
            {
                --part;
            }
            jumpToPart(part);
            break;
        }
        case VK_NEXT:
            jumpToPart(demo_parts::partAt(gClock.time()) + 1);
            break;
        case VK_TAB:
            g_bShowOverlay = !g_bShowOverlay;
            g_HUD.SetVisible(g_bShowOverlay);
            CDXUTDialog::ClearFocus();
            break;
        }
    }
}

void CALLBACK OnGUIEvent(UINT nEvent, int nControlID, CDXUTControl *pControl, void *pUserContext)
{
    switch (nControlID)
    {
    case IDC_TOGGLEFULLSCREEN:
        DXUTToggleFullScreen();
        break;
    case IDC_CHANGEDEVICE:
        g_SettingsDlg.SetActive(!g_SettingsDlg.IsActive());
        break;
    case IDC_PAUSE:
        gClock.togglePause();
        break;
    case IDC_RESTART:
        gClock.restart();
        if (gClock.isPaused())
        {
            gClock.togglePause();
        }
        break;
    case IDC_JUMPTO:
        if (nEvent == EVENT_COMBOBOX_SELECTION_CHANGED)
        {
            CDXUTComboBox *jumpTo = (CDXUTComboBox *)pControl;
            unsigned const part = (unsigned)(size_t)jumpTo->GetSelectedData();
            if (part != demo_parts::partAt(gClock.time()))
            {
                jumpToPart(part);
            }
        }
        break;
    }
  // the keys go to the demo again, not to the control clicked: space would press the button again, the arrows
  // would change the scene in the list
    CDXUTDialog::ClearFocus();
}

//--------------------------------------------------------------------------------------
// This callback function will be called immediately after the Direct3D device has
// entered a lost state and before IDirect3DDevice9::Reset is called. Resources created
// in the OnResetDevice callback should be released here, which generally includes all
// D3DPOOL_DEFAULT resources. See the "Lost Devices" section of the documentation for
// information about lost devices.
//--------------------------------------------------------------------------------------
void CALLBACK OnLostDevice(void *pUserContext)
{
    gScreenEffects.onLostDevice();
    gIntro.onLostDevice();
    g_DialogResourceManager.OnLostDevice();
    g_SettingsDlg.OnLostDevice();
    if (g_pFont)
    {
        g_pFont->OnLostDevice();
    }
    if (g_pEffect)
    {
        g_pEffect->OnLostDevice();
    }
  // created again by every OnResetDevice
    D3D_RELEASE_CHECKED(g_pSprite);
#if D3D_LEAK_CHECK
    gResetBalance.check(DXUTGetD3DDevice());
#endif
}

//--------------------------------------------------------------------------------------
// This callback function will be called immediately after the Direct3D device has
// been destroyed, which generally happens as a result of application termination or
// windowed/full screen toggles. Resources created in the OnCreateDevice callback
// should be released here, which generally includes all D3DPOOL_MANAGED resources.
//--------------------------------------------------------------------------------------
void CALLBACK OnDestroyDevice(void *pUserContext)
{
    gDemo.reset();
    gScreenEffects.onDestroyDevice();
    gIntro.onDestroyDevice();
    gMusic.stop();
    g_DialogResourceManager.OnDestroyDevice();
    g_SettingsDlg.OnDestroyDevice();
    D3D_RELEASE_CHECKED(g_pEffect);
    D3D_RELEASE_CHECKED(g_pFont);
    D3D_RELEASE_CHECKED(g_pSprite);
#if D3D_LEAK_CHECK
    gCreateBalance.check(DXUTGetD3DDevice());
#endif
}
