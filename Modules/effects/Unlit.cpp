#include "library/Unlit.h"

#include "dx9Platform.h"
#include "dx9CommonEffectImpl.h"

using namespace mutalisk;
using namespace mutalisk::effects;

struct Unlit::Impl : public CommonEffectImpl
{
  PassInfo  passInfo;

  // As on PSP: no lights, full white ambient. Must run after setupSurface(),
  // which puts the material diffuse color into vMaterialAmbient.
  void setupAmbientOnly()
  {
    D3DXVECTOR4 white = D3DXVECTOR4(1,1,1,1);
    fx().SetValue("vMaterialAmbient", &white, sizeof(D3DXVECTOR4));
    fx().SetValue("vLightAmbient", &white, sizeof(D3DXVECTOR4));
    fx().SetInt("iNumLights", 0);
  }
};

Unlit::Unlit()
:  mImpl(new Impl())
{
}

Unlit::~Unlit()
{
}

void Unlit::begin()
{
  mImpl->passIndex = ~0U;
  mImpl->begin("Main");
}

unsigned Unlit::passCount(Input const& i)
{
  (void) i;
  return 1;
}

BaseEffect::PassInfo const& Unlit::passInfo(Input const& i, unsigned passIndex)
{
  (void) i;
  (void) passIndex;
  return mImpl->passInfo;
}

void Unlit::pass(Input const& i, unsigned passIndex)
{
  unsigned fxPass = min(1, passIndex);
  if(mImpl->passIndex != fxPass)
    mImpl->pass(fxPass);

  mImpl->setupSurface(i);
  mImpl->setupGeometry(i);
  mImpl->setupBuffers(i);
  mImpl->setupAmbientOnly();

  mImpl->commit();
}

void Unlit::captureState()
{
  mImpl->captureState();
}

void Unlit::end()
{
  mImpl->end();
  mImpl->restoreState();
}
