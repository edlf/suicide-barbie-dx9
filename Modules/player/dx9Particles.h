#ifndef NEWAGE_DX9_PARTICLES_H_
#define NEWAGE_DX9_PARTICLES_H_

#include "dx9ScenePlayer.h"

namespace mutalisk
{

// Billboard effects ported from the PSP release. Prepare a scene once after loading it,
// then call the matching render function after each animation update.

// quads of the meshes named "*_sprite*" become camera facing sprites
void prepareSprites(Dx9RenderableScene& scene);
void renderSprites(Dx9RenderableScene const& scene);

// every triangle becomes a ball with the color of its vertex, popping up over time
void prepareBalls(Dx9RenderableScene& scene);
void renderBalls(Dx9RenderableScene const& scene);

// the skinned characters become clouds of letters which morph into each other
void prepareChars(Dx9RenderableScene& scene);
void renderChars(Dx9RenderableScene const& scene);

} // namespace mutalisk

#endif // NEWAGE_DX9_PARTICLES_H_
