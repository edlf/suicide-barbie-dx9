#include "XboxMenu.h"
#include "DebugText.h"
#include "../DemoParts.h"

#include <stdio.h>

namespace
{
demo_parts::Part const *const Scenes = demo_parts::parts();
unsigned const SceneCount = demo_parts::Count;

D3DCOLOR const Shade = D3DCOLOR_ARGB(200, 0, 0, 0);
D3DCOLOR const Panel = D3DCOLOR_ARGB(235, 18, 22, 40);
D3DCOLOR const TitleBar = D3DCOLOR_ARGB(255, 40, 70, 150);
D3DCOLOR const Highlight = D3DCOLOR_ARGB(255, 225, 225, 225);
D3DCOLOR const Text = D3DCOLOR_XRGB(225, 225, 225);
D3DCOLOR const SelectedText = D3DCOLOR_XRGB(10, 14, 30);
D3DCOLOR const Hint = D3DCOLOR_XRGB(140, 150, 175);

unsigned wrap(unsigned row, int step, unsigned count)
{
    return static_cast<unsigned>((static_cast<int>(row) + step + static_cast<int>(count)) % static_cast<int>(count));
}
} // namespace

XboxMenu::XboxMenu() : mOpen(false), mPage(MainPage), mRow(0), mSceneRow(0)
{
}

void XboxMenu::open()
{
    mOpen = true;
    mPage = MainPage;
    mRow = 0;
}

unsigned XboxMenu::itemCount(Settings const &settings) const
{
    return settings.widescreen ? ItemCount : ItemCount - 1;
}

XboxMenu::Item XboxMenu::itemAt(unsigned row, Settings const &settings) const
{
  // without a 16:9 TV there is no choice of picture
    if (!settings.widescreen && row >= PictureItem)
    {
        ++row;
    }
    return static_cast<Item>(row);
}

void XboxMenu::describe(unsigned row, Settings const &settings, char *text, unsigned size) const
{
    switch (itemAt(row, settings))
    {
    case ResumeItem:
        _snprintf(text, size, "Resume");
        break;
    case RestartItem:
        _snprintf(text, size, "Restart demo");
        break;
    case ScenesItem:
        _snprintf(text, size, "Jump to scene  >");
        break;
    case PictureItem:
        _snprintf(text, size, "Picture:  < %s >", settings.fill ? "Fill" : "Whole");
        break;
    case OverlayItem:
        _snprintf(text, size, "Debug overlay:  < %s >", settings.overlay);
        break;
    case SpeedItem:
        _snprintf(text, size, "Speed:  < %0.2fx >", settings.speed);
        break;
    case DashboardItem:
        _snprintf(text, size, "Return to dashboard");
        break;
    default:
        text[0] = 0;
        break;
    }
    text[size - 1] = 0;
}

XboxMenu::Command XboxMenu::handle(Input input, Settings const &settings)
{
    Command command = {Command::None, 0.0};
    if (mPage == ScenePage)
    {
        switch (input)
        {
        case Up:
            mSceneRow = wrap(mSceneRow, -1, SceneCount);
            break;
        case Down:
            mSceneRow = wrap(mSceneRow, 1, SceneCount);
            break;
        case Back:
            mPage = MainPage;
            break;
        case Close:
            mOpen = false;
            command.kind = Command::Resume;
            break;
        case Select:
            mOpen = false;
            command.kind = Command::JumpTo;
            command.time = Scenes[mSceneRow].time;
            break;
        default:
            break;
        }
        return command;
    }

    unsigned const count = itemCount(settings);
    if (mRow >= count)
    {
        mRow = count - 1;
    }
    Item const item = itemAt(mRow, settings);
    switch (input)
    {
    case Up:
        mRow = wrap(mRow, -1, count);
        break;
    case Down:
        mRow = wrap(mRow, 1, count);
        break;
    case Back:
    case Close:
        mOpen = false;
        command.kind = Command::Resume;
        break;
    case Left:
    case Right:
    case Select:
        switch (item)
        {
        case PictureItem:
            command.kind = Command::TogglePicture;
            break;
        case OverlayItem:
            command.kind = Command::NextOverlay;
            break;
        case SpeedItem:
            if (input != Select)
            {
                command.kind = (input == Left) ? Command::Slower : Command::Faster;
            }
            break;
        case ResumeItem:
            if (input == Select)
            {
                mOpen = false;
                command.kind = Command::Resume;
            }
            break;
        case RestartItem:
            if (input == Select)
            {
                mOpen = false;
                command.kind = Command::Restart;
            }
            break;
        case ScenesItem:
            if (input == Select || input == Right)
            {
                mPage = ScenePage;
            }
            break;
        case DashboardItem:
            if (input == Select)
            {
                command.kind = Command::Dashboard;
            }
            break;
        default:
            break;
        }
        break;
    }
    return command;
}

void XboxMenu::draw(IDirect3DDevice8 &device, Settings const &settings, float scale) const
{
    if (!mOpen)
    {
        return;
    }

    D3DVIEWPORT8 viewport;
    device.GetViewport(&viewport);
    float const screenLeft = static_cast<float>(viewport.X), screenTop = static_cast<float>(viewport.Y);
    float const screenWidth = static_cast<float>(viewport.Width), screenHeight = static_cast<float>(viewport.Height);

    float const textScale = 2.0f * scale;
    float const line = 9.0f * textScale;
    float const rowHeight = line + 6.0f * scale;
    float const margin = 12.0f * scale;
    char const *const title = (mPage == MainPage) ? "Suicide Barbie" : "Jump to scene";
    char const *const hints = (mPage == MainPage) ? "A select   B / Start close" : "A jump   B back   Start close";

  // the rows, as text
    unsigned const count = (mPage == MainPage) ? itemCount(settings) : SceneCount;
    unsigned const selected = (mPage == MainPage) ? ((mRow < count) ? mRow : count - 1) : mSceneRow;
    char rows[SceneCount][64];
    float contentWidth = debug_text::width(hints, textScale);
    for (unsigned row = 0; row < count; ++row)
    {
        if (mPage == MainPage)
        {
            describe(row, settings, rows[row], sizeof(rows[row]));
        }
        else
        {
            int const seconds = static_cast<int>(Scenes[row].time);
            _snprintf(rows[row], sizeof(rows[row]), "%-10s %d:%02d", Scenes[row].name, seconds / 60, seconds % 60);
            rows[row][sizeof(rows[row]) - 1] = 0;
        }
        float const width = debug_text::width(rows[row], textScale);
        contentWidth = (width > contentWidth) ? width : contentWidth;
    }

    float const panelWidth = contentWidth + 4.0f * margin;
    float const titleHeight = line + 2.0f * margin;
    float const panelHeight = titleHeight + margin + count * rowHeight + margin + line + margin;
    float const left = screenLeft + (screenWidth - panelWidth) * 0.5f;
    float const top = screenTop + (screenHeight - panelHeight) * 0.5f;

    debug_text::fill(device, screenLeft, screenTop, screenWidth, screenHeight, Shade);
    debug_text::fill(device, left, top, panelWidth, panelHeight, Panel);
    debug_text::fill(device, left, top, panelWidth, titleHeight, TitleBar);
    debug_text::draw(device, title, left + 2.0f * margin, top + margin, textScale, Text);

    float y = top + titleHeight + margin;
    for (unsigned row = 0; row < count; ++row, y += rowHeight)
    {
        bool const isSelected = row == selected;
        if (isSelected)
        {
            debug_text::fill(device, left + margin, y, panelWidth - 2.0f * margin, rowHeight, Highlight);
        }
        debug_text::draw(device, rows[row], left + 2.0f * margin, y + 3.0f * scale, textScale, isSelected ? SelectedText : Text);
    }
    debug_text::draw(device, hints, left + 2.0f * margin, y + margin, textScale, Hint);
}
