#include "dx9BillboardCloud.h"

#include <Modules/mutalisk/errors.h>
#include <Modules/mutalisk/dx9Helpers.h>

namespace mutalisk
{

namespace
{
struct Vertex
{
    D3DXVECTOR3 position;
    D3DXVECTOR3 normal;
    D3DCOLOR color;
    D3DXVECTOR2 uv;

    enum
    {
        Format = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEX1
    };
};

DWORD const VerticesPerBillboard = 4;
DWORD const TrianglesPerBillboard = 2;
} // namespace

BillboardCloud::BillboardCloud(IDirect3DDevice9 &device, std::vector<Billboard> const &billboards) : mBillboards(billboards)
{
    DWORD const count = static_cast<DWORD>(mBillboards.size());
    DX_MSG("create billboard mesh") =
        D3DXCreateMeshFVF(count * TrianglesPerBillboard, count * VerticesPerBillboard, D3DXMESH_MANAGED | D3DXMESH_32BIT, Vertex::Format, &device, &mMesh);
    createIndices();
    orientTowards(D3DXVECTOR3(1.0f, 0.0f, 0.0f), D3DXVECTOR3(0.0f, 1.0f, 0.0f));
}

void BillboardCloud::createIndices()
{
  // counter clockwise on screen, the effect file culls clockwise faces
    DWORD const corners[] = {0, 2, 3, 0, 3, 1};

    DWORD *indices = 0;
    DWORD *attributes = 0;
    DX_MSG("lock billboard indices") = mMesh->LockIndexBuffer(0, reinterpret_cast<void **>(&indices));
    DX_MSG("lock billboard attributes") = mMesh->LockAttributeBuffer(0, &attributes);
    for (size_t billboard = 0; billboard < mBillboards.size(); ++billboard)
    {
        for (size_t corner = 0; corner < _countof(corners); ++corner)
        {
            *indices++ = static_cast<DWORD>(billboard * VerticesPerBillboard) + corners[corner];
        }
        for (DWORD triangle = 0; triangle < TrianglesPerBillboard; ++triangle)
        {
            *attributes++ = 0;
        }
    }
    mMesh->UnlockAttributeBuffer();
    mMesh->UnlockIndexBuffer();
}

void BillboardCloud::orientTowards(D3DXVECTOR3 const &right, D3DXVECTOR3 const &up)
{
    Vertex *vertex = 0;
    DX_MSG("lock billboard vertices") = mMesh->LockVertexBuffer(0, reinterpret_cast<void **>(&vertex));
    for (size_t q = 0; q < mBillboards.size(); ++q)
    {
        Billboard const &billboard = mBillboards[q];
        D3DXVECTOR3 const across = right * billboard.halfSize;
        D3DXVECTOR3 const upwards = up * billboard.halfSize;
        D3DXVECTOR2 const &topLeft = billboard.uvTopLeft;
        D3DXVECTOR2 const &bottomRight = billboard.uvBottomRight;

        Vertex const corners[VerticesPerBillboard] = {
            {billboard.center - across + upwards, billboard.normal, billboard.color, topLeft},
            {billboard.center + across + upwards, billboard.normal, billboard.color, D3DXVECTOR2(bottomRight.x, topLeft.y)},
            {billboard.center - across - upwards, billboard.normal, billboard.color, D3DXVECTOR2(topLeft.x, bottomRight.y)},
            {billboard.center + across - upwards, billboard.normal, billboard.color, bottomRight},
        };
        for (DWORD corner = 0; corner < VerticesPerBillboard; ++corner)
        {
            *vertex++ = corners[corner];
        }
    }
    mMesh->UnlockVertexBuffer();
}

} // namespace mutalisk
