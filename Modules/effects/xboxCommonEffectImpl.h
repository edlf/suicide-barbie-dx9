#ifndef MUTALISK_EFFECTS__XBOX_COMMON_EFFECT_IMPL_H_
#define MUTALISK_EFFECTS__XBOX_COMMON_EFFECT_IMPL_H_

// The effects on the Xbox fixed function pipeline, in place of MutaliskUberShader.fx.
// Each setup call sets the same inputs the shader reads, as Direct3D 8 states:
// - lighting: the lights of the pass as hardware lights, material ambient = diffuse as the shader does,
//   a DirectionalExt light as two opposite directional lights over its ambient, as the PSP release does
// - alpha: the lit alpha (the lights' ambient alpha) times the opacity, in the texture factor,
//   so that vertex colors keep only multiplying the lit color
// - texture coordinates: the uv scale and offset, or the sphere map of Shiny along the camera axes,
//   as texture transforms

#include "cfg.h"
#include "BaseEffect.h"
#include "xboxPlatform.h"

namespace mutalisk
{
namespace effects
{

struct CommonEffectImpl
{
    enum
    {
        MAX_LIGHTS = 4
    };
  // a DirectionalExt light takes two hardware lights
    enum
    {
        MAX_HARDWARE_LIGHTS = 2 * MAX_LIGHTS
    };

    struct LightsPerPass
    {
        LightT const *lights[MAX_LIGHTS];
        MatrixT const *matrices[MAX_LIGHTS];
        size_t count;
    };
    typedef std::vector<LightsPerPass> LightsInPassesT;
    size_t organizeLightsInPasses(BaseEffect::Input::Lights const &lights, LightsInPassesT &lightsInPasses);

  // the lit part of the color, from the lights of one pass
    void setupLights(LightsPerPass const &input);
  // a constant color in place of the lights: color = ambient (times the vertex color)
    void setupConstantColor(ColorT const &ambient);
    void setupSurface(BaseEffect::Input const &input);
    void setupGeometry(BaseEffect::Input const &input);
    void setupBuffers(BaseEffect::Input const &input);
  // the texture coordinates of the Shiny sphere map
    void setupSphereMap(BaseEffect::Input const &input);
  // alpha = texture alpha times this
    void setAlpha(float alpha);

    void begin();
    void end();
    void pass(unsigned passIndex);

    IDirect3DDevice8 &device() const;

    float litAlpha;
    float opacity;
    unsigned passIndex;
};

} // namespace effects
} // namespace mutalisk

#endif // MUTALISK_EFFECTS__XBOX_COMMON_EFFECT_IMPL_H_
