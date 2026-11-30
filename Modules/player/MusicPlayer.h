#ifndef NEWAGE_MUSIC_PLAYER_H_
#define NEWAGE_MUSIC_PLAYER_H_

#if defined _XBOX
#  include <xtl.h>
#else
#  include <windows.h>
#  include <mmsystem.h>
#endif
#include <string>
#include <vector>

namespace mutalisk
{

// Plays the music from any position and reports how far it got:
// an uncompressed WAV file on Windows (MusicPlayer.cpp), WMA on the Xbox (xboxMusicPlayer.cpp).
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
#if defined _XBOX
  // the last seek and how long the sound took to start, for the debug overlay
  std::string debugText() const;
#endif

private:
  MusicPlayer(MusicPlayer const&);
  MusicPlayer& operator= (MusicPlayer const&);

#if defined _XBOX
  // the decoder, the stream and the thread which feeds it
  struct Stream;
  Stream* mStream;
#else
  std::vector<char> mSamples;
  WAVEHDR mBuffer;
  HWAVEOUT mDevice;
  DWORD mBytesPerSecond;
  DWORD mBlockAlign;
  DWORD mStartByte;
#endif
};

} // namespace mutalisk

#endif // NEWAGE_MUSIC_PLAYER_H_
