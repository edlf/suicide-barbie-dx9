// The Xbox shell, in place of DXUT and ScenePlayer.cpp: the device, the frame loop, the gamepad,
// and the demo's sequence of loading, intro and demo.
//
// Controls in the demo, the PC keys in brackets: A pause (space), left / right scrub one second
// (left / right arrows), with the left trigger held a hundredth (alt), up / down speed (up / down arrows),
// B restart (R). Any button skips the intro. Back and Start together return to the dashboard.
// Y shows the demo time, as the PC shows it in its corner, with the free memory, the music and the frame time. On a 16:9 TV, X switches between the
// whole picture with thin bars at the sides and the picture filling the screen, cut at the top and bottom.

#include <xtl.h>
#include <stdexcept>
#include <vector>

#include <Modules/effects/xboxPlatform.h>
#include <Modules/player/DemoClock.h>
#include <Modules/player/MusicPlayer.h>
#include <Modules/player/xboxScreenArea.h>
#include <Modules/player/xboxScreenEffects.h>
#include "../Blinky.h"
#include "../Intro.h"
#include "../TestDemo.h"
#include "DebugText.h"

namespace
{
  // the disc the title runs from
  char const* const DataRoot = "D:\\";
  // the first frame after loading reports the whole loading time, as on PC
  float const MaxFrameSeconds = 0.1f;

  //------------------------------------------------------------------------------------
  // gamepad: the buttons of every connected controller, combined
  enum Button
  {
    Up = 1 << 0, Down = 1 << 1, Left = 1 << 2, Right = 1 << 3,
    Start = 1 << 4, Back = 1 << 5, LeftThumb = 1 << 6, RightThumb = 1 << 7,
    A = 1 << 8, B = 1 << 9, X = 1 << 10, Y = 1 << 11, Black = 1 << 12, White = 1 << 13,
    LeftTrigger = 1 << 14, RightTrigger = 1 << 15
  };

  class Gamepads
  {
  public:
    Gamepads() : mHeld(0), mPressed(0)
    {
      for(unsigned port = 0; port < PortCount; ++port)
        mHandles[port] = 0;
    }

    // opens the controllers connected now; later ones are picked up by poll()
    void start()
    {
      open(XGetDevices(XDEVICE_TYPE_GAMEPAD));
    }

    void poll()
    {
      DWORD insertions = 0, removals = 0;
      if(XGetDeviceChanges(XDEVICE_TYPE_GAMEPAD, &insertions, &removals))
      {
        for(unsigned port = 0; port < PortCount; ++port)
        {
          if((removals & (1 << port)) && mHandles[port])
          {
            XInputClose(mHandles[port]);
            mHandles[port] = 0;
          }
        }
        open(insertions);
      }

      unsigned held = 0;
      for(unsigned port = 0; port < PortCount; ++port)
      {
        XINPUT_STATE state;
        if(mHandles[port] && XInputGetState(mHandles[port], &state) == ERROR_SUCCESS)
          held |= buttonsOf(state.Gamepad);
      }
      mPressed = held & ~mHeld;
      mHeld = held;
    }

    unsigned held() const { return mHeld; }
    // pressed since the last poll
    unsigned pressed() const { return mPressed; }

  private:
    enum { PortCount = 4 };
    // an analog button counts as pressed past this, of 255
    enum { AnalogThreshold = 32 };

    void open(DWORD ports)
    {
      for(unsigned port = 0; port < PortCount; ++port)
        if((ports & (1 << port)) && !mHandles[port])
          mHandles[port] = XInputOpen(XDEVICE_TYPE_GAMEPAD, XDEVICE_PORT0 + port, XDEVICE_NO_SLOT, NULL);
    }

    static unsigned buttonsOf(XINPUT_GAMEPAD const& pad)
    {
      unsigned buttons = 0;
      if(pad.wButtons & XINPUT_GAMEPAD_DPAD_UP) buttons |= Up;
      if(pad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) buttons |= Down;
      if(pad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) buttons |= Left;
      if(pad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) buttons |= Right;
      if(pad.wButtons & XINPUT_GAMEPAD_START) buttons |= Start;
      if(pad.wButtons & XINPUT_GAMEPAD_BACK) buttons |= Back;
      if(pad.wButtons & XINPUT_GAMEPAD_LEFT_THUMB) buttons |= LeftThumb;
      if(pad.wButtons & XINPUT_GAMEPAD_RIGHT_THUMB) buttons |= RightThumb;
      static unsigned const Analog[8] = { A, B, X, Y, Black, White, LeftTrigger, RightTrigger };
      for(unsigned q = 0; q < 8; ++q)
        if(pad.bAnalogButtons[q] > AnalogThreshold)
          buttons |= Analog[q];
      return buttons;
    }

    HANDLE mHandles[PortCount];
    unsigned mHeld;
    unsigned mPressed;
  };

  // repeats a held button as a held key repeats on PC: once, then after a delay at a steady rate
  class Repeat
  {
  public:
    Repeat() : mHeldFor(0.0f), mSinceRepeat(0.0f) {}

    // the number of steps for this frame
    int update(bool held, bool pressed, float seconds)
    {
      if(!held)
      {
        mHeldFor = 0.0f;
        return 0;
      }
      if(pressed)
      {
        mHeldFor = 0.0f;
        mSinceRepeat = 0.0f;
        return 1;
      }
      mHeldFor += seconds;
      if(mHeldFor < 0.4f)
        return 0;
      mSinceRepeat += seconds;
      int steps = 0;
      while(mSinceRepeat >= 0.05f)
      {
        mSinceRepeat -= 0.05f;
        ++steps;
      }
      return steps;
    }

  private:
    float mHeldFor;
    float mSinceRepeat;
  };

  //------------------------------------------------------------------------------------
  // the whole back buffer
  mutalisk::ScreenArea gFullScreen = mutalisk::ScreenArea::whole(640, 480);
  // the dashboard's setting, or 720p
  bool gWidescreen = false;

  // 720p when the dashboard allows it and the console is on an HDTV cable, otherwise 640 x 480
  IDirect3DDevice8* createDevice()
  {
    IDirect3D8* d3d = Direct3DCreate8(D3D_SDK_VERSION);
    if(!d3d)
      return 0;
    D3DPRESENT_PARAMETERS parameters;
    ZeroMemory(&parameters, sizeof(parameters));
    DWORD const videoFlags = XGetVideoFlags();
    bool const hd = (videoFlags & XC_VIDEO_FLAGS_HDTV_720p) && XGetAVPack() == XC_AV_PACK_HDTV;
    parameters.BackBufferWidth = hd ? 1280 : 640;
    parameters.BackBufferHeight = hd ? 720 : 480;
    parameters.BackBufferFormat = D3DFMT_LIN_X8R8G8B8;
    parameters.BackBufferCount = 1;
    parameters.EnableAutoDepthStencil = TRUE;
    // the mirror of the phone scenes needs the stencil
    parameters.AutoDepthStencilFormat = D3DFMT_D24S8;
    parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
    parameters.FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    // the dashboard's video settings: the picture fills a widescreen TV, and is letterboxed on a 4:3 one;
    // 720p is always widescreen and progressive
    bool const widescreen = hd || (videoFlags & XC_VIDEO_FLAGS_WIDESCREEN) != 0;
    if(widescreen)
      parameters.Flags |= D3DPRESENTFLAG_WIDESCREEN;
    if(hd || (videoFlags & XC_VIDEO_FLAGS_HDTV_480p))
      parameters.Flags |= D3DPRESENTFLAG_PROGRESSIVE;
    gWidescreen = widescreen;
    gFullScreen = mutalisk::ScreenArea::whole(parameters.BackBufferWidth, parameters.BackBufferHeight);
    mutalisk::screenArea() = mutalisk::ScreenArea::fit(parameters.BackBufferWidth, parameters.BackBufferHeight, widescreen);
    IDirect3DDevice8* device = 0;
    if(FAILED(d3d->CreateDevice(0, D3DDEVTYPE_HAL, NULL, D3DCREATE_HARDWARE_VERTEXPROCESSING, &parameters, &device)))
      return 0;
    return device;
  }

  // a plain color on screen, for loading and for errors
  void showColor(IDirect3DDevice8& device, D3DCOLOR color)
  {
    device.Clear(0, NULL, D3DCLEAR_TARGET, color, 1.0f, 0);
    device.Present(NULL, NULL, NULL, NULL);
  }

  // stays on a red screen with the error, as an unrecoverable error; Back and Start still leave
  void fail(IDirect3DDevice8& device, char const* what)
  {
    OutputDebugStringA(what);
    OutputDebugStringA("\n");
    Gamepads pads;
    pads.start();
    for(;;)
    {
      pads.poll();
      if((pads.held() & (Back | Start)) == (Back | Start))
        XLaunchNewImage(NULL, NULL);
      device.Clear(0, NULL, D3DCLEAR_TARGET, D3DCOLOR_XRGB(160, 0, 0), 1.0f, 0);
      device.BeginScene();
      debug_text::draw(device, what, 40.0f, 40.0f, 2.0f, D3DCOLOR_XRGB(255, 255, 255));
      device.EndScene();
      device.Present(NULL, NULL, NULL, NULL);
    }
  }

  // the time between frames, for the overlay: the last frame's, and the average and worst of the last second
  class FrameTimes
  {
  public:
    FrameTimes() : mLast(0.0f), mAverage(0.0f), mWorst(0.0f), mSum(0.0f), mMax(0.0f), mCount(0) {}

    void add(float seconds)
    {
      mLast = seconds;
      mSum += seconds;
      mMax = (seconds > mMax) ? seconds : mMax;
      ++mCount;
      if(mSum >= 1.0f)
      {
        mAverage = mSum / mCount;
        mWorst = mMax;
        mSum = mMax = 0.0f;
        mCount = 0;
      }
    }

    float last() const { return mLast; }
    float average() const { return mAverage; }
    float worst() const { return mWorst; }

  private:
    float mLast, mAverage, mWorst;
    float mSum, mMax;
    unsigned mCount;
  };

  void renderScreenEffects(mutalisk::ScreenEffects& effects, TestDemo const& demo, float demoTime)
  {
    D3DCOLOR color;
    float const intensity = blinkyIntensity(demoTime, color);
    if(intensity > 0.0f)
    {
      bool const replace = intensity == 1.0f && color != D3DCOLOR_XRGB(0xff, 0xff, 0xff);
      effects.flash(color, intensity, replace);
    }
    else if(intensity < 0.0f)
    {
      effects.fade(-intensity);
    }
    effects.bloom(demo.ppSettings());
  }
}

void __cdecl main()
{
  XInitDevices(0, NULL);

  IDirect3DDevice8* device = createDevice();
  if(!device)
  {
    for(;;)
      Sleep(1000);
  }
  // black while loading
  showColor(*device, D3DCOLOR_XRGB(0, 0, 0));
  mutalisk::effects::gContext.device = device;

  Intro intro;
  std::auto_ptr<TestDemo> demo;
  mutalisk::ScreenEffects screenEffects;
  try
  {
    intro.onCreateDevice(*device, std::string(DataRoot) + "intro\\");
    if(FAILED(intro.onResetDevice()))
      throw std::runtime_error("cannot create the intro buffers");
    screenEffects.onCreateDevice(*device);

    demo.reset(new TestDemo());
    demo->setPath(DataRoot);
    demo->platformSetup(*device);
    demo->start();
  }
  catch(std::exception const& error)
  {
    fail(*device, error.what());
  }
  catch(...)
  {
    fail(*device, "loading failed");
  }

  mutalisk::MusicPlayer music;
  std::string musicError;
  try
  {
    music.load(std::string(DataRoot) + "music\\suicidebarbie.wma");
  }
  catch(std::exception const& error)
  {
    // the demo still runs, silently, as on PC
    musicError = error.what();
    OutputDebugStringA(error.what());
    OutputDebugStringA("\n");
  }
  mutalisk::DemoClock clock(music);

  mutalisk::ScreenArea const fullScreen = gFullScreen;
  // the overlay keeps its size on screen at 720p
  float const textScale = fullScreen.height / 480.0f;
  Gamepads pads;
  pads.start();
  Repeat scrubBack, scrubForward;
  bool showTime = false;
  bool fill = false;
  FrameTimes frameTimes;
  LARGE_INTEGER frequency, last, now;
  QueryPerformanceFrequency(&frequency);
  QueryPerformanceCounter(&last);

  for(;;)
  {
    QueryPerformanceCounter(&now);
    float seconds = static_cast<float>(now.QuadPart - last.QuadPart) / frequency.QuadPart;
    last = now;
    frameTimes.add(seconds);
    if(seconds > MaxFrameSeconds)
      seconds = MaxFrameSeconds;

    pads.poll();
    unsigned const held = pads.held(), pressed = pads.pressed();
    if((held & (Back | Start)) == (Back | Start))
      XLaunchNewImage(NULL, NULL);

    // the whole back buffer, so that the bars of a 4:3 TV stay black, then only the picture
    mutalisk::setViewport(*device, fullScreen);
    device->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
    mutalisk::setViewport(*device, mutalisk::screenArea());
    device->BeginScene();
    if(!intro.isFinished())
    {
      intro.advance(seconds);
      if(pressed)
        intro.skip();
      intro.render();
    }
    else
    {
      double const step = (held & LeftTrigger) ? 0.01 : 1.0;
      if(pressed & A) clock.togglePause();
      if(pressed & Up) clock.faster();
      if(pressed & Down) clock.slower();
      if(pressed & B) clock.restart();
      if((pressed & X) && gWidescreen)
      {
        fill = !fill;
        mutalisk::screenArea() = fill ? mutalisk::ScreenArea::fill(fullScreen.width, fullScreen.height)
          : mutalisk::ScreenArea::fit(fullScreen.width, fullScreen.height, true);
      }
      if(pressed & Y) showTime = !showTime;
      for(int q = scrubBack.update((held & Left) != 0, (pressed & Left) != 0, seconds); q > 0; --q)
        clock.back(step);
      for(int q = scrubForward.update((held & Right) != 0, (pressed & Right) != 0, seconds); q > 0; --q)
        clock.forward(step);
      clock.advance(seconds);

      demo->updateFrame(static_cast<float>(clock.time()));
      demo->renderFrame();
      renderScreenEffects(screenEffects, *demo, static_cast<float>(clock.time()));
      if(showTime)
      {
        mutalisk::setViewport(*device, fullScreen);
        MEMORYSTATUS memory;
        GlobalMemoryStatus(&memory);
        float const average = frameTimes.average();
        char text[256];
        _snprintf(text, sizeof(text), "demoTime: %0.2f @ %0.2f  free: %0.1f MB\nmusic: %s %0.2f\n"
          "frame: %0.1f ms  avg %0.1f (%0.0f fps)  max %0.1f", clock.time(), clock.speed(),
          memory.dwAvailPhys / (1024.0 * 1024.0), music.isPlaying() ? "playing" : "stopped", music.position(),
          frameTimes.last() * 1000.0f, average * 1000.0f, average > 0.0f ? 1.0f / average : 0.0f, frameTimes.worst() * 1000.0f);
        debug_text::draw(*device, text, 24.0f * textScale, 24.0f * textScale, 2.0f * textScale, D3DCOLOR_XRGB(255, 255, 0));
        if(!musicError.empty())
          debug_text::draw(*device, musicError.c_str(), 24.0f * textScale, 84.0f * textScale, 2.0f * textScale, D3DCOLOR_XRGB(255, 80, 80));
      }
    }
    device->EndScene();
    device->Present(NULL, NULL, NULL, NULL);
  }
}
