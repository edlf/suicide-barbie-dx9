#ifndef NEWAGE_DX9_BILLBOARD_CLOUD_H_
#define NEWAGE_DX9_BILLBOARD_CLOUD_H_

#include <d3d9.h>
#include <d3dx9.h>
#include <vector>
#include <Modules/mutalisk/com_ptr.h>

namespace mutalisk
{

struct Billboard
{
  D3DXVECTOR3 center;
  D3DXVECTOR3 normal;
  D3DCOLOR color;
  D3DXVECTOR2 uvTopLeft;
  D3DXVECTOR2 uvBottomRight;
  float halfSize;      // zero hides the billboard

  Billboard()
  : center(0.0f, 0.0f, 0.0f), normal(0.0f, 1.0f, 0.0f), color(0xffffffff)
  , uvTopLeft(0.0f, 0.0f), uvBottomRight(1.0f, 1.0f), halfSize(0.0f) {}
};

// Camera facing quads which replace the triangles of a mesh, the PSP drew these as GU sprites.
class BillboardCloud
{
public:
  BillboardCloud(IDirect3DDevice9& device, std::vector<Billboard> const& billboards);

  std::vector<Billboard>& billboards() { return mBillboards; }
  ID3DXMesh& mesh() const { return *mMesh; }

  // right and up are the screen axes in the object space of the mesh
  void orientTowards(D3DXVECTOR3 const& right, D3DXVECTOR3 const& up);

private:
  void createIndices();

  std::vector<Billboard> mBillboards;
  com_ptr<ID3DXMesh> mMesh;
};

} // namespace mutalisk

#endif // NEWAGE_DX9_BILLBOARD_CLOUD_H_
