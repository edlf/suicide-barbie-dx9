#include "DemoClock.h"
#include "MusicPlayer.h"

#include <math.h>

namespace mutalisk
{

namespace
{
  double const SpeedStep = 0.02;
  double const MaxSpeed = 4.0;
}

DemoClock::DemoClock(MusicPlayer& music)
: mMusic(music), mTime(0.0), mSpeed(1.0), mTimeAfterLastAdvance(-1.0), mPaused(false)
{
}

void DemoClock::advance(float elapsedSeconds)
{
  bool const userSeeked = mTime != mTimeAfterLastAdvance;
  bool const normalSpeed = fabs(mSpeed - 1.0) < SpeedStep / 2;

  if (mPaused || !normalSpeed) {
    mMusic.stop();
  } else if (userSeeked || !mMusic.isPlaying()) {
    mMusic.play(mTime);
  }

  if (mMusic.isPlaying()) {
    mTime = mMusic.position();
  } else if (!mPaused) {
    mTime += elapsedSeconds * mSpeed;
  }
  mTimeAfterLastAdvance = mTime;
}

void DemoClock::setTime(double seconds)
{
  mTime = seconds;
}

void DemoClock::togglePause()
{
  mPaused = !mPaused;
}

void DemoClock::faster()
{
  if (mSpeed <= MaxSpeed) {
    mSpeed += SpeedStep;
  }
}

void DemoClock::slower()
{
  if (mSpeed >= SpeedStep) {
    mSpeed -= SpeedStep;
  }
}

void DemoClock::back(double step)
{
  if (mTime > 1.0) {
    mTime -= step;
  } else {
    mTime = 0.0;
  }
}

void DemoClock::forward(double step)
{
  mTime += step;
}

void DemoClock::restart()
{
  mSpeed = 1.0;
  mTime = 0.0;
}

} // namespace mutalisk
