#ifndef NEWAGE_DX9_BILLBOARD_CLOUD_H_
#define NEWAGE_DX9_BILLBOARD_CLOUD_H_

#include <d3d9.h>
#include <d3dx9.h>
#include <vector>
#include <Modules/mutalisk/com_ptr.h>
#include "Billboard.h"

namespace mutalisk
{

// Camera facing quads which replace the triangles of a mesh, the PSP drew these as GU sprites.
class BillboardCloud
{
  public:
    BillboardCloud(IDirect3DDevice9 &device, std::vector<Billboard> const &billboards);

    std::vector<Billboard> &billboards()
    {
        return mBillboards;
    }
    ID3DXMesh &mesh() const
    {
        return *mMesh;
    }

  // right and up are the screen axes in the object space of the mesh
    void orientTowards(D3DXVECTOR3 const &right, D3DXVECTOR3 const &up);

  private:
    void createIndices();

    std::vector<Billboard> mBillboards;
    com_ptr<ID3DXMesh> mMesh;
};

} // namespace mutalisk

#endif // NEWAGE_DX9_BILLBOARD_CLOUD_H_
