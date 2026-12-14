#ifndef NEWAGE_XBOX_BILLBOARD_CLOUD_H_
#define NEWAGE_XBOX_BILLBOARD_CLOUD_H_

#include <xtl.h>
#include <vector>
#include "Billboard.h"

namespace mutalisk
{

// Camera facing quads which replace the triangles of a mesh, the PSP drew these as GU sprites.
// The Xbox draws them as a quad list from memory, so no index buffer is needed.
class BillboardCloud
{
  public:
    BillboardCloud(std::vector<Billboard> const &billboards);

    std::vector<Billboard> &billboards()
    {
        return mBillboards;
    }

  // right and up are the screen axes in the object space of the mesh
    void orientTowards(D3DXVECTOR3 const &right, D3DXVECTOR3 const &up);

  // with the effect's states set; position, normal, color and texture coordinates
    void draw(IDirect3DDevice8 &device) const;

    enum
    {
        VertexFormat = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEX1
    };

  private:
    struct Vertex
    {
        D3DXVECTOR3 position;
        D3DXVECTOR3 normal;
        D3DCOLOR color;
        D3DXVECTOR2 uv;
    };

    std::vector<Billboard> mBillboards;
    std::vector<Vertex> mVertices;
};

} // namespace mutalisk

#endif // NEWAGE_XBOX_BILLBOARD_CLOUD_H_
