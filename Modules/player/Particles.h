#ifndef NEWAGE_PARTICLES_H_
#define NEWAGE_PARTICLES_H_

#include "platform.h"

namespace mutalisk
{

// Billboard effects ported from the PSP release. Prepare a scene once after loading it,
// then call the matching render function after each animation update.
// The platform's scene player provides setBillboards() and skinnedPositions().

// quads of the meshes named "*_sprite*" become camera facing sprites
void prepareSprites(RenderableSceneT &scene);
void renderSprites(RenderableSceneT const &scene);

// every triangle becomes a ball with the color of its vertex, popping up over time
void prepareBalls(RenderableSceneT &scene);
void renderBalls(RenderableSceneT const &scene);

// the skinned characters become clouds of letters which morph into each other; each letter sits on a vertex,
// every LetterVertexStep-th of the mesh, so the others need no skinning
enum
{
    LetterVertexStep = 2
};
void prepareChars(RenderableSceneT &scene);
void renderChars(RenderableSceneT const &scene);

} // namespace mutalisk

#endif // NEWAGE_PARTICLES_H_
