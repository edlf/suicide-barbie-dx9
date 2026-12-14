#ifndef MUTALISK_PLAYER__DEMO_CLOCK_H_
#define MUTALISK_PLAYER__DEMO_CLOCK_H_

namespace mutalisk
{
class MusicPlayer;

  // The demo time, with the viewer's controls: pause, speed and scrubbing.
  // While the music plays at normal speed it is the clock of the demo, so both stay in step;
  // paused, scrubbed at another speed, or without music, the time follows the frame time.
class DemoClock
{
  public:
    explicit DemoClock(MusicPlayer &music);

    void advance(float elapsedSeconds);

    double time() const
    {
        return mTime;
    }
    double speed() const
    {
        return mSpeed;
    }
    bool isPaused() const
    {
        return mPaused;
    }
    // whether the viewer changed the time before the last advance(), or it was the first
    bool hasJumped() const
    {
        return mJumped;
    }

    void setTime(double seconds);
    void togglePause();
    void faster();
    void slower();
    // step is 1 second normally, 0.01 for fine scrubbing
    void back(double step);
    void forward(double step);
    // back to the start at normal speed
    void restart();

  private:
    DemoClock(DemoClock const &);
    DemoClock &operator=(DemoClock const &);

    MusicPlayer &mMusic;
    double mTime;
    double mSpeed;
    double mTimeAfterLastAdvance;
    bool mPaused;
    bool mJumped;
    // stopped by the clock, to be started again; not when the music has played to its end
    bool mMusicHalted;
};

} // namespace mutalisk

#endif // MUTALISK_PLAYER__DEMO_CLOCK_H_
