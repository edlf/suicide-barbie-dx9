#ifndef MUTALISK_PLAYER__XBOX_SCENE_PLAYER_H_
#define MUTALISK_PLAYER__XBOX_SCENE_PLAYER_H_

// The Xbox counterpart of dx9ScenePlayer.h: the scenes drawn with Direct3D 8 and the effects of
// xboxEffects.cpp in place of the effect file.

#include "cfg.h"
#include <memory>
#include <vector>
#include <xtl.h>

#include <Modules/mutalisk/mutalisk.h>

#include "Animators.h"
#include "AnimatorAlgos.h"

#include "ScenePlayer.h"
#include "xboxBillboardCloud.h"

namespace mutalisk
{

struct RenderContext
{
  com_ptr<IDirect3DDevice8>  device;
  D3DXMATRIX          viewMatrix;
  D3DXMATRIX          projMatrix;
  D3DXMATRIX          viewProjMatrix;

  float            znear;
  float            zfar;

  // when set, the scene is rendered as seen in this mirror
  Mat34*  cameraReflection;

  RenderContext() : znear(1.0f), zfar(50.0f), cameraReflection(0) {}
};

struct RenderableMesh
{
  RenderableMesh(mutalisk::data::mesh const& blueprint);
  ~RenderableMesh();

  mutalisk::data::mesh const&    mBlueprint;

  // the vertices as drawn: the exported layout, or for skinned meshes position, normal and
  // texture coordinates (the Xbox has no vertex format with their five blend weights)
  DWORD              mVertexFormat;
  unsigned            mVertexStride;
  // buffers set up without the device, in memory of the mesh's own: the scenes are loaded on a thread while
  // the intro plays, and the device is not thread safe; unused (no memory) for skinned meshes
  IDirect3DVertexBuffer8      mVertices;
  IDirect3DIndexBuffer8       mIndices;
  void*              mVertexMemory;
  void*              mIndexMemory;
  // skinned meshes are transformed on the CPU every frame and drawn from here
  std::vector<unsigned char>    mSkinnedVertices;

  // when present these are drawn instead of the mesh
  std::auto_ptr<BillboardCloud>  mBillboards;

private:
  RenderableMesh(RenderableMesh const& c);
  RenderableMesh& operator= (RenderableMesh const& c);
};

struct RenderableTexture
{
  RenderableTexture(mutalisk::data::texture const& blueprint) : mBlueprint(blueprint) {}
  mutalisk::data::texture const& mBlueprint;

private:
  RenderableTexture(RenderableTexture const& c);
  RenderableTexture& operator= (RenderableTexture const& c);
};

////////////////////////////////////////////////
struct XboxRenderableScene : public RenderableScene
{
  XboxRenderableScene(mutalisk::data::scene const& blueprint);
  ~XboxRenderableScene();

  struct NativeSharedResources {
    mutalisk::array<com_ptr<IDirect3DTexture8> >  textures;
  };

  NativeSharedResources  mNativeResources;

  // The textures come from the bundle of the scene's folder (textures.xpr, Xbox\BuildTextureBundles.ps1),
  // loaded and unloaded at the load points of the PSP release, see loadTextures().
  std::string        mTextureFolder;
  bool          mTexturesLoaded;  // its bundle asked for
  bool          mTexturesBound;   // its textures taken from the bundle, once read
  DWORD          mLastDrawn;    // GetTickCount() of the last frame it was drawn in
};

std::auto_ptr<XboxRenderableScene> prepare(RenderContext& rc, mutalisk::data::scene const& data);
std::auto_ptr<RenderableMesh> prepare(RenderContext& rc, mutalisk::data::mesh const& data);
void update(XboxRenderableScene& scene, float deltaTime);
void process(XboxRenderableScene& scene);
// screen axes of the scene camera, expressed in the object space of an actor
void screenAxes(XboxRenderableScene const& scene, size_t actor, D3DXVECTOR3& right, D3DXVECTOR3& up);
void render(RenderContext& rc, XboxRenderableScene const& scene, int maxActors = -1);

// The textures of a scene, from its folder's bundle, shared by the scenes of one folder.
// A scene drawn without its textures loads them then, as when scrubbing back, and the textures of the
// scenes not drawn in the last two seconds are unloaded with it, so that memory stays bounded.
// The bundles are read on a thread of their own, so that the load points do not read the disc during a
// frame; a scene drawn before its bundle arrived waits for it.
void loadTextures(XboxRenderableScene& scene);
void unloadTextures(XboxRenderableScene& scene);
// once a frame: frees the bundles let go of, once the GPU is done with them
void updateTextureLoading();

// for Particles.cpp: replaces the mesh by camera facing quads
void setBillboards(RenderableMesh& mesh, std::vector<Billboard> const& billboards);
// for Particles.cpp: the current, skinned positions of every step-th vertex
void skinnedPositions(RenderableMesh const& mesh, size_t step, std::vector<D3DXVECTOR3>& positions);

} // namespace mutalisk

#endif // MUTALISK_PLAYER__XBOX_SCENE_PLAYER_H_
