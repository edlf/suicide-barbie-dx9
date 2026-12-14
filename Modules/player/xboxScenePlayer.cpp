#include "xboxScenePlayer.h"
#include "xboxScreenArea.h"
#include "Particles.h"

#include <algorithm>
#include <ctype.h>
#include <map>
#include <memory>
#include <stdio.h>
#include <xgraphics.h>
#include <string.h>
#include <Modules/effects/all.h>
#include <Modules/effects/Library.h>
#include <Modules/effects/BaseEffect.h>

namespace mutalisk
{
using namespace effects;

////////////////////////////////////////////////

struct Settings
{
    int overrideCameraMethod;
    bool forceIdentityActorsMatrix;
    bool forceAnimatedActors;
    bool forceAnimatedCamera;

    Settings() : overrideCameraMethod(1), forceIdentityActorsMatrix(false), forceAnimatedActors(true), forceAnimatedCamera(true)
    {
    }
};
static Settings gSettings;

RenderableScene::SharedResources::Mesh::Mesh()
{
}
RenderableScene::SharedResources::Mesh::~Mesh()
{
}
RenderableScene::SharedResources::Texture::Texture()
{
}
RenderableScene::SharedResources::Texture::~Texture()
{
}

namespace
{
  // The exported vertex formats are Direct3D 9 FVF codes; these bits mean the same on the Xbox,
  // apart from the blend weight formats, which the Xbox lacks past four weights.
namespace pc
{
DWORD const PositionMask = 0x00e;
DWORD const Xyz = 0x002;
DWORD const XyzRhw = 0x004;
DWORD const Normal = 0x010;
DWORD const PointSize = 0x020;
DWORD const Diffuse = 0x040;
DWORD const Specular = 0x080;
DWORD const TexCountMask = 0xf00;
DWORD const TexCountShift = 8;
DWORD const LastBetaUByte4 = 0x1000;
} // namespace pc

  // where the elements of an exported vertex are
struct VertexLayout
{
    unsigned position;
    unsigned weights;
    unsigned weightCount;
    unsigned boneIndices;
    unsigned normal;
    unsigned diffuse;
    unsigned texCoord0;
    bool skinned;

    explicit VertexLayout(DWORD fvf) : position(0), weights(~0U), weightCount(0), boneIndices(~0U), normal(~0U), diffuse(~0U), texCoord0(~0U), skinned(false)
    {
        unsigned offset = 0;
        DWORD const positionType = fvf & pc::PositionMask;
        if (positionType == pc::XyzRhw)
        {
            offset = 16;
        }
        else
        {
            offset = 12;
            if (positionType != pc::Xyz)
            {
          // XYZB1 (6) to XYZB5 (14): one to five betas after the position
                unsigned const betas = (positionType - 4) / 2;
                skinned = true;
                weights = offset;
                weightCount = (fvf & pc::LastBetaUByte4) ? betas - 1 : betas;
                if (fvf & pc::LastBetaUByte4)
                {
                    boneIndices = offset + 4 * (betas - 1);
                }
                offset += 4 * betas;
            }
        }
        if (fvf & pc::Normal)
        {
            normal = offset;
            offset += 12;
        }
        if (fvf & pc::PointSize)
        {
            offset += 4;
        }
        if (fvf & pc::Diffuse)
        {
            diffuse = offset;
            offset += 4;
        }
        if (fvf & pc::Specular)
        {
            offset += 4;
        }
        if ((fvf & pc::TexCountMask) >> pc::TexCountShift)
        {
            texCoord0 = offset;
        }
    }
};

  // what skinned meshes are drawn with
struct SkinnedVertex
{
    D3DXVECTOR3 position;
    D3DXVECTOR3 normal;
    float u, v;
};
DWORD const SkinnedVertexFormat = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1;

  // Direct3D 9 numbers the primitive types from point list 1 to triangle fan 6, the Xbox has line loops at 3
D3DPRIMITIVETYPE toXboxPrimitiveType(unsigned dx9Type)
{
    switch (dx9Type)
    {
    case 1:
        return D3DPT_POINTLIST;
    case 2:
        return D3DPT_LINELIST;
    case 3:
        return D3DPT_LINESTRIP;
    case 4:
        return D3DPT_TRIANGLELIST;
    case 5:
        return D3DPT_TRIANGLESTRIP;
    case 6:
        return D3DPT_TRIANGLEFAN;
    }
    ASSERT(!"Unknown primitive type");
    return D3DPT_TRIANGLELIST;
}

unsigned int indices2Faces(unsigned int indexCount, D3DPRIMITIVETYPE primitiveType)
{
    switch (primitiveType)
    {
    case D3DPT_POINTLIST:
        return indexCount;
    case D3DPT_LINELIST:
        return indexCount / 2;
    case D3DPT_LINESTRIP:
        return indexCount - 1;
    case D3DPT_TRIANGLELIST:
        return indexCount / 3;
    case D3DPT_TRIANGLESTRIP:
    case D3DPT_TRIANGLEFAN:
        return indexCount - 2;
    default:
        ASSERT(!"Unknown primitive type");
        return 0;
    }
}

  //----------------------------------------------------------------------------------
  // A texture bundle: the Bundler's resource file (XPR), its texture headers in system memory and their
  // pixels in contiguous memory for the GPU, which the headers point at once registered.
struct XprHeader
{
    DWORD magic;    // XPR0
    DWORD totalSize;
    DWORD headerSize;  // this header, the resource headers and their padding
};
DWORD const XprMagic = 'X' | ('P' << 8) | ('R' << 16) | ('0' << 24);
DWORD const XprEnd = 0xffffffff;

  // Read by the loader thread, so that the disc is not read during a frame: a scene waits for its bundle
  // only when it is drawn before the bundle arrived. Freed once the GPU passed the frames that used it.
struct Bundle
{
    enum State
    {
        Loading,
        Ready,
        Failed
    };

    std::string folder;
    unsigned users;
    volatile LONG state;
    bool registered;
    // set when it is no longer used: freed once the GPU passed this fence
    DWORD fence;
    std::vector<unsigned char> headers;
    void *pixels;
    std::vector<IDirect3DTexture8 *> textures;
    std::vector<std::string> names;

    explicit Bundle(std::string const &folder_) : folder(folder_), users(0), state(Loading), registered(false), fence(0), pixels(0)
    {
    }
    ~Bundle()
    {
        if (pixels)
        {
            D3D_FreeContiguousMemory(pixels);
        }
    }
};
typedef std::map<std::string, Bundle *> BundlesT;
BundlesT gBundles;
  // no longer used, waiting for their fence or for the loader to finish with them
std::vector<Bundle *> gRetired;

std::vector<XboxRenderableScene *> gScenes;

std::string lowerCase(std::string text)
{
    for (size_t q = 0; q < text.size(); ++q)
    {
        text[q] = static_cast<char>(tolower(static_cast<unsigned char>(text[q])));
    }
    return text;
}

void say(char const *format, std::string const &what)
{
    char message[512];
    _snprintf(message, sizeof(message), format, what.c_str());
    OutputDebugStringA(message);
}

  // on the loader thread: folder\textures.xpr and the names in folder\textures.txt
bool readBundle(Bundle &bundle)
{
    std::string const &folder = bundle.folder;
    FILE *list = fopen((folder + "textures.txt").c_str(), "rb");
    if (!list)
    {
        say("no texture list in %s\n", folder);
        return false;
    }
    char line[MAX_PATH];
    while (fgets(line, sizeof(line), list))
    {
        std::string name(line);
        while (!name.empty() && (name[name.size() - 1] == '\n' || name[name.size() - 1] == '\r'))
        {
            name.resize(name.size() - 1);
        }
        if (!name.empty())
        {
            bundle.names.push_back(lowerCase(name));
        }
    }
    fclose(list);

    FILE *file = fopen((folder + "textures.xpr").c_str(), "rb");
    if (!file)
    {
        say("no texture bundle in %s\n", folder);
        return false;
    }
    XprHeader header;
    bool good =
        fread(&header, sizeof(header), 1, file) == 1 && header.magic == XprMagic && header.headerSize > sizeof(header) && header.totalSize >= header.headerSize;
    if (good)
    {
        bundle.headers.resize(header.headerSize - sizeof(header));
        DWORD const pixelSize = header.totalSize - header.headerSize;
      // the bundles let go at the same load point are freed a few frames later: wait for their memory
        for (int attempt = 0; attempt < 300 && !bundle.pixels; ++attempt)
        {
            bundle.pixels = D3D_AllocContiguousMemory(pixelSize, D3DTEXTURE_ALIGNMENT);
            if (!bundle.pixels)
            {
                Sleep(10);
            }
        }
        good = bundle.pixels && fread(&bundle.headers[0], bundle.headers.size(), 1, file) == 1 && fread(bundle.pixels, pixelSize, 1, file) == 1;
    }
    fclose(file);
    if (!good)
    {
        say("cannot read the texture bundle in %s\n", folder);
    }
    return good;
}

  // on the main thread: points the texture headers at the pixels
void registerBundle(Bundle &bundle)
{
    if (bundle.registered || bundle.state != Bundle::Ready)
    {
        return;
    }
    bundle.registered = true;
    // the texture headers follow each other up to the end marker
    unsigned char *resource = &bundle.headers[0];
    unsigned char *const end = resource + bundle.headers.size();
    while (resource + sizeof(DWORD) <= end && *reinterpret_cast<DWORD *>(resource) != XprEnd)
    {
        D3DResource *const header = reinterpret_cast<D3DResource *>(resource);
        if ((header->Common & D3DCOMMON_TYPE_MASK) != D3DCOMMON_TYPE_TEXTURE)
        {
            say("unexpected resource in the texture bundle in %s\n", bundle.folder);
            break;
        }
        IDirect3DTexture8 *const texture = reinterpret_cast<IDirect3DTexture8 *>(resource);
        texture->Register(bundle.pixels);
        bundle.textures.push_back(texture);
        resource += sizeof(D3DTexture);
    }
    if (bundle.textures.size() != bundle.names.size())
    {
        say("the texture list does not match the bundle in %s\n", bundle.folder);
    }
}

  // reads the bundles asked for, one after the other
class Loader
{
  public:
    Loader() : mThread(0), mWake(0)
    {
    }

    void request(Bundle *bundle)
    {
        if (!mThread)
        {
            InitializeCriticalSection(&mLock);
            mWake = CreateEvent(NULL, FALSE, FALSE, NULL);
            mThread = CreateThread(NULL, 0, &Loader::entry, this, 0, NULL);
        }
        EnterCriticalSection(&mLock);
        mQueue.push_back(bundle);
        LeaveCriticalSection(&mLock);
        SetEvent(mWake);
    }

  private:
    static DWORD WINAPI entry(LPVOID context)
    {
        static_cast<Loader *>(context)->work();
        return 0;
    }

    void work()
    {
        for (;;)
        {
            WaitForSingleObject(mWake, INFINITE);
            for (;;)
            {
                EnterCriticalSection(&mLock);
                Bundle *const bundle = mQueue.empty() ? 0 : mQueue.front();
                if (bundle)
                {
                    mQueue.erase(mQueue.begin());
                }
                LeaveCriticalSection(&mLock);
                if (!bundle)
                {
                    break;
                }
                InterlockedExchange(const_cast<LONG *>(&bundle->state), readBundle(*bundle) ? Bundle::Ready : Bundle::Failed);
            }
        }
    }

    HANDLE mThread;
    HANDLE mWake;
    CRITICAL_SECTION mLock;
    std::vector<Bundle *> mQueue;
};
Loader gLoader;

  // frees the retired bundles the GPU and the loader are done with; with wait, also the ones the GPU
  // still reads, after it finished with them
void collectRetired(bool wait)
{
    for (size_t q = 0; q < gRetired.size();)
    {
        Bundle *const bundle = gRetired[q];
        bool const loaded = bundle->state != Bundle::Loading;
        if (loaded && wait)
        {
            D3DDevice_BlockOnFence(bundle->fence);
        }
        if (loaded && !D3DDevice_IsFencePending(bundle->fence))
        {
            delete bundle;
            gRetired.erase(gRetired.begin() + q);
        }
        else
        {
            ++q;
        }
    }
}

Bundle *acquireBundle(std::string const &folder)
{
    BundlesT::iterator const found = gBundles.find(folder);
    Bundle *bundle = (found != gBundles.end()) ? found->second : 0;
    if (!bundle)
    {
      // let go of a moment ago, as when going back and forth: taken back as it is
        for (size_t q = 0; q < gRetired.size() && !bundle; ++q)
        {
            if (gRetired[q]->folder == folder)
            {
                bundle = gRetired[q];
                gRetired.erase(gRetired.begin() + q);
            }
        }
        if (!bundle)
        {
            bundle = new Bundle(folder);
            gLoader.request(bundle);
        }
        gBundles[folder] = bundle;
    }
    ++bundle->users;
    return bundle;
}

  // waits for the loader to read it, freeing what it can meanwhile, as the loader may wait for that memory
void waitFor(Bundle &bundle)
{
    while (bundle.state == Bundle::Loading)
    {
        collectRetired(true);
        Sleep(1);
    }
    registerBundle(bundle);
}

void releaseBundle(std::string const &folder)
{
    BundlesT::iterator const found = gBundles.find(folder);
    if (found == gBundles.end() || --found->second->users > 0)
    {
        return;
    }
    // the texture stages may still name its textures
    for (DWORD stage = 0; stage < 4; ++stage)
    {
        D3DDevice_SetTexture(stage, NULL);
    }
    found->second->fence = D3DDevice_InsertFence();
    gRetired.push_back(found->second);
    gBundles.erase(found);
}

DWORD const StaleMilliseconds = 2000;
} // namespace

RenderableMesh::RenderableMesh(mutalisk::data::mesh const &blueprint)
    : mBlueprint(blueprint), mVertexFormat(0), mVertexStride(0), mVertexMemory(0), mIndexMemory(0)
{
    memset(&mVertices, 0, sizeof(mVertices));
    memset(&mIndices, 0, sizeof(mIndices));
}

RenderableMesh::~RenderableMesh()
{
  // the device frees only the buffers it created itself
    if (mVertexMemory)
    {
        D3D_FreeContiguousMemory(mVertexMemory);
    }
    delete[] static_cast<BYTE *>(mIndexMemory);
}

XboxRenderableScene::XboxRenderableScene(mutalisk::data::scene const &blueprint)
    : RenderableScene(blueprint), mTexturesLoaded(false), mTexturesBound(false), mLastDrawn(0)
{
    gScenes.push_back(this);
}

XboxRenderableScene::~XboxRenderableScene()
{
    unloadTextures(*this);
    gScenes.erase(std::remove(gScenes.begin(), gScenes.end(), this), gScenes.end());
}

void loadTextures(XboxRenderableScene &scene)
{
    if (scene.mTexturesLoaded)
    {
        return;
    }
    scene.mTexturesLoaded = true;
    scene.mTexturesBound = false;
  // only asked for here: the loader reads it, and the scene takes its textures when it is drawn
    if (!scene.mBlueprint.textureIds.empty())
    {
        acquireBundle(scene.mTextureFolder);
    }
}

void updateTextureLoading()
{
    collectRetired(false);
}

// the scene's textures from its bundle, waiting for it if the loader has not read it yet
void bindTextures(XboxRenderableScene &scene)
{
    if (!scene.mTexturesLoaded || scene.mTexturesBound)
    {
        return;
    }
    scene.mTexturesBound = true;
    if (scene.mBlueprint.textureIds.empty())
    {
        return;
    }
    BundlesT::iterator const it = gBundles.find(scene.mTextureFolder);
    if (it == gBundles.end())
    {
        return;
    }
    Bundle *const bundle = it->second;
    waitFor(*bundle);
    if (bundle->state != Bundle::Ready)
    {
        return;
    }

    for (size_t q = 0; q < scene.mBlueprint.textureIds.size(); ++q)
    {
        std::string const name = lowerCase(scene.mBlueprint.textureIds[q]);
        std::vector<std::string>::const_iterator const found = std::find(bundle->names.begin(), bundle->names.end(), name);
        size_t const index = found - bundle->names.begin();
        if (found == bundle->names.end() || index >= bundle->textures.size())
        {
            say("texture %s is not in its folder's bundle\n", name);
            continue;
        }
        scene.mNativeResources.textures[q] = bundle->textures[index];
    }
}

void unloadTextures(XboxRenderableScene &scene)
{
    if (!scene.mTexturesLoaded)
    {
        return;
    }
    scene.mTexturesLoaded = false;
    scene.mTexturesBound = false;
    for (size_t q = 0; q < scene.mNativeResources.textures.size(); ++q)
    {
        scene.mNativeResources.textures[q] = 0;
    }
    if (!scene.mBlueprint.textureIds.empty())
    {
        releaseBundle(scene.mTextureFolder);
    }
}

////////////////////////////////////////////////
// the textures are loaded later, at the load points (loadTextures)
std::auto_ptr<XboxRenderableScene> prepare(RenderContext &rc, mutalisk::data::scene const &data)
{
    std::auto_ptr<XboxRenderableScene> scene(new XboxRenderableScene(data));
    scene->mTextureFolder = getResourcePath();

  // load shared resources
    scene->mResources.meshes.resize(data.meshIds.size());
    for (size_t q = 0; q < data.meshIds.size(); ++q)
    {
        scene->mResources.meshes[q].blueprint = loadResource<mutalisk::data::mesh>(data.meshIds[q]);
        scene->mResources.meshes[q].renderable = prepare(rc, *scene->mResources.meshes[q].blueprint);
    }
    scene->mNativeResources.textures.resize(data.textureIds.size());

    scene->mResources.animCharSet = loadResource<mutant::anim_character_set>(data.animCharId);

  // setup scene
    scene->setClip(data.defaultClipIndex);

    return scene;
}

std::auto_ptr<RenderableMesh> prepare(RenderContext &rc, mutalisk::data::mesh const &data)
{
    std::auto_ptr<RenderableMesh> mesh(new RenderableMesh(data));
    VertexLayout const layout(data.fvfVertexDecl);

    if (layout.skinned)
    {
    // the bind pose until the first skinning, with the texture coordinates which never change
        mesh->mVertexFormat = SkinnedVertexFormat;
        mesh->mVertexStride = sizeof(SkinnedVertex);
        mesh->mSkinnedVertices.resize(data.vertexCount * sizeof(SkinnedVertex));
        SkinnedVertex *vertex = reinterpret_cast<SkinnedVertex *>(&mesh->mSkinnedVertices[0]);
        for (unsigned q = 0; q < data.vertexCount; ++q, ++vertex)
        {
            unsigned char const *source = data.vertexData + q * data.vertexStride;
            vertex->position = *reinterpret_cast<D3DXVECTOR3 const *>(source + layout.position);
            vertex->normal = (layout.normal != ~0U) ? *reinterpret_cast<D3DXVECTOR3 const *>(source + layout.normal) : D3DXVECTOR3(0, 1, 0);
            vertex->u = (layout.texCoord0 != ~0U) ? reinterpret_cast<float const *>(source + layout.texCoord0)[0] : 0.0f;
            vertex->v = (layout.texCoord0 != ~0U) ? reinterpret_cast<float const *>(source + layout.texCoord0)[1] : 0.0f;
        }
        return mesh;
    }

    mesh->mVertexFormat = data.fvfVertexDecl;
    mesh->mVertexStride = data.vertexStride;
    ASSERT(data.indexSize == 2);

  // as CreateVertexBuffer and CreateIndexBuffer do, but without the device (see RenderableMesh): the GPU reads
  // the vertices from contiguous memory, the CPU the indices
    mesh->mVertexMemory = D3D_AllocContiguousMemory(data.vertexDataSize, D3DVERTEXBUFFER_ALIGNMENT);
    if (!mesh->mVertexMemory)
    {
        throw std::runtime_error("out of memory for vertices");
    }
    memcpy(mesh->mVertexMemory, data.vertexData, data.vertexDataSize);
    XGSetVertexBufferHeader(data.vertexDataSize, 0, mesh->mVertexFormat, D3DPOOL_DEFAULT, &mesh->mVertices, 0);
    mesh->mVertices.Register(mesh->mVertexMemory);

    unsigned const indexSize = data.indexCount * data.indexSize;
    mesh->mIndexMemory = new BYTE[indexSize];
    memcpy(mesh->mIndexMemory, data.indexData, indexSize);
    XGSetIndexBufferHeader(indexSize, 0, D3DFMT_INDEX16, D3DPOOL_DEFAULT, &mesh->mIndices, 0);
    mesh->mIndices.Data = reinterpret_cast<DWORD>(mesh->mIndexMemory);
    return mesh;
}

void setBillboards(RenderableMesh &mesh, std::vector<Billboard> const &billboards)
{
    if (!billboards.empty())
    {
        mesh.mBillboards.reset(new BillboardCloud(billboards));
    }
}

void skinnedPositions(RenderableMesh const &mesh, size_t step, std::vector<D3DXVECTOR3> &positions)
{
    bool const skinned = !mesh.mSkinnedVertices.empty();
    unsigned char const *vertices = skinned ? &mesh.mSkinnedVertices[0] : mesh.mBlueprint.vertexData;
    size_t const stride = skinned ? mesh.mVertexStride : mesh.mBlueprint.vertexStride;
    for (size_t q = 0; q < positions.size(); ++q)
    {
        positions[q] = *reinterpret_cast<D3DXVECTOR3 const *>(vertices + step * q * stride);
    }
}

namespace
{
void toNative(D3DXMATRIX &worldMatrix, CTransform::t_matrix const &src, bool swap = true)
{
    worldMatrix = D3DXMATRIX(src.Rot.Row[0].x,
                             src.Rot.Row[1].x,
                             src.Rot.Row[2].x,
                             0.0f,
                             src.Rot.Row[0].y,
                             src.Rot.Row[1].y,
                             src.Rot.Row[2].y,
                             0.0f,
                             src.Rot.Row[0].z,
                             src.Rot.Row[1].z,
                             src.Rot.Row[2].z,
                             0.0f,
                             src.Move.x,
                             src.Move.y,
                             src.Move.z,
                             1.0f);

    if (swap)
    {
        std::swap(worldMatrix._41, worldMatrix._43);
        std::swap(worldMatrix._11, worldMatrix._13);
        std::swap(worldMatrix._21, worldMatrix._23);
        std::swap(worldMatrix._31, worldMatrix._33);
    }
}
void toNative(CTransform::t_matrix &worldMatrix, float const *worldMatrixData)
{
    worldMatrix = CTransform::t_matrix(worldMatrixData[8],
                                       worldMatrixData[4],
                                       worldMatrixData[0],
                                       worldMatrixData[9],
                                       worldMatrixData[5],
                                       worldMatrixData[1],
                                       worldMatrixData[10],
                                       worldMatrixData[6],
                                       worldMatrixData[2],
                                       worldMatrixData[14],
                                       worldMatrixData[13],
                                       worldMatrixData[12]);
}
void toNative(D3DXMATRIX &worldMatrix, float const *worldMatrixData)
{
    worldMatrix = D3DXMATRIX(worldMatrixData[8],
                             worldMatrixData[4],
                             worldMatrixData[0],
                             0,
                             worldMatrixData[9],
                             worldMatrixData[5],
                             worldMatrixData[1],
                             0,
                             worldMatrixData[10],
                             worldMatrixData[6],
                             worldMatrixData[2],
                             0,
                             worldMatrixData[14],
                             worldMatrixData[13],
                             worldMatrixData[12],
                             1);
}
Vec3 const &getTranslation(Vec3 &translation, D3DXMATRIX const &nativeMatrix)
{
    translation.x = nativeMatrix._41;
    translation.y = nativeMatrix._42;
    translation.z = nativeMatrix._43;
    return translation;
}

void toNative(D3DXVECTOR4 &dst, mutalisk::data::Vec4 const &src)
{
    dst.x = src[0];
    dst.y = src[1];
    dst.z = src[2];
    dst.w = src[3];
}
void toNative(D3DXCOLOR &c, mutalisk::data::Color const &color)
{
    c.r = color.r;
    c.g = color.g;
    c.b = color.b;
    c.a = color.a;
}

void toNative(BaseEffect::Input::Surface &dst, XboxRenderableScene const &scene, mutalisk::data::shader_fixed const &src)
{
    toNative(dst.ambient, src.ambient);
    toNative(dst.diffuse, src.diffuse);
    toNative(dst.specular, src.specular);
    toNative(dst.emissive, src.emissive);

    dst.diffuseTexture = (src.diffuseTexture != ~0U) ? scene.mNativeResources.textures[src.diffuseTexture].get() : 0;
    dst.envmapTexture = (src.envmapTexture != ~0U) ? scene.mNativeResources.textures[src.envmapTexture].get() : 0;

    dst.uOffset = src.uOffset;
    dst.vOffset = src.vOffset;
    dst.uScale = src.uScale;
    dst.vScale = src.vScale;
    dst.transparency = src.transparency;
    dst.dummy = 0;
    dst.xTexWrap = (src.xTexWrapOp == mutalisk::data::shader_fixed::twoRepeat) ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP;
    dst.yTexWrap = (src.yTexWrapOp == mutalisk::data::shader_fixed::twoRepeat) ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP;

    typedef mutalisk::data::shader_fixed Op;
    switch (src.frameBufferOp)
    {
    case Op::fboReplace:
        dst.srcBlend = D3DBLEND_ONE;
        dst.dstBlend = D3DBLEND_ZERO;
        break;
    case Op::fboAdd:
        dst.srcBlend = D3DBLEND_ONE;
        dst.dstBlend = D3DBLEND_ONE;
        break;
    case Op::fboSub:
      // not supported, do closest match instead (mul)
        dst.srcBlend = D3DBLEND_DESTCOLOR;
        dst.dstBlend = D3DBLEND_ZERO;
        break;
    case Op::fboLerp:
        dst.srcBlend = D3DBLEND_SRCALPHA;
        dst.dstBlend = D3DBLEND_INVSRCALPHA;
        break;
    case Op::fboMul:
        dst.srcBlend = D3DBLEND_DESTCOLOR;
        dst.dstBlend = D3DBLEND_ZERO;
        break;
    case Op::fboMadd:
        dst.srcBlend = D3DBLEND_SRCALPHA;
        dst.dstBlend = D3DBLEND_ONE;
        break;
    case Op::fboReject:
        dst.srcBlend = D3DBLEND_ZERO;
        dst.dstBlend = D3DBLEND_ONE;
        break;
    }

    toNative(dst.aux0, src.aux0);
}

  // The PSP never clips what is nearer than its near plane; the fixed function pipeline here always does, and has no
  // vertex shader to clamp the depth in as on DX9. So the near plane stays at 0.5, which shows everything the scenes
  // need, unless a scene sets a nearer one: close-ups like the reload scene, at 0.1, show what is right in front of
  // the camera. The far plane stays far away: the PSP shows the backgrounds beyond the scenes' zfar.
float const DefaultNearPlane = 0.5f;
float const FarPlane = 40000.0f;

void setProjection(RenderContext &rc, float fovy, float aspect)
{
    if (gSettings.overrideCameraMethod == 1)
    {
        float const nearPlane = (rc.znear < DefaultNearPlane) ? rc.znear : DefaultNearPlane;
        D3DXMatrixPerspectiveFovLH(&rc.projMatrix, fovy * (D3DX_PI / 180.0f), aspect, nearPlane, FarPlane);
      // enlarged in fill mode, the part outside the screen cut off
        ScreenArea const &area = screenArea();
        rc.projMatrix._11 *= area.cropX;
        rc.projMatrix._22 *= area.cropY;
    }
}

D3DXMATRIX invertAsOrthogonal(D3DXMATRIX const &matrix)
{
    D3DXMATRIX rotation = matrix;
    rotation._41 = rotation._42 = rotation._43 = 0.0f;
    D3DXMATRIX inverse;
    D3DXMatrixTranspose(&inverse, &rotation);

    D3DXVECTOR3 const position(matrix._41, matrix._42, matrix._43);
    D3DXVECTOR3 moved;
    D3DXVec3TransformNormal(&moved, &position, &inverse);
    inverse._41 = -moved.x;
    inverse._42 = -moved.y;
    inverse._43 = -moved.z;
    return inverse;
}

void setCameraMatrix(RenderContext &rc, D3DXMATRIX const &camera)
{
    D3DXMATRIX view = camera;

    D3DXMATRIX sm;
    D3DXMatrixScaling(&sm, 1.0f, 1.0f, -1.0f);
    D3DXMatrixMultiply(&view, &sm, &view);

    // Warning: the PSP mirror matrix is not a true reflection and only looks right with the
    // transposing inverse which the PSP applies to every camera.
    if (rc.cameraReflection)
    {
        view = invertAsOrthogonal(view);
    }
    else
    {
        D3DXMatrixInverse(&view, 0, &view);
    }
    if (gSettings.overrideCameraMethod == 0)
    {
        D3DXMatrixMultiply(&rc.viewMatrix, &view, &rc.viewMatrix);
    }
    else if (gSettings.overrideCameraMethod == 1)
    {
        rc.viewMatrix = view;
    }
    D3DXMatrixMultiply(&rc.viewProjMatrix, &rc.viewMatrix, &rc.projMatrix);
}

void setWorldMatrix(MatrixT *dst, RenderContext const &rc, D3DXMATRIX world)
{
    if (gSettings.forceIdentityActorsMatrix)
    {
        D3DXMatrixIdentity(&world);
    }

    D3DXMATRIX invWorld;
    D3DXMATRIX worldViewProj;

    D3DXMatrixInverse(&invWorld, 0, &world);
    D3DXMatrixMultiply(&worldViewProj, &world, &rc.viewProjMatrix);

    dst[BaseEffect::WorldMatrix] = world;
    dst[BaseEffect::ViewMatrix] = rc.viewMatrix;
    dst[BaseEffect::ProjMatrix] = rc.projMatrix;
    dst[BaseEffect::ViewProjMatrix] = rc.viewProjMatrix;
    dst[BaseEffect::WorldViewProjMatrix] = worldViewProj;
    dst[BaseEffect::InvWorldMatrix] = invWorld;
}

  // With lerp blending and no depth writes a pixel of alpha 0 changes nothing, so the alpha test can skip
  // it: that spares the GPU the transparent parts of the layers at 720p, such as the corners of the face's
  // balls and the cut-outs of the flower's layers.
bool canSkipTransparentPixels(IDirect3DDevice8 &device)
{
    DWORD blending = FALSE, depthWrites = TRUE, source = 0, destination = 0;
    device.GetRenderState(D3DRS_ALPHABLENDENABLE, &blending);
    device.GetRenderState(D3DRS_ZWRITEENABLE, &depthWrites);
    device.GetRenderState(D3DRS_SRCBLEND, &source);
    device.GetRenderState(D3DRS_DESTBLEND, &destination);
    return blending && !depthWrites && source == D3DBLEND_SRCALPHA && destination == D3DBLEND_INVSRCALPHA;
}

void drawMesh(IDirect3DDevice8 &device, RenderableMesh const &mesh, unsigned subset);

void render(RenderContext &rc, RenderableMesh const &mesh, unsigned subset = 0)
{
    IDirect3DDevice8 &device = *rc.device;
    bool const skipTransparent = canSkipTransparentPixels(device);
    if (skipTransparent)
    {
        device.SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
        device.SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
        device.SetRenderState(D3DRS_ALPHAREF, 0);
    }
    if (mesh.mBillboards.get())
    {
        effects::commitDraw(true);
        mesh.mBillboards->draw(device);
    }
    else
    {
        drawMesh(device, mesh, subset);
    }
    if (skipTransparent)
    {
        device.SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    }
}

void drawMesh(IDirect3DDevice8 &device, RenderableMesh const &mesh, unsigned subset)
{
    mutalisk::data::mesh const &data = mesh.mBlueprint;
    D3DPRIMITIVETYPE const primitiveType = toXboxPrimitiveType(data.primitiveType);

    // without subsets the whole mesh is subset 0, as in the attribute table on Windows
    unsigned firstIndex = 0;
    unsigned indexCount = data.indexCount;
    if (!data.subsets.empty())
    {
        if (subset >= data.subsets.size())
        {
            return;
        }
        firstIndex = data.subsets[subset].offset;
        indexCount = data.subsets[subset].count;
    }
    else if (subset != 0)
    {
        return;
    }
    unsigned const faceCount = indices2Faces(indexCount, primitiveType);
    if (faceCount == 0)
    {
        return;
    }

    effects::commitDraw((mesh.mVertexFormat & D3DFVF_DIFFUSE) != 0);
    device.SetVertexShader(mesh.mVertexFormat);
    if (!mesh.mSkinnedVertices.empty())
    {
        unsigned short const *indices = reinterpret_cast<unsigned short const *>(data.indexData) + firstIndex;
        device.DrawIndexedPrimitiveUP(primitiveType, 0, data.vertexCount, faceCount, indices, D3DFMT_INDEX16, &mesh.mSkinnedVertices[0], mesh.mVertexStride);
    }
    else
    {
        device.SetStreamSource(0, const_cast<IDirect3DVertexBuffer8 *>(&mesh.mVertices), mesh.mVertexStride);
        device.SetIndices(const_cast<IDirect3DIndexBuffer8 *>(&mesh.mIndices), 0);
        device.DrawIndexedPrimitive(primitiveType, 0, data.vertexCount, firstIndex, faceCount);
    }
}
} // namespace

void update(XboxRenderableScene &scene, float time)
{
    scene.update(time);
}

void process(XboxRenderableScene &scene)
{
    scene.process();
}

void screenAxes(XboxRenderableScene const &scene, size_t actor, D3DXVECTOR3 &right, D3DXVECTOR3 &up)
{
    unsigned const cameraIndex = scene.mBlueprint.defaultCameraIndex;
    D3DXMATRIX camera;
    toNative(camera, scene.mState.matrices[scene.mState.camera2XformIndex[cameraIndex]]);
    D3DXMATRIX world;
    toNative(world, scene.mState.matrices[scene.mState.actor2XformIndex[actor]]);
    D3DXMATRIX worldToObject;
    D3DXMatrixInverse(&worldToObject, 0, &world);

    D3DXVECTOR3 const cameraRight(camera._11, camera._12, camera._13);
    D3DXVECTOR3 const cameraUp(camera._21, camera._22, camera._23);
    D3DXVec3TransformNormal(&right, &cameraRight, &worldToObject);
    D3DXVec3TransformNormal(&up, &cameraUp, &worldToObject);
    D3DXVec3Normalize(&right, &right);
    D3DXVec3Normalize(&up, &up);
}

typedef XboxRenderableScene RenderableSceneT;
typedef RenderContext RenderContextT;
#include "Renderer.h"

void render(RenderContext &rc, XboxRenderableScene const &scene, int maxActors)
{
    (void)maxActors;

  // out of the load points' order, as after scrubbing: load now, and make room
    XboxRenderableScene &drawn = const_cast<XboxRenderableScene &>(scene);
    DWORD const now = GetTickCount();
    if (!drawn.mTexturesLoaded)
    {
        for (size_t q = 0; q < gScenes.size(); ++q)
        {
            if (gScenes[q] != &drawn && gScenes[q]->mTexturesLoaded && now - gScenes[q]->mLastDrawn > StaleMilliseconds)
            {
                unloadTextures(*gScenes[q]);
            }
        }
        loadTextures(drawn);
    }
    bindTextures(drawn);
    drawn.mLastDrawn = now;

    bool animatedActors = gSettings.forceAnimatedActors;
    bool animatedCamera = gSettings.forceAnimatedCamera;

    Vec3 cameraPos;
    cameraPos.x = cameraPos.y = cameraPos.z = 0.0f;

    {
        MatrixT nativeMatrix;
        if (scene.mBlueprint.defaultClipIndex == ~0U)
        {
            animatedActors = false;
            animatedCamera = false;
        }

        if (!animatedActors)
        {
            for (size_t q = 0; q < scene.mBlueprint.actors.size(); ++q)
            {
                ASSERT(q >= 0 && q < scene.mState.actor2XformIndex.size());
                toNative(const_cast<XboxRenderableScene &>(scene).mState.matrices[scene.mState.actor2XformIndex[q]],
                         scene.mBlueprint.actors[q].worldMatrix.data);
            }
        }

        if (!animatedCamera)
        {
            for (size_t q = 0; q < scene.mBlueprint.cameras.size(); ++q)
            {
                ASSERT(q >= 0 && q < scene.mState.camera2XformIndex.size());
                toNative(const_cast<XboxRenderableScene &>(scene).mState.matrices[scene.mState.camera2XformIndex[q]],
                         scene.mBlueprint.cameras[q].worldMatrix.data);
            }
        }

        if (scene.mBlueprint.defaultCameraIndex != ~0U)
        {
            unsigned int cameraIndex = scene.mBlueprint.defaultCameraIndex;
            if (animatedCamera)
            {
                ASSERT(cameraIndex >= 0 && cameraIndex < scene.mState.camera2XformIndex.size());
                CTransform::t_matrix camera = scene.mState.matrices[scene.mState.camera2XformIndex[cameraIndex]];
                if (rc.cameraReflection)
                {
                    CTransform::t_matrix unreflected = camera;
                    Mat34_mul(&camera, rc.cameraReflection, &unreflected);
                }
                toNative(nativeMatrix, camera);
            }
            else
            {
                ASSERT(cameraIndex >= 0 && cameraIndex < scene.mBlueprint.cameras.size());
                toNative(nativeMatrix, scene.mBlueprint.cameras[cameraIndex].worldMatrix.data);
            }

            setProjection(rc, scene.mBlueprint.cameras[cameraIndex].fov, scene.mBlueprint.cameras[cameraIndex].aspect);
            setCameraMatrix(rc, nativeMatrix);
            getTranslation(cameraPos, nativeMatrix);
        }

        gContext.device = rc.device;
        gContext.reflected = (rc.cameraReflection != 0);
    }

    static std::vector<InstanceInput> instanceInputs;
    static std::vector<BaseEffect::Input::Surface> surfaceInputs;
    static std::vector<RenderBlock> bgRenderBlocks, opaqueRenderBlocks, transparentRenderBlocks, fgRenderBlocks;

    instanceInputs.resize(0);
    surfaceInputs.resize(0);
    bgRenderBlocks.resize(0);
    fgRenderBlocks.resize(0);
    opaqueRenderBlocks.resize(0);
    transparentRenderBlocks.resize(0);

    static std::vector<mutalisk::data::scene::Actor const *> visibleActors;
    visibleActors.resize(0);

    RenderContext &camera = rc;
    findVisibleActors(camera, 0)(scene.mBlueprint.actors, visibleActors);
    blastInstanceInputs(scene, camera)(visibleActors, instanceInputs);
    blastSurfaceInputs(scene, 0)(visibleActors, surfaceInputs);
    blastRenderBlocks(scene, cameraPos)(visibleActors, bgRenderBlocks, opaqueRenderBlocks, transparentRenderBlocks, fgRenderBlocks);
    sortRenderBlocks()(transparentRenderBlocks);
    if (instanceInputs.empty() || surfaceInputs.empty())
    {
        ASSERT(visibleActors.empty());
    }
    else
    {
        BaseEffect::Input::BufferControl background;
        background.colorWriteEnable = true;
        background.alphaTestEnable = false;
        background.zWriteEnable = false;
        background.zReadEnable = true;
        background.zEqual = false;

        BaseEffect::Input::BufferControl opaque[2];
        opaque[0].colorWriteEnable = true;
        opaque[0].alphaTestEnable = false;
        opaque[0].zWriteEnable = true;
        opaque[0].zReadEnable = true;
        opaque[0].zEqual = false;
    // zpass
        opaque[1] = opaque[0];
        opaque[1].alphaTestEnable = true;
        opaque[1].colorWriteEnable = false;

        BaseEffect::Input::BufferControl transparent[2];
        transparent[0].colorWriteEnable = true;
        transparent[0].alphaTestEnable = false;
        transparent[0].zWriteEnable = false;
        transparent[0].zReadEnable = true;
        transparent[0].zEqual = false;
    // zpass
        transparent[1] = transparent[0];
        transparent[1].zEqual = true;

        BaseEffect::Input::BufferControl foreground;
        foreground.colorWriteEnable = true;
        foreground.alphaTestEnable = false;
        foreground.zWriteEnable = false;
        foreground.zReadEnable = false;
        foreground.zEqual = false;

        drawRenderBlocks draw(rc, scene, &instanceInputs[0], instanceInputs.size(), &surfaceInputs[0], surfaceInputs.size());

        draw(opaqueRenderBlocks, opaque[0], opaque[1]);
        draw(bgRenderBlocks, background, background);
        draw(transparentRenderBlocks, transparent[0], transparent[1]);
        draw(fgRenderBlocks, foreground, foreground);
    }
}
////////////////////////////////////////////////

void CSkinnedAlgos::processSkinMesh(RenderableMesh &mesh, BoneMapT const &boneMap, CTransform::t_matrix const *matrices)
{
    ASSERT(mesh.mBlueprint.skinInfo);
    ASSERT(!boneMap.empty());
    ASSERT(!mesh.mSkinnedVertices.empty());

    VertexLayout const layout(mesh.mBlueprint.fvfVertexDecl);
    ASSERT(layout.normal != ~0U);
    ASSERT(layout.weights != ~0U);
    ASSERT(layout.boneIndices != ~0U);

    uint8_t const *srcRaw = mesh.mBlueprint.vertexData;
    uint8_t *dstRaw = &mesh.mSkinnedVertices[0];
    size_t const stride = mesh.mBlueprint.vertexStride;

  // a mesh drawn as letters is not drawn itself: only the positions of the vertices under the letters are used
    if (mesh.mBillboards.get())
    {
        processSkinPositions(reinterpret_cast<Vec3 const *>(srcRaw + layout.position),
                             reinterpret_cast<float const *>(srcRaw + layout.weights),
                             reinterpret_cast<uint8_t const *>(srcRaw + layout.boneIndices),
                             reinterpret_cast<Vec3 *>(dstRaw + offsetof(SkinnedVertex, position)),
                             stride * LetterVertexStep,
                             sizeof(SkinnedVertex) * LetterVertexStep,
                             mesh.mBlueprint.vertexCount / LetterVertexStep,
                             *mesh.mBlueprint.skinInfo,
                             boneMap,
                             matrices);
        return;
    }

    processSkinMesh(reinterpret_cast<Vec3 const *>(srcRaw + layout.position),
                    reinterpret_cast<Vec3 const *>(srcRaw + layout.normal),
                    reinterpret_cast<float const *>(srcRaw + layout.weights),
                    reinterpret_cast<uint8_t const *>(srcRaw + layout.boneIndices),

                    reinterpret_cast<Vec3 *>(dstRaw + offsetof(SkinnedVertex, position)),
                    reinterpret_cast<Vec3 *>(dstRaw + offsetof(SkinnedVertex, normal)),

                    stride,                                         // srcVertexStride
                    stride,                                         // srcWeightStride
                    stride,                                         // srcBoneIndexStride
                    sizeof(SkinnedVertex),                          // dstVertexStride
                    mesh.mBlueprint.vertexCount,

                    *mesh.mBlueprint.skinInfo,
                    boneMap,
                    matrices);
}
} //namespace mutalisk
