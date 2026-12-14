#include "DiscCache.h"
#include "DebugText.h"

#include <stdexcept>
#include <stdio.h>
#include <vector>
#include <zlib.h>

namespace
{
char const *const Archive = "D:\\assets.zip";
char const *const Cache = "Z:\\";
char const *const Marker = "Z:\\unpacked.txt";
DWORD const ChunkBytes = 256 * 1024;

  // the parts of a zip file read here; the entries are stored (0) or deflated (8)
DWORD const EndSignature = 0x06054b50;
DWORD const CentralSignature = 0x02014b50;
DWORD const LocalSignature = 0x04034b50;
WORD const Stored = 0;
WORD const Deflated = 8;

struct Entry
{
    std::string path;   // with backslashes, relative to the root
    WORD method;
    DWORD packedBytes;
    DWORD bytes;
    DWORD localHeader;  // offset of its local header
};

WORD wordAt(unsigned char const *p)
{
    return static_cast<WORD>(p[0] | (p[1] << 8));
}
DWORD dwordAt(unsigned char const *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<DWORD>(p[3]) << 24);
}

void fail(char const *what)
{
    throw std::runtime_error(std::string("cannot unpack the data to the hard disk: ") + what);
}

class File
{
  public:
    explicit File(HANDLE handle) : mHandle(handle)
    {
    }
    ~File()
    {
        if (mHandle != INVALID_HANDLE_VALUE)
        {
            CloseHandle(mHandle);
        }
    }
    HANDLE get() const
    {
        return mHandle;
    }
    bool valid() const
    {
        return mHandle != INVALID_HANDLE_VALUE;
    }

    bool readAt(DWORD offset, void *buffer, DWORD bytes) const
    {
        DWORD read = 0;
        return SetFilePointer(mHandle, offset, NULL, FILE_BEGIN) == offset && ReadFile(mHandle, buffer, bytes, &read, NULL) && read == bytes;
    }

  private:
    File(File const &);
    File &operator=(File const &);
    HANDLE mHandle;
};

  // the entries of the central directory, at the end of the file (no zip comment)
std::vector<Entry> readDirectory(File const &zip, DWORD zipBytes)
{
    unsigned char end[22];
    if (zipBytes < sizeof(end) || !zip.readAt(zipBytes - sizeof(end), end, sizeof(end)) || dwordAt(end) != EndSignature)
    {
        fail("assets.zip has no directory");
    }
    WORD const count = wordAt(end + 10);
    DWORD const directoryBytes = dwordAt(end + 12);
    DWORD const directoryOffset = dwordAt(end + 16);
    std::vector<unsigned char> directory(directoryBytes);
    if (!directoryBytes || !zip.readAt(directoryOffset, &directory[0], directoryBytes))
    {
        fail("cannot read the directory of assets.zip");
    }

    std::vector<Entry> entries;
    unsigned char const *p = &directory[0];
    unsigned char const *const last = p + directoryBytes;
    for (WORD q = 0; q < count; ++q)
    {
        if (p + 46 > last || dwordAt(p) != CentralSignature)
        {
            fail("the directory of assets.zip is broken");
        }
        Entry entry;
        entry.method = wordAt(p + 10);
        entry.packedBytes = dwordAt(p + 20);
        entry.bytes = dwordAt(p + 24);
        WORD const nameBytes = wordAt(p + 28), extraBytes = wordAt(p + 30), commentBytes = wordAt(p + 32);
        entry.localHeader = dwordAt(p + 42);
        if (p + 46 + nameBytes > last)
        {
            fail("the directory of assets.zip is broken");
        }
        entry.path.assign(reinterpret_cast<char const *>(p + 46), nameBytes);
        for (size_t c = 0; c < entry.path.size(); ++c)
        {
            if (entry.path[c] == '/')
            {
                entry.path[c] = '\\';
            }
        }
        if (entry.method != Stored && entry.method != Deflated)
        {
            fail("assets.zip uses a compression other than deflate");
        }
      // folders end in a slash and need no file
        if (!entry.path.empty() && entry.path[entry.path.size() - 1] != '\\')
        {
            entries.push_back(entry);
        }
        p += 46 + nameBytes + extraBytes + commentBytes;
    }
    return entries;
}

  // the folders of a path, made one after the other
void makeFolders(std::string const &path)
{
    for (size_t slash = path.find('\\'); slash != std::string::npos; slash = path.find('\\', slash + 1))
    {
        CreateDirectoryA((std::string(Cache) + path.substr(0, slash)).c_str(), NULL);
    }
}

class Unpacker
{
  public:
    Unpacker(IDirect3DDevice8 &device, float textScale, DWORD totalBytes)
        : mDevice(device), mTextScale(textScale), mTotal(totalBytes), mDone(0), mInput(ChunkBytes + 1), mOutput(ChunkBytes)
    {
    }

    void unpack(File const &zip, Entry const &entry)
    {
        unsigned char local[30];
        if (!zip.readAt(entry.localHeader, local, sizeof(local)) || dwordAt(local) != LocalSignature)
        {
            fail(entry.path.c_str());
        }
        DWORD const dataOffset = entry.localHeader + 30 + wordAt(local + 26) + wordAt(local + 28);
        if (SetFilePointer(zip.get(), dataOffset, NULL, FILE_BEGIN) != dataOffset)
        {
            fail(entry.path.c_str());
        }

        makeFolders(entry.path);
        File target(CreateFileA((std::string(Cache) + entry.path).c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL));
        if (!target.valid())
        {
            fail(entry.path.c_str());
        }

        DWORD written = (entry.method == Stored) ? copy(zip, target, entry.packedBytes) : inflate(zip, target, entry.packedBytes);
        if (written != entry.bytes)
        {
            fail(entry.path.c_str());
        }
    }

  private:
    bool readPacked(File const &zip, DWORD bytes, DWORD &read)
    {
        read = 0;
        bool const good = ReadFile(zip.get(), &mInput[0], bytes, &read, NULL) && read == bytes;
        mDone += read;
        debug_text::progress(mDevice, "Unpacking to the hard disk", static_cast<float>(mDone) / mTotal, mTextScale);
        return good;
    }

    static bool write(File const &target, void const *data, DWORD bytes)
    {
        DWORD written = 0;
        return WriteFile(target.get(), data, bytes, &written, NULL) && written == bytes;
    }

    DWORD copy(File const &zip, File const &target, DWORD bytes)
    {
        DWORD total = 0;
        while (total < bytes)
        {
            DWORD const chunk = (bytes - total < ChunkBytes) ? bytes - total : ChunkBytes;
            DWORD read = 0;
            if (!readPacked(zip, chunk, read) || !write(target, &mInput[0], read))
            {
                return 0;
            }
            total += read;
        }
        return total;
    }

    // raw deflate, as zip stores it: zlib without its header (negative window bits)
    DWORD inflate(File const &zip, File const &target, DWORD packedBytes)
    {
        z_stream stream;
        ZeroMemory(&stream, sizeof(stream));
        if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
        {
            return 0;
        }
        DWORD left = packedBytes, total = 0;
        int result = Z_OK;
        bool dummyGiven = false;
        while (result != Z_STREAM_END)
        {
            if (stream.avail_in == 0)
            {
                if (left > 0)
                {
                    DWORD const chunk = (left < ChunkBytes) ? left : ChunkBytes;
                    DWORD read = 0;
                    if (!readPacked(zip, chunk, read))
                    {
                        break;
                    }
                    left -= read;
                    stream.next_in = &mInput[0];
                    stream.avail_in = read;
                }
                else if (!dummyGiven)
                {
            // zlib 1.1 wants one byte past the end of a raw stream
                    mInput[0] = 0;
                    stream.next_in = &mInput[0];
                    stream.avail_in = 1;
                    dummyGiven = true;
                }
                else
                {
                    break;
                }
            }
            stream.next_out = &mOutput[0];
            stream.avail_out = ChunkBytes;
            result = ::inflate(&stream, Z_NO_FLUSH);
            if (result != Z_OK && result != Z_STREAM_END)
            {
                break;
            }
            DWORD const produced = ChunkBytes - stream.avail_out;
            if (produced && !write(target, &mOutput[0], produced))
            {
                break;
            }
            total += produced;
        }
        inflateEnd(&stream);
        return (result == Z_STREAM_END) ? total : 0;
    }

    IDirect3DDevice8 &mDevice;
    float mTextScale;
    DWORD mTotal;
    DWORD mDone;
    std::vector<unsigned char> mInput;
    std::vector<unsigned char> mOutput;
};

  // which zip is on the disc
std::string zipOf(WIN32_FILE_ATTRIBUTE_DATA const &data)
{
    char text[64];
    _snprintf(text, sizeof(text), "%lu %lu %lu", data.nFileSizeLow, data.ftLastWriteTime.dwHighDateTime, data.ftLastWriteTime.dwLowDateTime);
    text[sizeof(text) - 1] = 0;
    return text;
}

std::string readMarker()
{
    FILE *file = fopen(Marker, "rb");
    if (!file)
    {
        return std::string();
    }
    char text[64] = {0};
    size_t const read = fread(text, 1, sizeof(text) - 1, file);
    fclose(file);
    return std::string(text, read);
}
} // namespace

std::string cacheDisc(IDirect3DDevice8 &device, float textScale)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExA(Archive, GetFileExInfoStandard, &data))
    {
        fail("assets.zip is not on the disc");
    }
    std::string const build = zipOf(data);

  // mounted at start unless the image says otherwise; mounting again keeps what it holds
    if (GetFileAttributesA(Cache) == static_cast<DWORD>(-1) && !XMountUtilityDrive(FALSE))
    {
        fail("no utility partition");
    }
    if (readMarker() == build)
    {
        return Cache;
    }

    debug_text::progress(device, "Unpacking to the hard disk", 0.0f, textScale);
    if (!XFormatUtilityDrive())
    {
        fail("cannot format the utility partition");
    }

    File zip(CreateFileA(Archive, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL));
    if (!zip.valid())
    {
        fail("cannot open assets.zip");
    }
    std::vector<Entry> const entries = readDirectory(zip, data.nFileSizeLow);
    DWORD packed = 0, unpacked = 0;
    for (size_t q = 0; q < entries.size(); ++q)
    {
        packed += entries[q].packedBytes;
        unpacked += entries[q].bytes;
    }
    ULARGE_INTEGER available, size, free;
    if (!GetDiskFreeSpaceExA(Cache, &available, &size, &free) || available.QuadPart < unpacked + ChunkBytes)
    {
        fail("not enough room on the utility partition");
    }

  // in the order they are in the zip, so that the disc reads forward
    Unpacker unpacker(device, textScale, packed ? packed : 1);
    for (size_t q = 0; q < entries.size(); ++q)
    {
        unpacker.unpack(zip, entries[q]);
    }

  // last, so that an interrupted unpacking is done again
    FILE *file = fopen(Marker, "wb");
    if (!file)
    {
        fail("cannot write its marker");
    }
    bool const written = fwrite(build.c_str(), 1, build.size(), file) == build.size();
    if (fclose(file) != 0 || !written)
    {
        fail("cannot write its marker");
    }
    return Cache;
}
