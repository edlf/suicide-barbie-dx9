#include "library/Mirror.h"

#include "dx9Platform.h"
#include "dx9CommonEffectImpl.h"

using namespace mutalisk;
using namespace mutalisk::effects;

// The mirror surface is not visible itself, it only marks the pixels of the reflection in the stencil buffer.
struct Mirror::Impl : public CommonEffectImpl
{
    PassInfo passInfo;

  // Warning: call after commit(), the effect file would otherwise override these states.
    void markStencilOnly()
    {
        device().SetRenderState(D3DRS_COLORWRITEENABLE, 0);
        device().SetRenderState(D3DRS_STENCILENABLE, TRUE);
        device().SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
        device().SetRenderState(D3DRS_STENCILREF, 1);
        device().SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
    }
};

Mirror::Mirror() : mImpl(new Impl())
{
}

Mirror::~Mirror()
{
}

void Mirror::begin()
{
    mImpl->passIndex = ~0U;
    mImpl->begin("Main");
}

unsigned Mirror::passCount(Input const &i)
{
    (void)i;
    return 1;
}

BaseEffect::PassInfo const &Mirror::passInfo(Input const &i, unsigned passIndex)
{
    (void)i;
    (void)passIndex;
    return mImpl->passInfo;
}

void Mirror::pass(Input const &i, unsigned passIndex)
{
    if (mImpl->passIndex != passIndex)
    {
        mImpl->pass(passIndex);
    }

    mImpl->setupSurface(i);
    mImpl->setupGeometry(i);
    mImpl->setupBuffers(i);
    mImpl->commit();
    mImpl->markStencilOnly();
}

void Mirror::captureState()
{
    mImpl->captureState();
}

void Mirror::end()
{
    mImpl->end();
    mImpl->restoreState();
}
