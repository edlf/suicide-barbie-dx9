// The four effects of the library on the Xbox, as Lambert.cpp, Shiny.cpp, Mirror.cpp and Unlit.cpp
// are on Windows, over xboxCommonEffectImpl.cpp in place of the effect file.

#include "library/Lambert.h"
#include "library/Shiny.h"
#include "library/Mirror.h"
#include "library/Unlit.h"

#include "xboxPlatform.h"
#include "xboxCommonEffectImpl.h"

using namespace mutalisk;
using namespace mutalisk::effects;

namespace
{
struct LitImpl : public CommonEffectImpl
{
    BaseEffect::PassInfo passInfo;
    LightsInPassesT lightsInPasses;
    BaseEffect::Input::Lights const *prevLights;

    LitImpl() : prevLights(0)
    {
        lightsInPasses.resize(4);
    }

    LightsInPassesT &processLights(BaseEffect::Input::Lights const &lights)
    {
        if (this->prevLights == &lights)
        {
            return this->lightsInPasses;
        }

        this->lightsInPasses.resize(0);
        organizeLightsInPasses(lights, this->lightsInPasses);

        this->prevLights = &lights;
        return this->lightsInPasses;
    }
};
} // namespace

//------------------------------------------------------------------------------------
struct Lambert::Impl : public LitImpl
{
};

Lambert::Lambert() : mImpl(new Impl())
{
}
Lambert::~Lambert()
{
}

void Lambert::begin()
{
    mImpl->begin();
}

unsigned Lambert::passCount(Input const &i)
{
    unsigned lightPasses = static_cast<unsigned>(mImpl->processLights(i.lights).size());
    return max(1, lightPasses);
}

BaseEffect::PassInfo const &Lambert::passInfo(Input const &i, unsigned passIndex)
{
    (void)i;
    (void)passIndex;
    return mImpl->passInfo;
}

void Lambert::pass(Input const &i, unsigned passIndex)
{
    mImpl->pass(passIndex);
    mImpl->setupSurface(i);
    mImpl->setupLights(mImpl->processLights(i.lights)[passIndex]);
    mImpl->setupGeometry(i);
    mImpl->setupBuffers(i);
}

void Lambert::captureState()
{
}

void Lambert::end()
{
    mImpl->end();
}

//------------------------------------------------------------------------------------
struct Shiny::Impl : public LitImpl
{
};

Shiny::Shiny() : mImpl(new Impl())
{
}
Shiny::~Shiny()
{
}

void Shiny::begin()
{
    mImpl->begin();
}

// the light passes, then the environment map added on top
unsigned Shiny::passCount(Input const &i)
{
    unsigned lightPasses = static_cast<unsigned>(mImpl->processLights(i.lights).size());
    return max(1, lightPasses) + 1;
}

BaseEffect::PassInfo const &Shiny::passInfo(Input const &i, unsigned passIndex)
{
    (void)i;
    (void)passIndex;
    return mImpl->passInfo;
}

void Shiny::pass(Input const &i, unsigned passIndex)
{
    mImpl->pass(passIndex);
    LitImpl::LightsInPassesT const &lightsInPasses = mImpl->processLights(i.lights);
    mImpl->setupSurface(i);
    if (passIndex < lightsInPasses.size())
    {
        mImpl->setupLights(lightsInPasses[passIndex]);
    }
    else
    {
        mImpl->setupSphereMap(i);
    }
    mImpl->setupGeometry(i);
    mImpl->setupBuffers(i);
}

void Shiny::captureState()
{
}

void Shiny::end()
{
    mImpl->end();
}

//------------------------------------------------------------------------------------
// The mirror surface is not visible itself, it only marks the pixels of the reflection in the stencil buffer.
struct Mirror::Impl : public CommonEffectImpl
{
    PassInfo passInfo;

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
    mImpl->begin();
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
    mImpl->pass(passIndex);
    mImpl->setupSurface(i);
    mImpl->setupConstantColor(D3DXCOLOR(1, 1, 1, 1));
    mImpl->setupGeometry(i);
    mImpl->setupBuffers(i);
    mImpl->markStencilOnly();
}

void Mirror::captureState()
{
}

// as the effect state block does on Windows: the next effects draw without the stencil
void Mirror::end()
{
    mImpl->end();
    mImpl->device().SetRenderState(D3DRS_STENCILENABLE, FALSE);
    mImpl->device().SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
}

//------------------------------------------------------------------------------------
struct Unlit::Impl : public CommonEffectImpl
{
    PassInfo passInfo;
};

Unlit::Unlit() : mImpl(new Impl())
{
}
Unlit::~Unlit()
{
}

void Unlit::begin()
{
    mImpl->begin();
}

unsigned Unlit::passCount(Input const &i)
{
    (void)i;
    return 1;
}

BaseEffect::PassInfo const &Unlit::passInfo(Input const &i, unsigned passIndex)
{
    (void)i;
    (void)passIndex;
    return mImpl->passInfo;
}

// the texture (and vertex colors) as they are: white ambient, no lights, no emissive
void Unlit::pass(Input const &i, unsigned passIndex)
{
    mImpl->pass(passIndex);
    mImpl->setupSurface(i);
    mImpl->setupConstantColor(D3DXCOLOR(1, 1, 1, 1));
    mImpl->setupGeometry(i);
    mImpl->setupBuffers(i);
}

void Unlit::captureState()
{
}

void Unlit::end()
{
    mImpl->end();
}
