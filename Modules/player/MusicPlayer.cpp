#include "MusicPlayer.h"

#include <fstream>
#include <stdexcept>
#include <stdlib.h>
#include <string.h>

#define STB_VORBIS_HEADER_ONLY
#include <ThirdParty/stb/stb_vorbis.c>

namespace mutalisk
{

namespace
{
struct ChunkHeader
{
    char id[4];
    DWORD size;

    bool is(char const *name) const
    {
        return memcmp(id, name, sizeof(id)) == 0;
    }
};

bool readChunkHeader(std::ifstream &file, ChunkHeader &header)
{
    return !file.read(reinterpret_cast<char *>(&header), sizeof(header)).fail();
}

bool hasOggExtension(std::string const &path)
{
    char const extension[] = ".ogg";
    size_t const length = sizeof(extension) - 1;
    return path.size() >= length && _stricmp(path.c_str() + path.size() - length, extension) == 0;
}

  // 16 bit PCM, as both the decoder and the WAV file give it
WAVEFORMATEX pcmFormat(WORD channels, DWORD frequency)
{
    WAVEFORMATEX format;
    memset(&format, 0, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = channels;
    format.nSamplesPerSec = frequency;
    format.wBitsPerSample = 16;
    format.nBlockAlign = static_cast<WORD>(channels * 2);
    format.nAvgBytesPerSec = frequency * format.nBlockAlign;
    return format;
}
} // namespace

MusicPlayer::MusicPlayer() : mDevice(0), mBytesPerSecond(0), mBlockAlign(0), mStartByte(0)
{
    memset(&mBuffer, 0, sizeof(mBuffer));
}

MusicPlayer::~MusicPlayer()
{
    stop();
    if (mDevice)
    {
        waveOutClose(mDevice);
    }
}

void MusicPlayer::load(std::string const &path)
{
    WAVEFORMATEX format = hasOggExtension(path) ? decodeOgg(path) : readWav(path);
    mBytesPerSecond = format.nAvgBytesPerSec;
    mBlockAlign = format.nBlockAlign;
    if (waveOutOpen(&mDevice, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
    {
        throw std::runtime_error("cannot open an audio output device for: " + path);
    }
}

// the whole track at once, about 98 MB of samples, as the WAV file holds them
WAVEFORMATEX MusicPlayer::decodeOgg(std::string const &path)
{
    int channels = 0;
    int frequency = 0;
    short *samples = 0;
    int const frames = stb_vorbis_decode_filename(path.c_str(), &channels, &frequency, &samples);
    if (frames < 0)
    {
        throw std::runtime_error("cannot read the Ogg Vorbis file: " + path);
    }
    char const *const bytes = reinterpret_cast<char const *>(samples);
    mSamples.assign(bytes, bytes + size_t(frames) * channels * sizeof(short));
    free(samples);
    return pcmFormat(static_cast<WORD>(channels), static_cast<DWORD>(frequency));
}

WAVEFORMATEX MusicPlayer::readWav(std::string const &path)
{
    std::ifstream file(path.c_str(), std::ios::binary);
    ChunkHeader riff;
    char form[4];
    if (!readChunkHeader(file, riff) || !riff.is("RIFF") || file.read(form, sizeof(form)).fail() || memcmp(form, "WAVE", 4) != 0)
    {
        throw std::runtime_error("not a WAV file: " + path);
    }

    WAVEFORMATEX format;
    memset(&format, 0, sizeof(format));
    ChunkHeader chunk;
    while (readChunkHeader(file, chunk))
    {
        std::streamoff const next = static_cast<std::streamoff>(file.tellg()) + chunk.size + (chunk.size & 1);
        if (chunk.is("fmt "))
        {
            DWORD const wanted = (chunk.size < sizeof(format)) ? chunk.size : sizeof(format);
            file.read(reinterpret_cast<char *>(&format), wanted);
        }
        else if (chunk.is("data"))
        {
            mSamples.resize(chunk.size);
            file.read(&mSamples[0], chunk.size);
        }
        file.seekg(next);
    }
    if (format.wFormatTag != WAVE_FORMAT_PCM || mSamples.empty())
    {
        throw std::runtime_error("only PCM WAV files are supported: " + path);
    }

    format.cbSize = 0;
    return format;
}

void MusicPlayer::play(double fromSeconds)
{
    stop();
    if (!mDevice || fromSeconds < 0.0)
    {
        return;
    }

    double const offset = fromSeconds * mBytesPerSecond;
    if (offset >= mSamples.size())
    {
        return;
    }
    mStartByte = static_cast<DWORD>(offset) / mBlockAlign * mBlockAlign;

    mBuffer.lpData = &mSamples[mStartByte];
    mBuffer.dwBufferLength = static_cast<DWORD>(mSamples.size()) - mStartByte;
    mBuffer.dwFlags = 0;
    waveOutPrepareHeader(mDevice, &mBuffer, sizeof(mBuffer));
    waveOutWrite(mDevice, &mBuffer, sizeof(mBuffer));
}

void MusicPlayer::stop()
{
    if (!mDevice || !(mBuffer.dwFlags & WHDR_PREPARED))
    {
        return;
    }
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
