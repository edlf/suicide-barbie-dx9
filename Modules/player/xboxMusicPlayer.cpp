// MusicPlayer on the Xbox: the track as WMA (BarbieData\music\suicidebarbie.wma, Xbox\EncodeMusic.ps1),
// decoded by the XDK's WMA decoder into a DirectSound stream.
//
// A thread of its own owns the decoder and the stream: it seeks, decodes into a few packets and keeps them
// queued. play() and stop() only leave it a request, and position() reads what it reports, so decoding never
// holds up a frame. The position is the start plus the time on the sound hardware's own 48 kHz sample clock
// since the first packet was queued, never past the samples queued. The thread itself is no clock: it is late
// whenever it decodes or reads the disc, and a position counted from what it noticed stood still for a packet
// (0.19 seconds) about once a second and then jumped, which made the demo hitch.

#include "MusicPlayer.h"

#include <stdexcept>
#include <vector>

namespace mutalisk
{

namespace
{
unsigned const PacketCount = 4;
  // about 0.19 seconds of 44.1 kHz stereo each
DWORD const PacketBytes = 32768;
DWORD const LookaheadBytes = 64 * 1024;
  // the rate of DirectSoundGetSampleTime()
double const HardwareSamplesPerSecond = 48000.0;

enum Request
{
    NoRequest,
    PlayRequest,
    StopRequest
};

class Lock
{
  public:
    explicit Lock(CRITICAL_SECTION &section) : mSection(section)
    {
        EnterCriticalSection(&mSection);
    }
    ~Lock()
    {
        LeaveCriticalSection(&mSection);
    }

  private:
    Lock &operator=(Lock const &);
    CRITICAL_SECTION &mSection;
};
} // namespace

struct MusicPlayer::Stream
{
    Stream()
        : sound(0), stream(0), decoder(0), thread(0), wake(0), quit(false), bytesPerSecond(0), blockAlign(0), durationSeconds(0.0), request(NoRequest),
          requestedSeconds(0.0), playing(false), startSeconds(0.0), queuedBytes(0), clockStarted(false), anchorSeconds(0.0), anchorSample(0), lastSample(0),
          lastSeconds(0.0), lastSeekWanted(0), lastSeekActual(0), lastSeekFound(true), lastSeekMilliseconds(0), lastStartMilliseconds(0), active(false),
          ended(false), skipBytes(0)
    {
        InitializeCriticalSection(&lock);
        requestedAt.QuadPart = 0;
        buffers.resize(PacketCount * PacketBytes);
        for (unsigned q = 0; q < PacketCount; ++q)
        {
            status[q] = XMEDIAPACKET_STATUS_SUCCESS;
            sizes[q] = 0;
            queued[q] = false;
        }
    }

    ~Stream()
    {
        if (thread)
        {
            quit = true;
            SetEvent(wake);
            WaitForSingleObject(thread, INFINITE);
            CloseHandle(thread);
        }
        if (wake)
        {
            CloseHandle(wake);
        }
        if (stream)
        {
            stream->Flush();
            stream->Release();
        }
        if (decoder)
        {
            decoder->Release();
        }
        if (sound)
        {
            sound->Release();
        }
        DeleteCriticalSection(&lock);
    }

  // the thread's loop: requests first, then keep the packets queued
    void work()
    {
        while (!quit)
        {
            WaitForSingleObject(wake, 5);

            Request taken;
            double seconds;
            {
                Lock locked(lock);
                taken = request;
                seconds = requestedSeconds;
                request = NoRequest;
            }
            if (taken != NoRequest)
            {
                stream->Flush();
                DirectSoundDoWork();
                for (unsigned q = 0; q < PacketCount; ++q)
                {
                    queued[q] = false;
                }
                active = false;
                if (taken == PlayRequest)
                {
                    start(seconds);
                }
            }
            if (active)
            {
                refill();
            }
            DirectSoundDoWork();
        }
    }

  // seeks to a packet of the file before the time, then skips the decoded samples up to it.
  // The file has no index: a seek lands up to a second off, either way. Landing after the time, it asks
  // a little earlier again, rather than decoding the whole track from the start up to it, which took
  // seconds late in the demo and left it standing still on resuming.
    void start(double seconds)
    {
        LARGE_INTEGER began;
        QueryPerformanceCounter(&began);
        DWORD const wanted = static_cast<DWORD>(seconds * 1000.0);
        DWORD actual = 0;
        bool found = false;
        for (DWORD earlier = 0; !found && earlier <= 8000; earlier += 1000)
        {
            DWORD const asked = (wanted > earlier) ? wanted - earlier : 0;
            found = SUCCEEDED(decoder->SeekToTime(asked, &actual)) && actual <= wanted;
            if (asked == 0)
            {
                break;
            }
        }
        if (!found)
        {
            decoder->SeekToTime(0, &actual);
            actual = 0;
        }
        skipBytes = static_cast<DWORD>((seconds - actual / 1000.0) * bytesPerSecond) / blockAlign * blockAlign;
        LARGE_INTEGER now, frequency;
        QueryPerformanceCounter(&now);
        QueryPerformanceFrequency(&frequency);
        {
            Lock locked(lock);
            lastSeekWanted = wanted;
            lastSeekActual = actual;
            lastSeekFound = found;
            lastSeekMilliseconds = static_cast<DWORD>((now.QuadPart - began.QuadPart) * 1000 / frequency.QuadPart);
            requestedAt = began;
        }
        ended = false;
        active = true;
        Lock locked(lock);
        queuedBytes = 0;
        clockStarted = false;
    }

  // fills one packet with decoded samples; false at the end of the track
    bool decode(unsigned char *buffer, DWORD &size)
    {
        size = 0;
        while (size < PacketBytes)
        {
            DWORD got = 0;
            XMEDIAPACKET packet;
            ZeroMemory(&packet, sizeof(packet));
            packet.pvBuffer = buffer + size;
            packet.dwMaxSize = PacketBytes - size;
            packet.pdwCompletedSize = &got;
            if (FAILED(decoder->Process(NULL, &packet)) || got == 0)
            {
                return size > 0;
            }
            if (skipBytes > 0)
            {
                DWORD const skipped = (got < skipBytes) ? got : skipBytes;
                memmove(buffer + size, buffer + size + skipped, got - skipped);
                skipBytes -= skipped;
                got -= skipped;
            }
            size += got;
        }
        return true;
    }

    void refill()
    {
        bool anyQueued = false;
        for (unsigned q = 0; q < PacketCount; ++q)
        {
            if (queued[q] && status[q] == XMEDIAPACKET_STATUS_PENDING)
            {
                anyQueued = true;
                continue;
            }
            queued[q] = false;
            if (ended)
            {
                continue;
            }

            unsigned char *const buffer = &buffers[q * PacketBytes];
            if (!decode(buffer, sizes[q]))
            {
                ended = true;
            }
            if (sizes[q] == 0)
            {
                continue;
            }

            status[q] = XMEDIAPACKET_STATUS_PENDING;
            XMEDIAPACKET packet;
            ZeroMemory(&packet, sizeof(packet));
            packet.pvBuffer = buffer;
            packet.dwMaxSize = sizes[q];
            packet.pdwStatus = &status[q];
            if (SUCCEEDED(stream->Process(&packet, NULL)))
            {
                queued[q] = true;
                anyQueued = true;
        // the stream plays from its first packet on: the sample clock counts from here
                Lock locked(lock);
                queuedBytes += sizes[q];
                if (!clockStarted)
                {
                    clockStarted = true;
                    anchorSeconds = lastSeconds = startSeconds;
                    anchorSample = lastSample = DirectSoundGetSampleTime();
                    LARGE_INTEGER now, frequency;
                    QueryPerformanceCounter(&now);
                    QueryPerformanceFrequency(&frequency);
                    lastStartMilliseconds = static_cast<DWORD>((now.QuadPart - requestedAt.QuadPart) * 1000 / frequency.QuadPart);
                }
            }
        }
        if (ended && !anyQueued)
        {
            active = false;
            Lock locked(lock);
            playing = false;
        }
    }

    static DWORD WINAPI entry(LPVOID context)
    {
        static_cast<Stream *>(context)->work();
        return 0;
    }

    LPDIRECTSOUND sound;
    LPDIRECTSOUNDSTREAM stream;
    XWmaFileMediaObject *decoder;
    HANDLE thread;
    HANDLE wake;
    volatile bool quit;
    CRITICAL_SECTION lock;

    DWORD bytesPerSecond;
    DWORD blockAlign;
    double durationSeconds;

  // under the lock: the request of play() or stop()
    Request request;
    double requestedSeconds;
  // under the lock: what position() reads
    bool playing;
    double startSeconds;
    DWORD queuedBytes;
  // the sample clock from the first packet on, the anchor moved when the clock restarts from 0
    bool clockStarted;
    double anchorSeconds;
    DWORD anchorSample;
    DWORD lastSample;
    double lastSeconds;
  // under the lock: the last seek, for the debug overlay
    DWORD lastSeekWanted;
    DWORD lastSeekActual;
    bool lastSeekFound;
    DWORD lastSeekMilliseconds;
    DWORD lastStartMilliseconds;
    LARGE_INTEGER requestedAt;

  // the thread's own
    bool active;
    bool ended;
    DWORD skipBytes;
    std::vector<unsigned char> buffers;
    DWORD status[PacketCount];
    DWORD sizes[PacketCount];
    bool queued[PacketCount];
};

MusicPlayer::MusicPlayer() : mStream(0)
{
}

MusicPlayer::~MusicPlayer()
{
    delete mStream;
}

void MusicPlayer::load(std::string const &path)
{
    delete mStream;
    mStream = 0;
    std::auto_ptr<Stream> stream(new Stream());

    WAVEFORMATEX compressed;
  // yields as it decodes (yield rate 1): with 0 it kept the one CPU for a whole packet, and the frame
  // being drawn waited
    if (FAILED(WmaCreateDecoderEx(path.c_str(), NULL, FALSE, LookaheadBytes, 1, 1, &compressed, &stream->decoder)))
    {
        throw std::runtime_error("cannot open the music: " + path);
    }
    WMAXMOFileHeader header;
    if (FAILED(stream->decoder->GetFileHeader(&header)))
    {
        throw std::runtime_error("cannot read the music's header: " + path);
    }

  // the decoder gives 16 bit samples
    WAVEFORMATEX format;
    ZeroMemory(&format, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = static_cast<WORD>(header.dwNumChannels);
    format.nSamplesPerSec = header.dwSampleRate;
    format.wBitsPerSample = 16;
    format.nBlockAlign = static_cast<WORD>(format.nChannels * 2);
    format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
    stream->bytesPerSecond = format.nAvgBytesPerSec;
    stream->blockAlign = format.nBlockAlign;
    stream->durationSeconds = header.dwDuration / 1000.0;

    if (FAILED(DirectSoundCreate(NULL, &stream->sound, NULL)))
    {
        throw std::runtime_error("cannot open DirectSound for: " + path);
    }
    DSSTREAMDESC description;
    ZeroMemory(&description, sizeof(description));
    description.dwMaxAttachedPackets = PacketCount;
    description.lpwfxFormat = &format;
    if (FAILED(DirectSoundCreateStream(&description, &stream->stream)))
    {
        throw std::runtime_error("cannot create a sound stream for: " + path);
    }

    stream->wake = CreateEvent(NULL, FALSE, FALSE, NULL);
    stream->thread = CreateThread(NULL, 0, &Stream::entry, stream.get(), 0, NULL);
    if (!stream->wake || !stream->thread)
    {
        throw std::runtime_error("cannot start the music thread for: " + path);
    }
    mStream = stream.release();
}

void MusicPlayer::play(double fromSeconds)
{
    if (!mStream)
    {
        return;
    }
    Lock locked(mStream->lock);
    if (fromSeconds < 0.0 || (mStream->durationSeconds > 0.0 && fromSeconds >= mStream->durationSeconds))
    {
        mStream->request = StopRequest;
        mStream->playing = false;
    }
    else
    {
        mStream->request = PlayRequest;
        mStream->requestedSeconds = fromSeconds;
        mStream->playing = true;
        mStream->startSeconds = fromSeconds;
        mStream->queuedBytes = 0;
        mStream->clockStarted = false;
    }
    SetEvent(mStream->wake);
}

void MusicPlayer::stop()
{
    if (!mStream)
    {
        return;
    }
    Lock locked(mStream->lock);
    if (!mStream->playing && mStream->request != PlayRequest)
    {
        return;
    }
    mStream->request = StopRequest;
    mStream->playing = false;
    SetEvent(mStream->wake);
}

bool MusicPlayer::isPlaying() const
{
    if (!mStream)
    {
        return false;
    }
    Lock locked(mStream->lock);
    return mStream->playing;
}

std::string MusicPlayer::debugText() const
{
    if (!mStream)
    {
        return "no music";
    }
    Stream &s = *mStream;
    Lock locked(s.lock);
    char text[128];
    _snprintf(text,
              sizeof(text),
              "seek %0.2f to %0.2f%s in %u ms, sound after %u ms",
              s.lastSeekWanted / 1000.0,
              s.lastSeekActual / 1000.0,
              s.lastSeekFound ? "" : " (from 0)",
              s.lastSeekMilliseconds,
              s.lastStartMilliseconds);
    text[sizeof(text) - 1] = 0;
    return text;
}

double MusicPlayer::position() const
{
    if (!mStream)
    {
        return 0.0;
    }
    Stream &s = *mStream;
    Lock locked(s.lock);
  // still seeking and decoding: the music has not started
    if (!s.clockStarted)
    {
        return s.startSeconds;
    }

    DWORD const sample = DirectSoundGetSampleTime();
  // the counter can restart from 0: go on from where it was
    if (sample < s.lastSample)
    {
        s.anchorSeconds = s.lastSeconds;
        s.anchorSample = sample;
    }
    s.lastSample = sample;
    double seconds = s.anchorSeconds + (sample - s.anchorSample) / HardwareSamplesPerSecond;
  // never past what was queued, should the thread fall behind and the stream run dry
    double const queuedUpTo = s.startSeconds + static_cast<double>(s.queuedBytes) / s.bytesPerSecond;
    seconds = (seconds < queuedUpTo) ? seconds : queuedUpTo;
    s.lastSeconds = seconds;
    return seconds;
}

} // namespace mutalisk
