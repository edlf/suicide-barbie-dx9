#ifndef NEWAGE_MUSIC_PLAYER_H_
#define NEWAGE_MUSIC_PLAYER_H_

#include <windows.h>
#include <mmsystem.h>
#include <string>
#include <vector>

namespace mutalisk
{

// Plays an uncompressed WAV file from any position and reports how far it got.
class MusicPlayer
{
public:
  MusicPlayer();
  ~MusicPlayer();

  // throws std::runtime_error when the file cannot be played
  void load(std::string const& path);

  void play(double fromSeconds);
  void stop();
  bool isPlaying() const;
  // position in the file, only meaningful while playing
  double position() const;

private:
  MusicPlayer(MusicPlayer const&);
  MusicPlayer& operator= (MusicPlayer const&);

  std::vector<char> mSamples;
  WAVEHDR mBuffer;
  HWAVEOUT mDevice;
  DWORD mBytesPerSecond;
  DWORD mBlockAlign;
  DWORD mStartByte;
};

} // namespace mutalisk

#endif // NEWAGE_MUSIC_PLAYER_H_
