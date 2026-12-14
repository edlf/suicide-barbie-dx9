#ifndef NEWAGE_DX9_SCREEN_EFFECTS_H_
#define NEWAGE_DX9_SCREEN_EFFECTS_H_

#include <d3d9.h>
#include <d3dx9.h>
#include <Modules/mutalisk/com_ptr.h>

#include "DemoPlayer.h"

namespace mutalisk
{

// Full screen effects of the PSP release: colored flash, fade to black and bloom.
class ScreenEffects
{
  public:
    HRESULT onCreateDevice(IDirect3DDevice9 &device, wchar_t const *effectPath);
  // Warning: the render targets live in the default pool, release them before a device reset.
    HRESULT onResetDevice();
    void onLostDevice();
    void onDestroyDevice();

  // must be called between BeginScene() and EndScene()
    void flash(D3DCOLOR color, float intensity, bool replace);
    void fade(float intensity);
    void bloom(BaseDemoPlayer::PostProcessSettings const &settings);

  private:
    struct Quad;

    void extractBrightAreas(unsigned threshold);
    void blur(float strength, unsigned quality);
    void blurPass(IDirect3DTexture9 *source, IDirect3DTexture9 *target, D3DXVECTOR2 const &step, unsigned quality);
    void composite(unsigned sourceWeight, unsigned targetWeight);
    void drawTexture(IDirect3DTexture9 *source, IDirect3DTexture9 *target, char const *technique);
    void drawPass(IDirect3DTexture9 *source, char const *technique, unsigned width, unsigned height);
    void drawQuad(D3DCOLOR color, float width, float height);
    void blendColor(D3DCOLOR color, D3DCOLOR sourceFactor, D3DBLEND targetBlend);

    IDirect3DDevice9 *mDevice;
    com_ptr<ID3DXEffect> mEffect;
    com_ptr<IDirect3DTexture9> mSceneCopy;
    com_ptr<IDirect3DTexture9> mBright;
    com_ptr<IDirect3DTexture9> mScratch;
    com_ptr<IDirect3DStateBlock9> mSavedState;
};

} // namespace mutalisk

#endif // NEWAGE_DX9_SCREEN_EFFECTS_H_
