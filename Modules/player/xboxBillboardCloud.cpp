#include "xboxBillboardCloud.h"

namespace mutalisk
{

namespace
{
unsigned const VerticesPerBillboard = 4;
}

BillboardCloud::BillboardCloud(std::vector<Billboard> const &billboards) : mBillboards(billboards)
{
    orientTowards(D3DXVECTOR3(1.0f, 0.0f, 0.0f), D3DXVECTOR3(0.0f, 1.0f, 0.0f));
}

void BillboardCloud::orientTowards(D3DXVECTOR3 const &right, D3DXVECTOR3 const &up)
{
    mVertices.resize(mBillboards.size() * VerticesPerBillboard);
    Vertex *vertex = mVertices.empty() ? 0 : &mVertices[0];
    for (size_t q = 0; q < mBillboards.size(); ++q)
    {
        Billboard const &billboard = mBillboards[q];
        D3DXVECTOR3 const across = right * billboard.halfSize;
        D3DXVECTOR3 const upwards = up * billboard.halfSize;
        D3DXVECTOR2 const &topLeft = billboard.uvTopLeft;
        D3DXVECTOR2 const &bottomRight = billboard.uvBottomRight;

    // around the quad: top left, bottom left, bottom right, top right,
    // the winding of the Windows index list, which the effects cull as clockwise
        Vertex const corners[VerticesPerBillboard] = {
            {billboard.center - across + upwards, billboard.normal, billboard.color, topLeft},
            {billboard.center - across - upwards, billboard.normal, billboard.color, D3DXVECTOR2(topLeft.x, bottomRight.y)},
            {billboard.center + across - upwards, billboard.normal, billboard.color, bottomRight},
            {billboard.center + across + upwards, billboard.normal, billboard.color, D3DXVECTOR2(bottomRight.x, topLeft.y)},
        };
        for (unsigned corner = 0; corner < VerticesPerBillboard; ++corner)
        {
            *vertex++ = corners[corner];
        }
    }
}

void BillboardCloud::draw(IDirect3DDevice8 &device) const
{
    if (mVertices.empty())
    {
        return;
    }
    device.SetVertexShader(VertexFormat);
    device.DrawPrimitiveUP(D3DPT_QUADLIST, (UINT)mBillboards.size(), &mVertices[0], sizeof(Vertex));
}

} // namespace mutalisk
