#include "MusicPlayer.h"

#include <fstream>
#include <stdexcept>
#include <string.h>

namespace mutalisk
{

namespace
{
  struct ChunkHeader
  {
    char id[4];
    DWORD size;

    bool is(char const* name) const { return memcmp(id, name, sizeof(id)) == 0; }
  };

  bool readChunkHeader(std::ifstream& file, ChunkHeader& header)
  {
    return !file.read(reinterpret_cast<char*>(&header), sizeof(header)).fail();
  }
}

MusicPlayer::MusicPlayer()
: mDevice(0), mBytesPerSecond(0), mBlockAlign(0), mStartByte(0)
{
  memset(&mBuffer, 0, sizeof(mBuffer));
}

MusicPlayer::~MusicPlayer()
{
  stop();
  if(mDevice)
    waveOutClose(mDevice);
}

void MusicPlayer::load(std::string const& path)
{
  std::ifstream file(path.c_str(), std::ios::binary);
  ChunkHeader riff;
  char form[4];
  if(!readChunkHeader(file, riff) || !riff.is("RIFF") || file.read(form, sizeof(form)).fail() || memcmp(form, "WAVE", 4) != 0)
    throw std::runtime_error("not a WAV file: " + path);

  WAVEFORMATEX format;
  memset(&format, 0, sizeof(format));
  ChunkHeader chunk;
  while(readChunkHeader(file, chunk))
  {
    std::streamoff const next = static_cast<std::streamoff>(file.tellg()) + chunk.size + (chunk.size & 1);
    if(chunk.is("fmt "))
    {
      DWORD const wanted = (chunk.size < sizeof(format)) ? chunk.size : sizeof(format);
      file.read(reinterpret_cast<char*>(&format), wanted);
    }
    else if(chunk.is("data"))
    {
      mSamples.resize(chunk.size);
      file.read(&mSamples[0], chunk.size);
    }
    file.seekg(next);
  }
  if(format.wFormatTag != WAVE_FORMAT_PCM || mSamples.empty())
    throw std::runtime_error("only PCM WAV files are supported: " + path);

  format.cbSize = 0;
  mBytesPerSecond = format.nAvgBytesPerSec;
  mBlockAlign = format.nBlockAlign;
  if(waveOutOpen(&mDevice, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
    throw std::runtime_error("cannot open an audio output device for: " + path);
}

void MusicPlayer::play(double fromSeconds)
{
  stop();
  if(!mDevice || fromSeconds < 0.0)
    return;

  double const offset = fromSeconds * mBytesPerSecond;
  if(offset >= mSamples.size())
    return;
  mStartByte = static_cast<DWORD>(offset) / mBlockAlign * mBlockAlign;

  mBuffer.lpData = &mSamples[mStartByte];
  mBuffer.dwBufferLength = static_cast<DWORD>(mSamples.size()) - mStartByte;
  mBuffer.dwFlags = 0;
  waveOutPrepareHeader(mDevice, &mBuffer, sizeof(mBuffer));
  waveOutWrite(mDevice, &mBuffer, sizeof(mBuffer));
}

void MusicPlayer::stop()
{
  if(!mDevice || !(mBuffer.dwFlags & WHDR_PREPARED))
    return;
  waveOutReset(mDevice);
  waveOutUnprepareHeader(mDevice, &mBuffer, sizeof(mBuffer));
  mBuffer.dwFlags = 0;
}

bool MusicPlayer::isPlaying() const
{
  return (mBuffer.dwFlags & WHDR_PREPARED) && !(mBuffer.dwFlags & WHDR_DONE);
}

double MusicPlayer::position() const
{
  MMTIME time;
  time.wType = TIME_BYTES;
  waveOutGetPosition(mDevice, &time, sizeof(time));
  return static_cast<double>(mStartByte + time.u.cb) / mBytesPerSecond;
}

} // namespace mutalisk
