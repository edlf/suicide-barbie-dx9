#ifndef NEWAGE_BILLBOARD_H_
#define NEWAGE_BILLBOARD_H_

#if defined _XBOX
#include <xtl.h>
#else
#include <d3d9.h>
#include <d3dx9.h>
#endif

namespace mutalisk
{

// one camera facing quad of a BillboardCloud (dx9BillboardCloud.h, xboxBillboardCloud.h)
struct Billboard
{
    D3DXVECTOR3 center;
    D3DXVECTOR3 normal;
    D3DCOLOR color;
    D3DXVECTOR2 uvTopLeft;
    D3DXVECTOR2 uvBottomRight;
    float halfSize;      // zero hides the billboard

    Billboard() : center(0.0f, 0.0f, 0.0f), normal(0.0f, 1.0f, 0.0f), color(0xffffffff), uvTopLeft(0.0f, 0.0f), uvBottomRight(1.0f, 1.0f), halfSize(0.0f)
    {
    }
};

} // namespace mutalisk

#endif // NEWAGE_BILLBOARD_H_
