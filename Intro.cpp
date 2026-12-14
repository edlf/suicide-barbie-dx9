#include "Intro.h"

#include <fstream>
#include <stdexcept>

// The animation of the intro; the drawing is in dx9Intro.cpp and xboxIntro.cpp.

namespace
{
float const StepsPerSecond = 60.0f;
float const Duration = 11.0f;
float const PspLogoStart = 8.0f;

float saturate(float value)
{
    return (value < 0.0f) ? 0.0f : (value > 1.0f) ? 1.0f : value;
}
} // namespace

Intro::Intro() : mDevice(0), mElapsed(0.0f), mSteps(0), mLoopFrame(0), mBlinkFrame(0)
{
}

void Intro::onCreateDevice(Device &device, std::string const &dataFolder)
{
    mDevice = &device;
    mElapsed = 0.0f;
    mSteps = 0;

    char const *const fileNames[ImageCount] = {"o2.tga", "v.tga", "b.tga", "o.tga", "tA.tga", "tB.tga", "pspA.tga", "pspB.tga"};
    for (int image = 0; image < ImageCount; ++image)
    {
        mImages[image] = loadImage(dataFolder + fileNames[image]);
    }
    mWideFrames = loadFrames(dataFolder + "loop128.bin");
    mNarrowFrames = loadFrames(dataFolder + "loop16.bin");
}

// the file stores four grey levels, two bits per pixel, in the order written by CompressIntroAnim
std::vector<Intro::Texture> Intro::loadFrames(std::string const &path) const
{
    std::ifstream file(path.c_str(), std::ios::binary);
    unsigned header[3] = {0, 0, 0};
    if (file.read(reinterpret_cast<char *>(header), sizeof(header)).fail())
    {
        throw std::runtime_error("cannot load intro animation: " + path);
    }
    unsigned const frameCount = header[0];
    unsigned const width = header[1];
    unsigned const height = header[2];

    std::vector<unsigned> packed(width * height / 16);
    std::vector<unsigned char> levels(width * height);
    std::vector<Texture> frames(frameCount);
    for (unsigned frame = 0; frame < frameCount; ++frame)
    {
        if (file.read(reinterpret_cast<char *>(&packed[0]), packed.size() * sizeof(unsigned)).fail())
        {
            throw std::runtime_error("intro animation is truncated: " + path);
        }

        for (unsigned pixel = 0; pixel < width * height; ++pixel)
        {
      // sixteen pixels per word: four bytes for each of the bit pairs, from the highest pair down
            unsigned const word = packed[pixel / 16];
            unsigned const shift = 8 * (pixel % 4) + 6 - 2 * ((pixel % 16) / 4);
            levels[pixel] = static_cast<unsigned char>(((word >> shift) & 3) * 0x55);
        }
        frames[frame] = createFrame(width, height, levels);
    }
    return frames;
}

void Intro::advance(float seconds)
{
    mElapsed += seconds;
}

void Intro::skip()
{
    mElapsed = Duration;
}

bool Intro::isFinished() const
{
    return mElapsed >= Duration;
}

void Intro::render()
{
    beginRender();

  // the PSP animation runs at a fixed 60 steps per second
    int const dueSteps = static_cast<int>((mElapsed < Duration ? mElapsed : Duration) * StepsPerSecond);
    while (mSteps < dueSteps)
    {
        ++mSteps;
        selectBuffer(mSteps % 2);
        drawStep();
    }

    endRender(mSteps % 2);
}

void Intro::drawStep()
{
    float const time = mSteps / StepsPerSecond;
    if (time > PspLogoStart)
    {
        drawPspLogo(time);
        return;
    }

    float const fadeOutStart = 6.5f;
    float const fadeOut = (time > fadeOutStart) ? saturate(1.0f - (time - fadeOutStart)) : 1.0f;
    drawLogoLoop(time, fadeOut);
    drawDots(time + 3.0f, fadeOut);
    drawGroupName(time, fadeOut);
}

void Intro::drawLogoLoop(float time, float fadeOut)
{
    float const strength = saturate(time) * fadeOut;
    mLoopFrame = (mLoopFrame + 1) % static_cast<int>(mWideFrames.size());
    drawBlended(mWideFrames[mLoopFrame], 168, 48, static_cast<int>(200 * strength), static_cast<int>(160 * strength));
    drawBlended(mNarrowFrames[mLoopFrame], 168 + 128, 48, static_cast<int>(200 * strength), static_cast<int>(160 * strength));

    float const dotStrength = saturate(time * 2.0f) * fadeOut;
    drawBlended(mImages[CenterDot], 168 + 49, 88, static_cast<int>(255 * dotStrength), 0);
}

void Intro::drawDots(float time, float fadeOut)
{
    struct Dot
    {
        int column;
        int row;
        Image image;
    };
    Dot const dots[] = {
        {1, 0, WhiteDot},
        {0, 1, WhiteDot},
        {1, 1, RedDot},
        {2, 1, WhiteDot},
        {1, 2, WhiteDot},
        {3, 0, WhiteDot},
        {3, 1, WhiteDot},
        {4, 1, WhiteDot},
        {3, 2, WhiteDot},
        {5, 1, WhiteDot},
        {4, 2, WhiteDot},
        {6, 0, WhiteDot},
        {6, 1, WhiteDot},
        {5, 2, WhiteDot},
        {6, 2, WhiteDot},
        {7, 2, WhiteDot},
        {8, 2, BlueDot},
    };
    int const dotCount = _countof(dots);
    int const dotSpacing = 15;
    float const appearStart = 5.1f;
    float const appearEnd = 5.88f;
    float const blinkDuration = 0.26f;

    clearArea(100, 172, 280, 70);

    float const progress = (time - appearStart) / (appearEnd - appearStart);
    int const visible = static_cast<int>(dotCount * saturate(progress));
    int const steady = static_cast<int>(dotCount * saturate(progress - blinkDuration));
    int const blinkPhase = (++mBlinkFrame >> 1) & 1;

    for (int dot = 0; dot < visible; ++dot)
    {
        bool const lit = dot < steady || (blinkPhase ^ (dot & 1));
        drawBlended(
            mImages[dots[dot].image], 166 + dots[dot].column * dotSpacing, 175 + dots[dot].row * dotSpacing, lit ? static_cast<int>(255 * fadeOut) : 0, 0);
    }
}

void Intro::drawGroupName(float time, float fadeOut)
{
    float const appearStart = 3.5f;
    if (time <= appearStart)
    {
        return;
    }

    int const alpha = static_cast<int>(255 * saturate(time - appearStart) * fadeOut);
    drawBlended(mImages[TextLeft], 160, 225, alpha, 0);
    drawBlended(mImages[TextRight], 160 + 128, 225, alpha, 0);
}

void Intro::drawPspLogo(float time)
{
    float const fadeOutStart = 9.5f;
    float const mirrored = (time > fadeOutStart) ? time - (time - fadeOutStart) * 2.0f : time;
    int const alpha = static_cast<int>(255 * saturate(mirrored - PspLogoStart));

    clearArea(0, 0, ScreenWidth, ScreenHeight);
    drawBlended(mImages[LogoLeft], 90, 72, alpha, 0);
    drawBlended(mImages[LogoRight], 90 + 256, 72, alpha, 0);
}
