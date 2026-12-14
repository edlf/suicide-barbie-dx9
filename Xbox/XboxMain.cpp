// The Xbox shell, in place of DXUT and ScenePlayer.cpp: the device, the frame loop, the gamepad,
// and the demo's sequence of loading, intro and demo.
//
// Controls in the demo, the PC keys in brackets: A pause (space), left / right scrub one second
// (left / right arrows), with the left trigger held a hundredth (alt), up / down speed (up / down arrows),
// B restart (R). Any button skips the intro. Back and Start together return to the dashboard.
// Start opens a menu with the same actions and a list of the scenes to jump to.
// A 16:9 TV starts with the picture filling the screen.
// Y cycles the debug overlay: off; only the graph of the frame times; the demo time, as the PC shows it in its corner, with the free memory,
// the music and the frame time; and the same with how the frame time splits into update, CPU drawing and
// GPU time, measured by waiting for the GPU, which makes the frames slower. On a 16:9 TV, X switches between the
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
#include "DiscCache.h"
#include "XboxMenu.h"

namespace
{
  // the first frame after loading reports the whole loading time, as on PC
float const MaxFrameSeconds = 0.1f;
float const OverlayRefreshSeconds = 0.25f;

  // Timings waits for the GPU to measure it, so FrameRate shows the frame rate without that cost
enum OverlayMode
{
    OverlayOff,
    OverlayGraph,
    OverlayFrameRate,
    OverlayTimings,
    OverlayModeCount
};

char const *overlayName(OverlayMode mode)
{
    static char const *const Names[OverlayModeCount] = {"Off", "Graph", "Frame rate", "Timings"};
    return Names[mode];
}

  //------------------------------------------------------------------------------------
  // gamepad: the buttons of every connected controller, combined
enum Button
{
    Up = 1 << 0,
    Down = 1 << 1,
    Left = 1 << 2,
    Right = 1 << 3,
    Start = 1 << 4,
    Back = 1 << 5,
    LeftThumb = 1 << 6,
    RightThumb = 1 << 7,
    A = 1 << 8,
    B = 1 << 9,
    X = 1 << 10,
    Y = 1 << 11,
    Black = 1 << 12,
    White = 1 << 13,
    LeftTrigger = 1 << 14,
    RightTrigger = 1 << 15
};

class Gamepads
{
  public:
    Gamepads() : mHeld(0), mPressed(0)
    {
        for (unsigned port = 0; port < PortCount; ++port)
        {
            mHandles[port] = 0;
        }
    }

    // opens the controllers connected now; later ones are picked up by poll()
    void start()
    {
        open(XGetDevices(XDEVICE_TYPE_GAMEPAD));
    }

    void poll()
    {
        DWORD insertions = 0, removals = 0;
        if (XGetDeviceChanges(XDEVICE_TYPE_GAMEPAD, &insertions, &removals))
        {
            for (unsigned port = 0; port < PortCount; ++port)
            {
                if ((removals & (1 << port)) && mHandles[port])
                {
                    XInputClose(mHandles[port]);
                    mHandles[port] = 0;
                }
            }
            open(insertions);
        }

        unsigned held = 0;
        for (unsigned port = 0; port < PortCount; ++port)
        {
            XINPUT_STATE state;
            if (mHandles[port] && XInputGetState(mHandles[port], &state) == ERROR_SUCCESS)
            {
                held |= buttonsOf(state.Gamepad);
            }
        }
        mPressed = held & ~mHeld;
        mHeld = held;
    }

    unsigned held() const
    {
        return mHeld;
    }
    // pressed since the last poll
    unsigned pressed() const
    {
        return mPressed;
    }

  private:
    enum
    {
        PortCount = 4
    };
    // an analog button counts as pressed past this, of 255
    enum
    {
        AnalogThreshold = 32
    };

    void open(DWORD ports)
    {
        for (unsigned port = 0; port < PortCount; ++port)
        {
            if ((ports & (1 << port)) && !mHandles[port])
            {
                mHandles[port] = XInputOpen(XDEVICE_TYPE_GAMEPAD, XDEVICE_PORT0 + port, XDEVICE_NO_SLOT, NULL);
            }
        }
    }

    static unsigned buttonsOf(XINPUT_GAMEPAD const &pad)
    {
        unsigned buttons = 0;
        if (pad.wButtons & XINPUT_GAMEPAD_DPAD_UP)
        {
            buttons |= Up;
        }
        if (pad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN)
        {
            buttons |= Down;
        }
        if (pad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT)
        {
            buttons |= Left;
        }
        if (pad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT)
        {
            buttons |= Right;
        }
        if (pad.wButtons & XINPUT_GAMEPAD_START)
        {
            buttons |= Start;
        }
        if (pad.wButtons & XINPUT_GAMEPAD_BACK)
        {
            buttons |= Back;
        }
        if (pad.wButtons & XINPUT_GAMEPAD_LEFT_THUMB)
        {
            buttons |= LeftThumb;
        }
        if (pad.wButtons & XINPUT_GAMEPAD_RIGHT_THUMB)
        {
            buttons |= RightThumb;
        }
        static unsigned const Analog[8] = {A, B, X, Y, Black, White, LeftTrigger, RightTrigger};
        for (unsigned q = 0; q < 8; ++q)
        {
            if (pad.bAnalogButtons[q] > AnalogThreshold)
            {
                buttons |= Analog[q];
            }
        }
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
    Repeat() : mHeldFor(0.0f), mSinceRepeat(0.0f)
    {
    }

    // the number of steps for this frame
    int update(bool held, bool pressed, float seconds)
    {
        if (!held)
        {
            mHeldFor = 0.0f;
            return 0;
        }
        if (pressed)
        {
            mHeldFor = 0.0f;
            mSinceRepeat = 0.0f;
            return 1;
        }
        mHeldFor += seconds;
        if (mHeldFor < 0.4f)
        {
            return 0;
        }
        mSinceRepeat += seconds;
        int steps = 0;
        while (mSinceRepeat >= 0.05f)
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
IDirect3DDevice8 *createDevice()
{
    IDirect3D8 *d3d = Direct3DCreate8(D3D_SDK_VERSION);
    if (!d3d)
    {
        return 0;
    }
    D3DPRESENT_PARAMETERS parameters;
    ZeroMemory(&parameters, sizeof(parameters));
    DWORD const videoFlags = XGetVideoFlags();
    bool const hd = (videoFlags & XC_VIDEO_FLAGS_HDTV_720p) && XGetAVPack() == XC_AV_PACK_HDTV;
    parameters.BackBufferWidth = hd ? 1280 : 640;
    parameters.BackBufferHeight = hd ? 720 : 480;
    parameters.BackBufferFormat = D3DFMT_LIN_X8R8G8B8;
    // three buffers: the GPU can start a frame while the last one waits to be shown, so a frame that only
    // just misses a refresh does not hold up the next. At 720p the third costs 3.7 MB; at the demo's
    // leanest point (55 to 70 seconds, the most textures loaded) about 6 MB are free before it.
    parameters.BackBufferCount = 2;
    parameters.EnableAutoDepthStencil = TRUE;
    // the mirror of the phone scenes needs the stencil
    parameters.AutoDepthStencilFormat = D3DFMT_D24S8;
    parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
    parameters.FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    // the dashboard's video settings: the picture fills a widescreen TV, and is letterboxed on a 4:3 one;
    // 720p is always widescreen and progressive
    bool const widescreen = hd || (videoFlags & XC_VIDEO_FLAGS_WIDESCREEN) != 0;
    if (widescreen)
    {
        parameters.Flags |= D3DPRESENTFLAG_WIDESCREEN;
    }
    if (hd || (videoFlags & XC_VIDEO_FLAGS_HDTV_480p))
    {
        parameters.Flags |= D3DPRESENTFLAG_PROGRESSIVE;
    }
    gWidescreen = widescreen;
    gFullScreen = mutalisk::ScreenArea::whole(parameters.BackBufferWidth, parameters.BackBufferHeight);
    // a 16:9 TV starts filled, X or the menu shows the whole picture with thin bars at the sides
    mutalisk::screenArea() = widescreen ? mutalisk::ScreenArea::fill(parameters.BackBufferWidth, parameters.BackBufferHeight)
                                        : mutalisk::ScreenArea::fit(parameters.BackBufferWidth, parameters.BackBufferHeight, false);
    IDirect3DDevice8 *device = 0;
    if (FAILED(d3d->CreateDevice(0, D3DDEVTYPE_HAL, NULL, D3DCREATE_HARDWARE_VERTEXPROCESSING, &parameters, &device)))
    {
        return 0;
    }
    return device;
}

  // Loads the scenes on a thread of its own (TestDemo::loadScenes()) while the main thread plays the intro,
  // as the PSP release did; the main thread then finishes the start.
class SceneLoader
{
  public:
    SceneLoader() : mDemo(0), mThread(0), mLoaded(0), mScenes(1)
    {
    }

    void start(TestDemo &demo)
    {
        mDemo = &demo;
        mScenes = TestDemo::sceneCount();
        demo.onSceneLoaded = &SceneLoader::sceneLoaded;
        demo.onSceneLoadedContext = this;
        mThread = CreateThread(NULL, 0, &SceneLoader::entry, this, 0, NULL);
        if (!mThread)
        {
            throw std::runtime_error("cannot start the scene loader");
        }
      // below the main thread, which mostly waits for the next frame: the intro keeps its pace
        SetThreadPriority(mThread, THREAD_PRIORITY_BELOW_NORMAL);
    }

    // whether the thread has finished; error() then says whether it failed
    bool isDone() const
    {
        return mThread && WaitForSingleObject(mThread, 0) == WAIT_OBJECT_0;
    }
    std::string const &error() const
    {
        return mError;
    }
    float progress() const
    {
        return static_cast<float>(mLoaded) / mScenes;
    }

  private:
    static DWORD WINAPI entry(void *context)
    {
        SceneLoader &loader = *static_cast<SceneLoader *>(context);
        try
        {
            loader.mDemo->loadScenes();
        }
        catch (std::exception const &error)
        {
            loader.mError = error.what();
        }
        catch (...)
        {
            loader.mError = "loading failed";
        }
        if (loader.mError.empty() && loader.mLoaded == 0)
        {
            loader.mError = "no scenes loaded";
        }
        return 0;
    }

    static void sceneLoaded(void *context, unsigned loaded)
    {
        InterlockedExchange(const_cast<LONG *>(&static_cast<SceneLoader *>(context)->mLoaded), static_cast<LONG>(loaded));
    }

    TestDemo *mDemo;
    HANDLE mThread;
    LONG volatile mLoaded;
    unsigned mScenes;
    std::string mError;
};

  // a plain color on screen, for loading and for errors
void showColor(IDirect3DDevice8 &device, D3DCOLOR color)
{
    device.Clear(0, NULL, D3DCLEAR_TARGET, color, 1.0f, 0);
    device.Present(NULL, NULL, NULL, NULL);
}

  // stays on a red screen with the error, as an unrecoverable error; Back and Start still leave
void fail(IDirect3DDevice8 &device, char const *what)
{
    OutputDebugStringA(what);
    OutputDebugStringA("\n");
    Gamepads pads;
    pads.start();
    for (;;)
    {
        pads.poll();
        if ((pads.held() & (Back | Start)) == (Back | Start))
        {
            XLaunchNewImage(NULL, NULL);
        }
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
    // the frames in the graph, a second at 60 frames a second
    enum
    {
        HistoryCount = 60
    };

    FrameTimes() : mLast(0.0f), mAverage(0.0f), mWorst(0.0f), mSum(0.0f), mMax(0.0f), mCount(0), mNext(0)
    {
        for (unsigned q = 0; q < HistoryCount; ++q)
        {
            mFrames[q] = mSteps[q] = 0.0f;
        }
    }

    // how far the demo time moved in the frame, beside the frame's own time
    void addStep(double seconds)
    {
        mSteps[(mNext + HistoryCount - 1) % HistoryCount] = static_cast<float>(seconds);
    }

    // the frame time (bars, white) and the step of the demo time (lines, yellow) of the last frames,
    // in a box with lines at 1 and 2 frames of 60 Hz; a smooth demo has both flat and equal
    void drawGraph(IDirect3DDevice8 &device, float left, float top, float scale) const
    {
        float const width = 2.0f * scale, height = 40.0f * scale;
        float const pixelsPerSecond = height / 0.05f;
        std::vector<debug_text::Box> boxes;
        boxes.reserve(2 * HistoryCount + 3);
        debug_text::Box const background = {left, top, HistoryCount * width, height, D3DCOLOR_ARGB(160, 0, 0, 0)};
        boxes.push_back(background);
        for (unsigned q = 0; q < HistoryCount; ++q)
        {
            unsigned const index = (mNext + q) % HistoryCount;
            float const x = left + q * width;
            float const bar = (mFrames[index] * pixelsPerSecond < height) ? mFrames[index] * pixelsPerSecond : height;
            debug_text::Box const frameBar = {x, top + height - bar, width - scale, bar, D3DCOLOR_ARGB(200, 220, 220, 220)};
            boxes.push_back(frameBar);
            float step = mSteps[index] * pixelsPerSecond;
            step = (step < 0.0f) ? 0.0f : (step > height) ? height : step;
            debug_text::Box const stepMark = {x, top + height - step - scale, width, 2.0f * scale, D3DCOLOR_XRGB(255, 220, 0)};
            boxes.push_back(stepMark);
        }
        for (int frames = 1; frames <= 2; ++frames)
        {
            debug_text::Box const line = {left, top + height - frames / 60.0f * pixelsPerSecond, HistoryCount * width, 1.0f, D3DCOLOR_ARGB(200, 255, 80, 80)};
            boxes.push_back(line);
        }
        debug_text::fill(device, &boxes[0], boxes.size());
    }

    void add(float seconds)
    {
        mFrames[mNext] = seconds;
        mSteps[mNext] = 0.0f;
        mNext = (mNext + 1) % HistoryCount;
        mLast = seconds;
        mSum += seconds;
        mMax = (seconds > mMax) ? seconds : mMax;
        ++mCount;
        if (mSum >= 1.0f)
        {
            mAverage = mSum / mCount;
            mWorst = mMax;
            mSum = mMax = 0.0f;
            mCount = 0;
        }
    }

    float last() const
    {
        return mLast;
    }
    float average() const
    {
        return mAverage;
    }
    float worst() const
    {
        return mWorst;
    }

  private:
    float mLast, mAverage, mWorst;
    float mSum, mMax;
    unsigned mCount;
    float mFrames[HistoryCount];
    float mSteps[HistoryCount];
    unsigned mNext;
};

class Stopwatch
{
  public:
    Stopwatch()
    {
        QueryPerformanceFrequency(&mFrequency);
        restart();
    }

    void restart()
    {
        QueryPerformanceCounter(&mStart);
    }

    float seconds() const
    {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return static_cast<float>(now.QuadPart - mStart.QuadPart) / mFrequency.QuadPart;
    }

  private:
    LARGE_INTEGER mFrequency;
    LARGE_INTEGER mStart;
};

  // Present does not wait on the Xbox, so the CPU could queue frames ahead of the GPU until the push buffer
  // fills, and then wait in whatever call finds it full: the frames would start at uneven times, take
  // uneven steps of the demo time, and the picture would judder although the GPU shows one each refresh.
  // Each frame starts once the GPU has finished the one before the last, so that the CPU works on a frame
  // while the GPU draws the previous one, and then at the next vertical blank: the frames start in the
  // display's rhythm, and the demo time moves in steps of whole refreshes.
class FramePacer
{
  public:
    FramePacer() : mNext(0)
    {
        for (unsigned q = 0; q < FramesInFlight; ++q)
        {
            mFences[q] = 0;
        }
    }

    void waitForNextFrame()
    {
        if (mFences[mNext])
        {
            D3DDevice_BlockOnFence(mFences[mNext]);
        }
        D3DDevice_BlockUntilVerticalBlank();
    }

    // after Present
    void frameSubmitted()
    {
        mFences[mNext] = D3DDevice_InsertFence();
        mNext = (mNext + 1) % FramesInFlight;
    }

  private:
    enum
    {
        FramesInFlight = 2
    };
    DWORD mFences[FramesInFlight];
    unsigned mNext;
};

  // Where the frame time goes, for the overlay, averaged over a second: the start of the frame (gamepads,
  // menu, clearing), the update of the demo (clock, timeline, animation), its drawing on the CPU, the GPU
  // finishing the scenes, the overlay and menu with EndScene, the GPU finishing the screen effects and the
  // overlay, and Present. Much GPU time with little CPU time is the GPU's fill rate; much Present time is
  // waiting for the display.
class FramePhases
{
  public:
    enum Phase
    {
        Start,
        Update,
        Draw,
        SceneGpu,
        Overlay,
        Gpu,
        Present,
        PhaseCount
    };

    FramePhases() : mElapsed(0.0f), mCount(0)
    {
        for (unsigned q = 0; q < PhaseCount; ++q)
        {
            mSums[q] = mAverages[q] = 0.0f;
        }
    }

    void add(float const (&seconds)[PhaseCount], float frameSeconds)
    {
        for (unsigned q = 0; q < PhaseCount; ++q)
        {
            mSums[q] += seconds[q];
        }
        ++mCount;
        mElapsed += frameSeconds;
        if (mElapsed < 1.0f)
        {
            return;
        }
        for (unsigned q = 0; q < PhaseCount; ++q)
        {
            mAverages[q] = mSums[q] / mCount;
            mSums[q] = 0.0f;
        }
        mElapsed = 0.0f;
        mCount = 0;
    }

    float average(Phase phase) const
    {
        return mAverages[phase];
    }

  private:
    float mSums[PhaseCount];
    float mAverages[PhaseCount];
    float mElapsed;
    unsigned mCount;
};

void renderScreenEffects(mutalisk::ScreenEffects &effects, TestDemo const &demo, float demoTime)
{
    D3DCOLOR color;
    float const intensity = blinkyIntensity(demoTime, color);
    if (intensity > 0.0f)
    {
        bool const replace = intensity == 1.0f && color != D3DCOLOR_XRGB(0xff, 0xff, 0xff);
        effects.flash(color, intensity, replace);
    }
    else if (intensity < 0.0f)
    {
        effects.fade(-intensity);
    }
    effects.bloom(demo.ppSettings());
}
} // namespace

void __cdecl main()
{
    XInitDevices(0, NULL);

    IDirect3DDevice8 *device = createDevice();
    if (!device)
    {
        for (;;)
        {
            Sleep(1000);
        }
    }
  // black while loading
    showColor(*device, D3DCOLOR_XRGB(0, 0, 0));
    mutalisk::effects::gContext.device = device;
    float const loadingTextScale = gFullScreen.height / 480.0f;
  // the data from the hard disk, unpacked there from the disc's assets.zip the first time
    std::string dataRoot;

    Intro intro;
    std::auto_ptr<TestDemo> demo;
    SceneLoader loader;
  // whether the scenes are loaded and the start finished
    bool started = false;
    mutalisk::ScreenEffects screenEffects;
    try
    {
        dataRoot = cacheDisc(*device, loadingTextScale);
        intro.onCreateDevice(*device, dataRoot + "intro\\");
        if (FAILED(intro.onResetDevice()))
        {
            throw std::runtime_error("cannot create the intro buffers");
        }
        screenEffects.onCreateDevice(*device);

        demo.reset(new TestDemo());
        demo->setPath(dataRoot);
        demo->platformSetup(*device);
        loader.start(*demo);
    }
    catch (std::exception const &error)
    {
        fail(*device, error.what());
    }
    catch (...)
    {
        fail(*device, "loading failed");
    }

    mutalisk::MusicPlayer music;
    std::string musicError;
    try
    {
        music.load(dataRoot + "music\\suicidebarbie.wma");
    }
    catch (std::exception const &error)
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
    Repeat scrubBack, scrubForward, menuUp, menuDown;
    XboxMenu menu;
  // whether the demo was playing when the menu opened
    bool playAfterMenu = false;
    OverlayMode overlay = OverlayOff;
    bool fill = gWidescreen;
    FrameTimes frameTimes;
    FramePhases framePhases;
    FramePacer pacer;
    std::vector<debug_text::Box> overlayText;
    Stopwatch overlayAge;
    float phaseSeconds[FramePhases::PhaseCount] = {};
    LARGE_INTEGER frequency, last, now;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&last);

    for (;;)
    {
        pacer.waitForNextFrame();
        Stopwatch phase;
        QueryPerformanceCounter(&now);
        float seconds = static_cast<float>(now.QuadPart - last.QuadPart) / frequency.QuadPart;
        last = now;
        frameTimes.add(seconds);
        if (seconds > MaxFrameSeconds)
        {
            seconds = MaxFrameSeconds;
        }
    // only frames of the demo with the overlay's timings shown
        bool measurePhases = false;

        pads.poll();
        unsigned const held = pads.held(), pressed = pads.pressed();
        if ((held & (Back | Start)) == (Back | Start))
        {
            XLaunchNewImage(NULL, NULL);
        }

    // the rest of the start once the scenes are loaded, during the intro if it still plays, so that the
    // textures of the first scenes are read meanwhile
        if (!started && loader.isDone())
        {
            if (!loader.error().empty())
            {
                fail(*device, loader.error().c_str());
            }
            demo->onSceneLoaded = 0;
            try
            {
                demo->finishStart();
            }
            catch (std::exception const &error)
            {
                fail(*device, error.what());
            }
            started = true;
        }

    // the whole back buffer, so that the bars of a 4:3 TV stay black, then only the picture
        mutalisk::setViewport(*device, fullScreen);
        device->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
        mutalisk::setViewport(*device, mutalisk::screenArea());
        device->BeginScene();
        if (!intro.isFinished())
        {
            intro.advance(seconds);
            if (pressed)
            {
                intro.skip();
            }
            intro.render();
        }
        else if (!started)
        {
      // the intro was shorter than the loading, or skipped
            mutalisk::setViewport(*device, fullScreen);
            debug_text::drawProgress(*device, "Loading", loader.progress(), loadingTextScale);
        }
        else
        {
            int const backSteps = scrubBack.update((held & Left) != 0, (pressed & Left) != 0, seconds);
            int const forwardSteps = scrubForward.update((held & Right) != 0, (pressed & Right) != 0, seconds);
            int const upSteps = menuUp.update((held & Up) != 0, (pressed & Up) != 0, seconds);
            int const downSteps = menuDown.update((held & Down) != 0, (pressed & Down) != 0, seconds);
            XboxMenu::Settings const settings = {gWidescreen, fill, overlayName(overlay), clock.speed()};
            XboxMenu::Command command = {XboxMenu::Command::None, 0.0};
            if (menu.isOpen())
            {
        // one input a frame: the menu is redrawn between them
                if (pressed & Start)
                {
                    command = menu.handle(XboxMenu::Close, settings);
                }
                else if (pressed & B)
                {
                    command = menu.handle(XboxMenu::Back, settings);
                }
                else if (pressed & A)
                {
                    command = menu.handle(XboxMenu::Select, settings);
                }
                else if (upSteps)
                {
                    command = menu.handle(XboxMenu::Up, settings);
                }
                else if (downSteps)
                {
                    command = menu.handle(XboxMenu::Down, settings);
                }
                else if (backSteps)
                {
                    command = menu.handle(XboxMenu::Left, settings);
                }
                else if (forwardSteps)
                {
                    command = menu.handle(XboxMenu::Right, settings);
                }
            }
            else if ((pressed & Start) && !(held & Back))
            {
        // paused while the menu is open
                menu.open();
                playAfterMenu = !clock.isPaused();
                if (playAfterMenu)
                {
                    clock.togglePause();
                }
            }
            else
            {
                double const step = (held & LeftTrigger) ? 0.01 : 1.0;
                if (pressed & A)
                {
                    clock.togglePause();
                }
                if (pressed & Up)
                {
                    clock.faster();
                }
                if (pressed & Down)
                {
                    clock.slower();
                }
                if (pressed & B)
                {
                    command.kind = XboxMenu::Command::Restart;
                }
                if (pressed & X)
                {
                    command.kind = XboxMenu::Command::TogglePicture;
                }
                if (pressed & Y)
                {
                    command.kind = XboxMenu::Command::NextOverlay;
                }
                for (int q = backSteps; q > 0; --q)
                {
                    clock.back(step);
                }
                for (int q = forwardSteps; q > 0; --q)
                {
                    clock.forward(step);
                }
            }

            switch (command.kind)
            {
            case XboxMenu::Command::Resume:
                if (playAfterMenu && clock.isPaused())
                {
                    clock.togglePause();
                }
                break;
            case XboxMenu::Command::Restart:
            case XboxMenu::Command::JumpTo:
        // both play from there
                if (command.kind == XboxMenu::Command::Restart)
                {
                    clock.restart();
                }
                else
                {
                    clock.setTime(command.time);
                }
                if (clock.isPaused())
                {
                    clock.togglePause();
                }
                break;
            case XboxMenu::Command::TogglePicture:
                if (gWidescreen)
                {
                    fill = !fill;
                    mutalisk::screenArea() = fill ? mutalisk::ScreenArea::fill(fullScreen.width, fullScreen.height)
                                                  : mutalisk::ScreenArea::fit(fullScreen.width, fullScreen.height, true);
                }
                break;
            case XboxMenu::Command::NextOverlay:
                overlay = static_cast<OverlayMode>((overlay + 1) % OverlayModeCount);
                overlayText.clear();
                break;
            case XboxMenu::Command::Faster:
                clock.faster();
                break;
            case XboxMenu::Command::Slower:
                clock.slower();
                break;
            case XboxMenu::Command::Dashboard:
                XLaunchNewImage(NULL, NULL);
                break;
            default:
                break;
            }
            phaseSeconds[FramePhases::Start] = phase.seconds();
            phase.restart();
            double const timeBefore = clock.time();
            clock.advance(seconds);
            frameTimes.addStep(clock.time() - timeBefore);

            if (clock.hasJumped())
            {
                demo->jumpTo(static_cast<float>(clock.time()));
            }
            demo->updateFrame(static_cast<float>(clock.time()));
            phaseSeconds[FramePhases::Update] = phase.seconds();
            phase.restart();
      // at the end, as the PSP release quits; not while the overlay or the menu is open, so that the
      // ending can be watched and scrubbed: it quits once both are closed
            if (demo->isFinished() && overlay == OverlayOff && !menu.isOpen())
            {
                XLaunchNewImage(NULL, NULL);
            }
            mutalisk::updateTextureLoading();
            demo->renderFrame();
            float const sceneDrawSeconds = phase.seconds();
            if (overlay == OverlayTimings)
            {
        // only for the timings: the GPU's time for the scenes, apart from the screen effects'
                phase.restart();
                D3DDevice_BlockOnFence(D3DDevice_InsertFence());
                phaseSeconds[FramePhases::SceneGpu] = phase.seconds();
            }
            phase.restart();
            renderScreenEffects(screenEffects, *demo, static_cast<float>(clock.time()));
            phaseSeconds[FramePhases::Draw] = sceneDrawSeconds + phase.seconds();
            phase.restart();
            measurePhases = overlay == OverlayTimings;
            if (overlay != OverlayOff)
            {
                mutalisk::setViewport(*device, fullScreen);
                bool const showText = overlay != OverlayGraph;
        // laid out again only a few times a second: the numbers cannot be read faster, and the layout costs
                if (showText && (overlayText.empty() || overlayAge.seconds() >= OverlayRefreshSeconds))
                {
                    overlayAge.restart();
                    MEMORYSTATUS memory;
                    GlobalMemoryStatus(&memory);
                    float const average = frameTimes.average();
                    char timings[96] = "";
                    if (overlay == OverlayTimings)
                    {
                        _snprintf(timings,
                                  sizeof(timings),
                                  "start %0.1f upd %0.1f draw %0.1f scn %0.1f ovl %0.1f fx %0.1f pres %0.1f\n",
                                  framePhases.average(FramePhases::Start) * 1000.0f,
                                  framePhases.average(FramePhases::Update) * 1000.0f,
                                  framePhases.average(FramePhases::Draw) * 1000.0f,
                                  framePhases.average(FramePhases::SceneGpu) * 1000.0f,
                                  framePhases.average(FramePhases::Overlay) * 1000.0f,
                                  framePhases.average(FramePhases::Gpu) * 1000.0f,
                                  framePhases.average(FramePhases::Present) * 1000.0f);
                    }
                    timings[sizeof(timings) - 1] = 0;
                    char text[384];
                    _snprintf(text,
                              sizeof(text),
                              "demoTime: %0.2f @ %0.2f  free: %0.1f MB  data: %s\nmusic: %s %0.2f\n"
                              "frame: %0.1f ms  avg %0.1f (%0.0f fps)  max %0.1f\n%s%s",
                              clock.time(),
                              clock.speed(),
                              memory.dwAvailPhys / (1024.0 * 1024.0),
                              dataRoot.c_str(),
                              music.isPlaying() ? "playing" : "stopped",
                              music.position(),
                              frameTimes.last() * 1000.0f,
                              average * 1000.0f,
                              average > 0.0f ? 1.0f / average : 0.0f,
                              frameTimes.worst() * 1000.0f,
                              timings,
                              music.debugText().c_str());
                    text[sizeof(text) - 1] = 0;
                    debug_text::layout(*device, text, 24.0f * textScale, 24.0f * textScale, 2.0f * textScale, D3DCOLOR_XRGB(255, 255, 0), overlayText);
                }
                if (showText && !overlayText.empty())
                {
                    debug_text::fill(*device, &overlayText[0], overlayText.size());
                }
                frameTimes.drawGraph(*device, 24.0f * textScale, fullScreen.height - 104.0f * textScale, 2.0f * textScale);
                if (showText && !musicError.empty())
                {
                    debug_text::draw(*device, musicError.c_str(), 24.0f * textScale, 120.0f * textScale, 2.0f * textScale, D3DCOLOR_XRGB(255, 80, 80));
                }
            }
            if (menu.isOpen())
            {
                mutalisk::setViewport(*device, fullScreen);
                XboxMenu::Settings const shown = {gWidescreen, fill, overlayName(overlay), clock.speed()};
                menu.draw(*device, shown, textScale);
            }
        }
        device->EndScene();
        if (measurePhases)
        {
            phaseSeconds[FramePhases::Overlay] = phase.seconds();
      // only for the timings: waiting here keeps the CPU from starting the next frame meanwhile
            phase.restart();
            D3DDevice_BlockOnFence(D3DDevice_InsertFence());
            phaseSeconds[FramePhases::Gpu] = phase.seconds();
        }
        phase.restart();
        device->Present(NULL, NULL, NULL, NULL);
        pacer.frameSubmitted();
        if (measurePhases)
        {
            phaseSeconds[FramePhases::Present] = phase.seconds();
            framePhases.add(phaseSeconds, frameTimes.last());
        }
    }
}
