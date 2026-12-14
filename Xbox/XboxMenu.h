#ifndef XBOX_MENU_H_
#define XBOX_MENU_H_

// The menu that Start opens over the paused demo, drawn as text in boxes as XBPartitioner draws its own:
// resume, restart, jump to a scene, the picture, the overlay, the speed and the dashboard.

#include <xtl.h>

class XboxMenu
{
  public:
    enum Input
    {
        Up,
        Down,
        Left,
        Right,
        Select,
        Back,
        Close
    };

  // what the main loop does for the menu
    struct Command
    {
        enum Kind
        {
            None,
            Resume,
            Restart,
            JumpTo,
            TogglePicture,
            NextOverlay,
            Faster,
            Slower,
            Dashboard
        };
        Kind kind;
        double time; // for JumpTo
    };

  // the settings the menu shows
    struct Settings
    {
        bool widescreen; // the picture can fill the screen only on a 16:9 TV
        bool fill;
        char const *overlay; // the debug overlay's mode, by name
        double speed;
    };

    XboxMenu();

    bool isOpen() const
    {
        return mOpen;
    }
    void open();
    void close()
    {
        mOpen = false;
    }

  // Resume and JumpTo close the menu
    Command handle(Input input, Settings const &settings);
  // between BeginScene() and EndScene(), with the viewport over the whole screen
    void draw(IDirect3DDevice8 &device, Settings const &settings, float scale) const;

  private:
    enum Page
    {
        MainPage,
        ScenePage
    };
    enum Item
    {
        ResumeItem,
        RestartItem,
        ScenesItem,
        PictureItem,
        OverlayItem,
        SpeedItem,
        DashboardItem,
        ItemCount
    };

    unsigned itemCount(Settings const &settings) const;
    Item itemAt(unsigned row, Settings const &settings) const;
    void describe(unsigned row, Settings const &settings, char *text, unsigned size) const;

    bool mOpen;
    Page mPage;
    unsigned mRow;
    unsigned mSceneRow;
};

#endif // XBOX_MENU_H_
