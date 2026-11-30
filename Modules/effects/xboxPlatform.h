#ifndef MUTALISK_EFFECTS__XBOX_PLATFORM_H_
#define MUTALISK_EFFECTS__XBOX_PLATFORM_H_

#include "cfg.h"
#include <xtl.h>
#include <Modules/mutalisk/xboxPlatform.h>
#include <Modules/mutalisk/scene.h>

namespace mutalisk { namespace effects {

  struct Context {
    IDirect3DDevice8*  device;
    // set while a mirror reflection is drawn, which reverses the winding of the triangles
    bool        reflected;

    // what the effect pass set for the next draw, applied by commitDraw()
    D3DMATERIAL8    material;
    D3DCOLORVALUE    vertexColorTint;  // the material color when vertex colors replace it
    float        litAlpha;
    float        opacity;
    bool        textured;

    Context() : device(0), reflected(false), litAlpha(1.0f), opacity(1.0f), textured(false)
    {
      ZeroMemory(&material, sizeof(material));
      vertexColorTint.r = vertexColorTint.g = vertexColorTint.b = vertexColorTint.a = 1.0f;
    }
  };
  extern Context gContext;

  // called by the renderer right before each draw: the states that depend on the vertex format
  void commitDraw(bool vertexColors);

  typedef mutalisk::data::scene::Light  LightT;
  typedef IDirect3DBaseTexture8      TextureT;
  typedef D3DXMATRIX            MatrixT;
  typedef D3DXVECTOR4            VecT;
  typedef D3DXCOLOR            ColorT;

} // namespace effects
} // namespace mutalisk

#endif // MUTALISK_EFFECTS__XBOX_PLATFORM_H_
