#ifndef INTRO_H_
#define INTRO_H_

#if defined _XBOX
#include <xtl.h>
#else
#include <d3d9.h>
#include <d3dx9.h>
#endif
#include <string>
#include <vector>
#include <Modules/mutalisk/com_ptr.h>

// The animated intro of the PSP release: looping logo, blinking dots, group name and the PSP logo.
// It is drawn at the PSP resolution and stretched to the back buffer.
// Intro.cpp holds the animation, dx9Intro.cpp and xboxIntro.cpp the drawing.
class Intro
{
  public:
#if defined _XBOX
    typedef IDirect3DDevice8 Device;
    typedef IDirect3DTexture8 NativeTexture;
#else
    typedef IDirect3DDevice9 Device;
    typedef IDirect3DTexture9 NativeTexture;
#endif

    Intro();

  // throws std::runtime_error when the data cannot be loaded
    void onCreateDevice(Device &device, std::string const &dataFolder);
  // Warning: the render targets live in the default pool, release them before a device reset.
    HRESULT onResetDevice();
    void onLostDevice();
    void onDestroyDevice();

    void advance(float seconds);
  // must be called between BeginScene() and EndScene()
    void render();
    void skip();
    bool isFinished() const;

  private:
    typedef com_ptr<NativeTexture> Texture;

  // the PSP screen
    enum
    {
        ScreenWidth = 480,
        ScreenHeight = 272
    };

    enum Image
    {
        CenterDot,
        WhiteDot,
        BlueDot,
        RedDot,
        TextLeft,
        TextRight,
        LogoLeft,
        LogoRight,
        ImageCount
    };

    std::vector<Texture> loadFrames(std::string const &path) const;

    void drawStep();
    void drawLogoLoop(float time, float fadeOut);
    void drawDots(float time, float fadeOut);
    void drawGroupName(float time, float fadeOut);
    void drawPspLogo(float time);

  // the platform's drawing
    Texture loadImage(std::string const &path) const;
  // grey levels 0..255, one per pixel, row by row
    Texture createFrame(unsigned width, unsigned height, std::vector<unsigned char> const &levels) const;
    void beginRender();
    void selectBuffer(int buffer);
    void endRender(int buffer);
  // weights in the range 0..255: a target weight of zero selects alpha blending
    void drawBlended(NativeTexture *texture, int x, int y, int sourceWeight, int targetWeight);
    void drawTexture(NativeTexture *texture, int x, int y, D3DCOLOR color);
    void clearArea(int left, int top, int width, int height);
    void drawRectangle(float left, float top, float width, float height, D3DCOLOR color, float uMax, float vMax);

    Device *mDevice;
    Texture mImages[ImageCount];
    std::vector<Texture> mWideFrames;
    std::vector<Texture> mNarrowFrames;
  // drawn to alternately and never cleared, which leaves the trails of the PSP double buffering
    Texture mBuffers[2];
#if !defined _XBOX
    com_ptr<IDirect3DStateBlock9> mSavedState;
#else
    com_ptr<IDirect3DSurface8> mBackBuffer;
    com_ptr<IDirect3DSurface8> mDepthBuffer;
#endif

    float mElapsed;
    int mSteps;
    int mLoopFrame;
    int mBlinkFrame;
};

#endif // INTRO_H_
