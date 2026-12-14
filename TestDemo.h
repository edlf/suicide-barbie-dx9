#ifndef TEST_DEMO_H_
#define TEST_DEMO_H_

#include <Modules/player/cfg.h>

#include <Modules/player/Timeline.h>
#include <Modules/player/DemoPlayer.h>

class TestDemo : public mutalisk::BaseDemoPlayer
{
    typedef TestDemo SelfT;
    typedef mutalisk::Timeline<SelfT> TimelineT;
    typedef TimelineT::Item Item;

    struct Scenes
    {
        Scene walk;
        Scene walkBG;

        Scene logo;
        Scene flower;
        Scene face;
        Scene spiral;

        Scene phone1;
        Scene phone2;
        Scene phone3;
        Scene phone4;
        Scene phoneTrans;

        Scene textWalk;
        Scene textBG;
        Scene text;
        Scene jealousy;

        Scene beer1;
        Scene beer2;
        Scene garlic1;
        Scene garlic2;
        Scene mix1;
        Scene mix2;
        Scene mix3;

        Scene reload;
        Scene m16;
        Scene gun;
        Scene bullet1;
        Scene bullet2;
        Scene expGirl1BG;
        Scene expGirl2BG;
        Scene expGirl1;
        Scene expGirl2;
        Scene windowBarbie;
        Scene window;
        Scene endBack;
        Scene end;
    };

    Scenes scn;
    TimelineT timeline;
  // the scenes' items and the load points of the timeline, replayed by jumpTo()
    std::vector<Item> sceneItems;
    std::vector<Item> loadItems;
    float timeOffset;
    bool finished;

    unsigned phone2MirrorActorId;
    unsigned phone2ReflectorActorId;

  public:
    TestDemo() : timeOffset(0), finished(false)
    {
    }
  // the scenes start() loads, for a loading bar
    static unsigned sceneCount()
    {
        return sizeof(Scenes) / sizeof(Scene);
    }
  // past the end of the demo, as quitDemo() marks it
    bool isFinished() const
    {
        return finished;
    }
  // after the time was changed by the viewer: the scenes continue as if the demo had played up to it
    void jumpTo(float t);
  // start() in two steps, for loading the scenes while the intro plays: loadScenes() can run on another
  // thread, finishStart() then runs on the main thread
    void loadScenes();
    void finishStart();
    void updateFrame(float t);
    void renderFrame();
    void drawMirrorFrame(Scene const &scene, unsigned mirrorActorId, unsigned reflectedActorId);
    std::wstring getSceneName();

  protected:
    virtual void onStart();
    void replayUpTo(std::vector<Item> const &items, float t);

    void walk();
    void walk_far();
    void logo();
    void logo_x_flower();
    void face_on_flower_w_logo();
    void face_on_flower();
    void flower();
    void flower_x_spiral();
    void spiral();
    void phone1();
    void phone2();
    void phone3();
    void phone4();
//  void phone2_noMirror();
    void phone1_x__();
    void phone2_x__();
    void phone3_x__();
    void phone__x_2();
    void phone__x_3();
    void phone__x_4();

    void text0();
    void text();
    void jealousy();

    void beer1();
    void beer2();
    void garlic1();
    void garlic2();
    void mix1();
    void mix2();
    void mix3();

    void reload();
    void m16();
    void gun();
    void bullet1();
    void bullet2();
    void explodeGirl1();
    void explodeGirl2();
    void windowBarbie1();
    void windowBarbie2();
    void endBarbie0();
    void endBarbie1();
    void endBarbie2();

  // load points
    void loadStart();
    void loadFlower();
    void loadSpiral();
    void loadTextScene();
    void loadPhoneA();
    void loadPhoneB();
    void loadText();
    void loadDreamPre();
    void loadDreamA();
    void loadDreamB();
    void loadWeaponA();
    void loadWeaponB();
    void loadWindow();

    void loadEndScenes();
    void loadEnd();

    void quitDemo();
};

#endif // TEST_DEMO_H_
