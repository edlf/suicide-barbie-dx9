#ifndef MUTALISK_PLAYER__DX9_TEXTURE_STREAMER_H_
#define MUTALISK_PLAYER__DX9_TEXTURE_STREAMER_H_

#include <d3d9.h>

#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <Modules/mutalisk/com_ptr.h>

namespace mutalisk
{
  struct Dx9RenderableScene;

  // RGBA8 pixels read from an image file, row by row from the top; empty when the file could not be read
  struct DecodedImage
  {
    unsigned width;
    unsigned height;
    std::vector<unsigned char> pixels;
  };

  // The texture files of a scene: read into pixels on the streamer's thread, then made into textures on the main thread.
  struct TextureJob
  {
    explicit TextureJob(std::vector<std::string> const& paths_) : paths(paths_), read(false), uploaded(false) {}

    std::vector<std::string> const paths;
    // written by the streamer's thread until read is set
    std::vector<DecodedImage> images;
    std::atomic<bool> read;
    // the main thread's own
    bool uploaded;
    std::vector<com_ptr<IDirect3DTexture9> > textures;
  };

  // Loads and frees the textures of the scenes while the demo plays, as the PSP release did at its load points:
  // the files are read on a thread of their own, the textures are made from them at the start of a frame, and a
  // scene drawn before its textures are made waits for them. Direct3D 9 keeps a released texture until the frames
  // that draw it are done.
  class TextureStreamer
  {
  public:
    TextureStreamer();
    ~TextureStreamer();

    // starts reading the scene's textures, unless it has them or they are being read
    void request(Dx9RenderableScene& scene);
    void release(Dx9RenderableScene& scene);
    // before the scene is drawn: its textures, read now if they were not asked for
    void makeReady(IDirect3DDevice9& device, Dx9RenderableScene& scene);
    // once a frame: makes the textures of one scene read meanwhile
    void update(IDirect3DDevice9& device);

  private:
    TextureStreamer(TextureStreamer const&);
    TextureStreamer& operator=(TextureStreamer const&);

    void readFiles();
    std::shared_ptr<TextureJob> nextJob();
    void upload(IDirect3DDevice9& device, TextureJob& job);

    std::vector<std::shared_ptr<TextureJob> > mPending;

    std::mutex mLock;
    std::condition_variable mWake;
    std::condition_variable mRead;
    std::deque<std::shared_ptr<TextureJob> > mQueue;
    bool mQuit;
    std::thread mThread;
  };

} // namespace mutalisk

#endif // MUTALISK_PLAYER__DX9_TEXTURE_STREAMER_H_
