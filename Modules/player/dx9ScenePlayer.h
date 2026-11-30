#ifndef NEWAGE_DX9_SCENEPLAYER_H_
#define NEWAGE_DX9_SCENEPLAYER_H_

#include "cfg.h"
#include <memory>
#include <d3d9.h>
#include <d3dx9.h>

#include <Modules/mutalisk/mutalisk.h>

#include "Animators.h"
#include "AnimatorAlgos.h"

#include "ScenePlayer.h"
#include "dx9BillboardCloud.h"

namespace mutalisk
{

struct RenderContext
{
  com_ptr<IDirect3DDevice9>  device;
  com_ptr<ID3DXEffect>    defaultEffect;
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
  RenderableMesh(mutalisk::data::mesh const& blueprint) : mBlueprint(blueprint) {}
  ~RenderableMesh() {}
  mutalisk::data::mesh const&      mBlueprint;
  com_ptr<ID3DXMesh>          mNative;
  // when present these are drawn instead of the native mesh
  std::auto_ptr<BillboardCloud>  mBillboards;

private:
  RenderableMesh(RenderableMesh const& c);
  RenderableMesh& operator= (RenderableMesh const& c);
};

struct RenderableTexture
{
  RenderableTexture(mutalisk::data::texture const& blueprint)
  : mBlueprint(blueprint)
  {
  }

  ~RenderableTexture() {}

  mutalisk::data::texture const& mBlueprint;

private:
  RenderableTexture(RenderableTexture const& c);
  RenderableTexture& operator= (RenderableTexture const& c);
};

////////////////////////////////////////////////
struct Dx9RenderableScene : public RenderableScene
{
  Dx9RenderableScene(mutalisk::data::scene const& blueprint) : RenderableScene(blueprint) {}

  struct NativeSharedResources {
    mutalisk::array<com_ptr<IDirect3DTexture9> >  textures;
  };

  NativeSharedResources  mNativeResources;
};

std::auto_ptr<Dx9RenderableScene> prepare(RenderContext& rc, mutalisk::data::scene const& data);
std::auto_ptr<RenderableMesh> prepare(RenderContext& rc, mutalisk::data::mesh const& data);
//std::auto_ptr<RenderableTexture> prepare(RenderContext& rc, mutalisk::data::texture const& data);
void update(Dx9RenderableScene& scene, float deltaTime);
void process(Dx9RenderableScene& scene);
// screen axes of the scene camera, expressed in the object space of an actor
void screenAxes(Dx9RenderableScene const& scene, size_t actor, D3DXVECTOR3& right, D3DXVECTOR3& up);
void render(RenderContext& rc, Dx9RenderableScene const& scene, int maxActors = -1);

// for Particles.cpp: replaces the mesh by camera facing quads
void setBillboards(RenderableMesh& mesh, std::vector<Billboard> const& billboards);
// for Particles.cpp: the current, skinned positions of every step-th vertex
void skinnedPositions(RenderableMesh const& mesh, size_t step, std::vector<D3DXVECTOR3>& positions);

} // namespace mutalisk

#endif // NEWAGE_DX9_SCENEPLAYER_H_
