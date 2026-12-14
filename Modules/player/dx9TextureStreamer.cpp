#include "dx9TextureStreamer.h"
#include "dx9ScenePlayer.h"

#include <d3dx9.h>
#include <stdio.h>
#include <string.h>

// the one place the stb_image implementation is compiled
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_TGA
#define STBI_ONLY_BMP
#define STBI_ONLY_JPEG
#include <ThirdParty/stb/stb_image.h>

namespace mutalisk
{

namespace
{
DecodedImage readImage(std::string const &path)
{
    DecodedImage image;
    int width = 0, height = 0, channels = 0;
    stbi_uc *const pixels = stbi_load(path.c_str(), &width, &height, &channels, 4);
    if (!pixels)
    {
        fprintf(stderr, "cannot read the image %s\n", path.c_str());   // drawn untextured
        image.width = image.height = 0;
        return image;
    }
    image.width = static_cast<unsigned>(width);
    image.height = static_cast<unsigned>(height);
    image.pixels.assign(pixels, pixels + size_t(width) * height * 4);
    stbi_image_free(pixels);
    return image;
}

  // as D3DXCreateTextureFromFile makes it: A8R8G8B8 with a full mip chain, box filtered, in the managed pool
com_ptr<IDirect3DTexture9> createTexture(IDirect3DDevice9 &device, DecodedImage const &image)
{
    com_ptr<IDirect3DTexture9> texture;
    if (FAILED(device.CreateTexture(image.width, image.height, 0, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, NULL)))
    {
        return com_ptr<IDirect3DTexture9>();
    }
    D3DLOCKED_RECT locked;
    if (FAILED(texture->LockRect(0, &locked, NULL, 0)))
    {
        return com_ptr<IDirect3DTexture9>();
    }
    for (unsigned y = 0; y < image.height; ++y)
    {
        unsigned char const *source = &image.pixels[size_t(y) * image.width * 4];
        unsigned char *target = static_cast<unsigned char *>(locked.pBits) + size_t(y) * locked.Pitch;
        for (unsigned x = 0; x < image.width; ++x, source += 4, target += 4)
        {
            target[0] = source[2];
            target[1] = source[1];
            target[2] = source[0];
            target[3] = source[3];
        }
    }
    texture->UnlockRect(0);
    D3DXFilterTexture(texture, NULL, 0, D3DX_DEFAULT);
    return texture;
}
} // namespace

TextureStreamer::TextureStreamer() : mQuit(false)
{
    mThread = std::thread(&TextureStreamer::readFiles, this);
}

TextureStreamer::~TextureStreamer()
{
    {
        std::lock_guard<std::mutex> lock(mLock);
        mQuit = true;
    }
    mWake.notify_all();
    mThread.join();
}

void TextureStreamer::request(Dx9RenderableScene &scene)
{
    if (scene.mTexturesLoaded || scene.mTextureJob)
    {
        return;
    }
    scene.mTextureJob = std::make_shared<TextureJob>(scene.mTexturePaths);
    mPending.push_back(scene.mTextureJob);
    {
        std::lock_guard<std::mutex> lock(mLock);
        mQueue.push_back(scene.mTextureJob);
    }
    mWake.notify_one();
}

void TextureStreamer::release(Dx9RenderableScene &scene)
{
    scene.mTextureJob.reset();
    if (scene.mTexturePaths.empty())
    {
        return;
    }
    scene.mTexturesLoaded = false;
    for (size_t q = 0; q < scene.mNativeResources.textures.size(); ++q)
    {
        scene.mNativeResources.textures[q].release();
    }
}

void TextureStreamer::makeReady(IDirect3DDevice9 &device, Dx9RenderableScene &scene)
{
    if (scene.mTexturesLoaded)
    {
        return;
    }
    request(scene);
    TextureJob &job = *scene.mTextureJob;
    {
        std::unique_lock<std::mutex> lock(mLock);
        while (!job.read)
        {
            mRead.wait(lock);
        }
    }
    if (!job.uploaded)
    {
        upload(device, job);
    }
    for (size_t q = 0; q < job.textures.size() && q < scene.mNativeResources.textures.size(); ++q)
    {
        scene.mNativeResources.textures[q] = job.textures[q];
    }
    scene.mTextureJob.reset();
    scene.mTexturesLoaded = true;
}

// one scene a frame; the jobs no scene waits for any more are dropped once read
void TextureStreamer::update(IDirect3DDevice9 &device)
{
    for (size_t q = 0; q < mPending.size(); ++q)
    {
        std::shared_ptr<TextureJob> const job = mPending[q];
        if (!job->read)
        {
            continue;
        }
        mPending.erase(mPending.begin() + q);
    // held here and by the scene that still wants it
        if (job.use_count() > 1)
        {
            upload(device, *job);
            return;
        }
        --q;
    }
}

void TextureStreamer::upload(IDirect3DDevice9 &device, TextureJob &job)
{
    job.uploaded = true;
    job.textures.resize(job.images.size());
    for (size_t q = 0; q < job.images.size(); ++q)
    {
        if (!job.images[q].pixels.empty())
        {
            job.textures[q] = createTexture(device, job.images[q]);
        }
    }
    job.images.clear();
}

std::shared_ptr<TextureJob> TextureStreamer::nextJob()
{
    std::unique_lock<std::mutex> lock(mLock);
    while (mQueue.empty() && !mQuit)
    {
        mWake.wait(lock);
    }
    if (mQuit)
    {
        return std::shared_ptr<TextureJob>();
    }
    std::shared_ptr<TextureJob> const job = mQueue.front();
    mQueue.pop_front();
    return job;
}

// on the streamer's thread; a job is let go before waiting for the next, so that a job no scene wants is dropped
void TextureStreamer::readFiles()
{
    for (;;)
    {
        std::shared_ptr<TextureJob> const job = nextJob();
        if (!job)
        {
            return;
        }
        job->images.resize(job->paths.size());
        for (size_t q = 0; q < job->paths.size(); ++q)
        {
            job->images[q] = readImage(job->paths[q]);
        }
        {
            std::lock_guard<std::mutex> lock(mLock);
            job->read = true;
        }
        mRead.notify_all();
    }
}

} // namespace mutalisk
