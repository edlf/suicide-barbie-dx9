#ifndef MUTALISK__DEMOPLAYER_H_
#define MUTALISK__DEMOPLAYER_H_

#include "cfg.h"
#include "platform.h"
#include <Modules/mutalisk/mutalisk.h>

namespace mutalisk
{
class BaseDemoPlayer
{
  public:
    struct Scene
    {
        std::auto_ptr<mutalisk::data::scene> blueprint;
#if defined _XBOX
      // the XDK's 2003 C++ library has no unique_ptr
        mutable std::auto_ptr<RenderableSceneT> renderable;
#else
        mutable std::unique_ptr<RenderableSceneT> renderable;
#endif
        mutable float startTime;
        std::string pathPrefix;
        float znear;
        float zfar;
      // whether the load points played by a texture plan leave its textures loaded
        mutable bool texturesWanted = false;

        Scene() : startTime(-1.0f), znear(1.0f), zfar(50.0f)
        {
        }
    };
    typedef void (*OnDrawT)(mutalisk::RenderableSceneT const &);

    struct PostProcessSettings
    {
        PostProcessSettings() : strength(0), threshold(0), srcModifier(0), dstModifier(255), quality(3)
        {
        }
        float strength;
        unsigned threshold;
        unsigned srcModifier;
        unsigned dstModifier;
        unsigned quality;
    };

  public:
    virtual ~BaseDemoPlayer()
    {
    }

    // script interface
    void clear();
    void clearZ();
    void clearColor();

    Scene const &load(Scene &scene, std::string const &sceneName);
    // the textures of a loaded scene, at the load points of the PSP release (TestDemo.cpp);
    // in the ClockPhase they only change the texture plan
    void loadTextures(Scene &scene);
    void unloadTextures(Scene &scene);
    // a plan wants no textures, then the load points played in the ClockPhase add and remove them;
    // applying it unloads the textures it does not want and loads those it does
    void startTexturePlan();
    void applyTexturePlan();
    void draw(Scene const &scene, OnDrawT onDraw, float timeScale = 1.0f);
    void draw(Scene const &scene, float timeScale = 1.0f);
    void pause(Scene const &scene)
    {
        (void)scene;
    }
    void restart(Scene const &scene);
    void restartAllScenes();
    float sceneTime(Scene const &scene);

    void ppBloom(float strength, unsigned threshold = 0, unsigned srcModifier = 0, unsigned dstModifier = 255, unsigned quality = 3);
    void blink()
    {
    }

    // getters
    unsigned frame() const
    {
        return mCurrFrame;
    }
    float time() const
    {
        return mCurrTime;
    }
    PostProcessSettings const &ppSettings() const
    {
        return mPPSettings;
    }

  public:
    // system interface
    // ClockPhase only starts the clocks of the scenes drawn, for replaying the script up to a time after a jump
    enum nPhase
    {
        UpdatePhase,
        RenderPhase,
        ClockPhase
    };
    void setPhase(nPhase phase);
    void setTime(float t);
    void setPath(std::string const &pathPrefix);
#if defined _XBOX
    void platformSetup(IDirect3DDevice8 &device);
#else
    void platformSetup(IDirect3DDevice9 &device, ID3DXEffect &defaultEffect);
#endif
    void start()
    {
        onStart();
    }
    void processJobQueue();

  protected:
    virtual void onStart() = 0;

  protected:
    RenderContextT renderContext;
    float mCurrTime;
    unsigned mCurrFrame;
    std::string mPathPrefix;
    PostProcessSettings mPPSettings;
    nPhase mPhase;

  public:
    struct IJob
    {
        virtual ~IJob()
        {
        }
        virtual void process() = 0;
    };
    std::vector<IJob *> mJobQueue;
/*  private:
    struct Job
    {
      Scene const* scene;
      float time;
      OnDrawT onDraw;
    };
    std::vector<Job>
            mJobQueue;*/

  public:
    // called after each scene is loaded, with the number loaded so far: for a loading bar
    void (*onSceneLoaded)(void *context, unsigned loaded) = 0;
    void *onSceneLoadedContext = 0;

  private:
    void startClock(Scene const &scene);

    unsigned mScenesLoaded = 0;
    std::vector<Scene const *> mLoadedScenes;

#if defined(MUTALISK_PSP)          //  texture streaming
  public:
    BaseDemoPlayer() : mPhase(UpdatePhase), m_currentLoad(0)
    {
    }
    void loadTextures(Scene &scene, bool async = true);
    void unloadTextures(Scene &scene);
    int updateTextures();

  private:
    typedef std::pair<std::string, RenderableScene::SharedResources::Texture *> QueueItem;
    std::list<QueueItem> m_texQueue;
    SceUID m_currentLoad;
    data::MtxHeader *m_currentTexture;
    RenderableScene::SharedResources::Texture *m_currentResource;
#endif
};

} // namespace mutalisk

#endif // MUTALISK__DEMOPLAYER_H_
