#include "Particles.h"

#include <algorithm>
#include <math.h>
#include <stdlib.h>
#include <string>
#include <vector>

namespace mutalisk
{

namespace
{
float const Pi = 3.14159265f;

  // read access to the vertices of a mesh blueprint: position, normal and optionally color
class SourceMesh
{
  public:
    SourceMesh(mutalisk::data::mesh const &data) : mData(data)
    {
    }

    size_t triangleCount() const
    {
        return mData.indexCount / 3;
    }

    size_t index(size_t triangle, size_t corner) const
    {
        size_t const position = triangle * 3 + corner;
        if (mData.indexSize == 4)
        {
            return reinterpret_cast<unsigned const *>(mData.indexData)[position];
        }
        return reinterpret_cast<unsigned short const *>(mData.indexData)[position];
    }

    D3DXVECTOR3 const &position(size_t vertex) const
    {
        return element<D3DXVECTOR3>(vertex, 0);
    }
    D3DXVECTOR3 const &normal(size_t vertex) const
    {
        return element<D3DXVECTOR3>(vertex, sizeof(D3DXVECTOR3));
    }

    D3DCOLOR color(size_t vertex) const
    {
        if ((mData.fvfVertexDecl & D3DFVF_DIFFUSE) == 0)
        {
            return 0xffffffff;
        }
        return element<D3DCOLOR>(vertex, 2 * sizeof(D3DXVECTOR3));
    }

  private:
    template <typename T> T const &element(size_t vertex, size_t offset) const
    {
        return *reinterpret_cast<T const *>(mData.vertexData + vertex * mData.vertexStride + offset);
    }

    mutalisk::data::mesh const &mData;
};

void replaceByBillboards(RenderableMesh &mesh, std::vector<Billboard> const &billboards)
{
    setBillboards(mesh, billboards);
}

std::vector<unsigned> shuffledOrder(size_t count)
{
    std::vector<unsigned> order(count);
    for (size_t q = 0; q < count; ++q)
    {
        order[q] = static_cast<unsigned>(q);
    }
    for (size_t q = 0; q < count; ++q)
    {
        std::swap(order[q], order[rand() % count]);
    }
    return order;
}

  // a quad is two triangles which share the longest edge, its middle is the center of the quad
Billboard spriteFromTriangle(SourceMesh const &source, size_t triangle)
{
    size_t vertices[3];
    for (size_t corner = 0; corner < 3; ++corner)
    {
        vertices[corner] = source.index(triangle, corner);
    }

    float longest = 0.0f;
    float shortest = FLT_MAX;
    Billboard sprite;
    for (size_t corner = 0; corner < 3; ++corner)
    {
        D3DXVECTOR3 const &from = source.position(vertices[corner]);
        D3DXVECTOR3 const &to = source.position(vertices[(corner + 1) % 3]);
        D3DXVECTOR3 const edge = to - from;
        float const length = D3DXVec3Length(&edge);
        shortest = std::min<float>(shortest, length);
        if (length > longest)
        {
            longest = length;
            sprite.center = (from + to) * 0.5f;
        }
    }
    sprite.halfSize = shortest * 0.5f;
    sprite.normal = source.normal(vertices[0]);
    return sprite;
}

bool containsCenter(std::vector<Billboard> const &sprites, Billboard const &candidate)
{
    float const tolerance = candidate.halfSize * 0.1f;
    for (size_t q = 0; q < sprites.size(); ++q)
    {
        D3DXVECTOR3 const offset = sprites[q].center - candidate.center;
        if (D3DXVec3Length(&offset) <= tolerance)
        {
            return true;
        }
    }
    return false;
}

Billboard ballFromTriangle(SourceMesh const &source, size_t triangle)
{
    size_t const first = source.index(triangle, 0);
    size_t const second = source.index(triangle, 1);
    size_t const third = source.index(triangle, 2);

    D3DXVECTOR3 const side0 = source.position(second) - source.position(first);
    D3DXVECTOR3 const side1 = source.position(third) - source.position(first);
    D3DXVECTOR3 cross;
    D3DXVec3Cross(&cross, &side0, &side1);
    float const area = D3DXVec3Length(&cross) * 0.5f;

    Billboard ball;
    ball.center = source.position(first) + (side0 + side1) * 0.5f;
    ball.normal = source.normal(first);
    ball.color = source.color(first);
    // size factors of the PSP release
    ball.halfSize = sqrtf(area) * (1000.0f / 1300.0f) * 1.25f;
    return ball;
}

  // The balls are blended without writing depth, so they are drawn back to front: the face looks along +z
bool isBehind(Billboard const &ball, Billboard const &other)
{
    return ball.center.z < other.center.z;
}

  // grows from nothing, overshoots and settles at full size
float popScale(float age)
{
    if (age <= 0.0f)
    {
        return 0.0f;
    }
    if (age >= 1.0f)
    {
        return 1.0f;
    }
    float const overshoot = 1.2f;
    float const end = Pi - asinf(1.0f / overshoot);
    return overshoot * sinf(age * end);
}

  // The morph between the characters: wipe in, hold, wipe out, wipe in, then looping morphs.
struct CharMorph
{
    enum Stage
    {
        Looping,
        WipeIn,
        Hold,
        WipeOut,
        WipeBack
    };

    Stage stage;
    float progress;

    CharMorph(float sceneTime)
    {
        float const time = sceneTime + 0.1f;
        float const wipeInEnd = 1.0f;
        float const wipeOutStart = 10.46f;
        float const wipeOutEnd = 11.46f;
        float const wipeBackEnd = 12.46f;

        if (time < wipeInEnd)
        {
            stage = WipeIn;
            progress = 2.0f * time / wipeInEnd;
        }
        else if (time < wipeOutStart)
        {
            stage = Hold;
            progress = 2.0f;
        }
        else if (time < wipeOutEnd)
        {
            stage = WipeOut;
            progress = 1.0f + (1.0f - (time - wipeOutStart) / (wipeOutEnd - wipeOutStart));
        }
        else if (time < wipeBackEnd)
        {
            stage = WipeBack;
            progress = 1.0f + (time - wipeOutEnd) / (wipeBackEnd - wipeOutEnd);
        }
        else
        {
            float const loop = 5.0f;
            stage = Looping;
            progress = fmodf(time * 1.2f, loop);
            if (progress > loop - 0.5f)
            {
                progress = 0.0f;
            }
            progress = std::min<float>(progress, loop - 1.0f);
        }
    }

    // position of one letter between the source and target character
    D3DXVECTOR3 position(D3DXVECTOR3 from, D3DXVECTOR3 to, D3DXVECTOR3 const &pivot, float delay) const
    {
        if (stage == WipeIn)
        {
            to = from;
            from.z -= 1.0f;
        }
        else if (stage == WipeOut || stage == WipeBack)
        {
            to = from;
            from.z += (stage == WipeOut) ? 2.0f : -2.0f;
        }

        float amount = std::max<float>(0.0f, std::min<float>(progress - 0.5f * delay, 1.0f));
        if (amount != 0.0f && amount != 1.0f)
        {
            amount = sinf((amount - 0.5f) * Pi) * 0.5f + 0.5f;
        }

        D3DXVECTOR3 result = from + (to - from) * amount;
        if (stage == Looping)
        {
            result += (pivot - result) * (sinf(amount * Pi) * 0.75f);
        }
        return result;
    }
};

  // skinned vertex positions of the current frame, of the vertices which carry the letters
void letterPositions(RenderableMesh const &mesh, std::vector<D3DXVECTOR3> &positions)
{
    positions.resize(mesh.mBillboards->billboards().size());
    skinnedPositions(mesh, LetterVertexStep, positions);
}

RenderableMesh &meshOfActor(RenderableSceneT const &scene, size_t actor)
{
    size_t const meshIndex = scene.mBlueprint.actors[actor].meshIndex;
    return *const_cast<RenderableSceneT &>(scene).mResources.meshes[meshIndex].renderable;
}

void faceCamera(RenderableSceneT const &scene, size_t actor, BillboardCloud &cloud)
{
    D3DXVECTOR3 right;
    D3DXVECTOR3 up;
    screenAxes(scene, actor, right, up);
    cloud.orientTowards(right, up);
}

std::vector<size_t> billboardActors(RenderableSceneT const &scene)
{
    std::vector<size_t> actors;
    for (size_t q = 0; q < scene.mBlueprint.actors.size(); ++q)
    {
        if (meshOfActor(scene, q).mBillboards.get())
        {
            actors.push_back(q);
        }
    }
    return actors;
}
} // namespace

void prepareSprites(RenderableSceneT &scene)
{
    for (size_t q = 0; q < scene.mResources.meshes.size(); ++q)
    {
        if (std::string(scene.mBlueprint.meshIds[q]).find("_sprite") == std::string::npos)
        {
            continue;
        }

        RenderableMesh &mesh = *scene.mResources.meshes[q].renderable;
        SourceMesh const source(mesh.mBlueprint);
        std::vector<Billboard> sprites;
        for (size_t triangle = 0; triangle < source.triangleCount(); ++triangle)
        {
            Billboard const sprite = spriteFromTriangle(source, triangle);
            if (!containsCenter(sprites, sprite))
            {
                sprites.push_back(sprite);
            }
        }
        replaceByBillboards(mesh, sprites);
    }
}

void renderSprites(RenderableSceneT const &scene)
{
    std::vector<size_t> const actors = billboardActors(scene);
    for (size_t q = 0; q < actors.size(); ++q)
    {
        faceCamera(scene, actors[q], *meshOfActor(scene, actors[q]).mBillboards);
    }
}

void prepareBalls(RenderableSceneT &scene)
{
    for (size_t q = 0; q < scene.mResources.meshes.size(); ++q)
    {
        RenderableMesh &mesh = *scene.mResources.meshes[q].renderable;
        SourceMesh const source(mesh.mBlueprint);
        std::vector<Billboard> balls;
        for (size_t triangle = 0; triangle < source.triangleCount(); ++triangle)
        {
            balls.push_back(ballFromTriangle(source, triangle));
        }
        std::stable_sort(balls.begin(), balls.end(), isBehind);
        replaceByBillboards(mesh, balls);
    }
}

void renderBalls(RenderableSceneT const &scene)
{
    float const delayPerBall = 1.0f / 520.0f;
    float const halfLength = scene.mState.clip->clip_length() * 0.5f;
  // the balls disappear again in the second half of the clip
    float const time = (scene.mState.time > halfLength) ? 2.0f * halfLength - scene.mState.time : scene.mState.time;

    std::vector<size_t> const actors = billboardActors(scene);
    for (size_t q = 0; q < actors.size(); ++q)
    {
        BillboardCloud &cloud = *meshOfActor(scene, actors[q]).mBillboards;
        std::vector<Billboard> &balls = cloud.billboards();

        srand(0);
        std::vector<unsigned> const order = shuffledOrder(balls.size());
        std::vector<float> fullSizes(balls.size());
        for (size_t turn = 0; turn < order.size(); ++turn)
        {
            size_t const ball = order[turn];
            fullSizes[ball] = balls[ball].halfSize;
            balls[ball].halfSize *= popScale((time - (turn + 1) * delayPerBall) * 2.5f);
        }

        faceCamera(scene, actors[q], cloud);
        for (size_t ball = 0; ball < balls.size(); ++ball)
        {
            balls[ball].halfSize = fullSizes[ball];
        }
    }
}

void prepareChars(RenderableSceneT &scene)
{
    int const lettersPerRow = 4;
    float const letterExtent = 1.0f / lettersPerRow;

    for (size_t q = 0; q < scene.mResources.meshes.size(); ++q)
    {
        RenderableMesh &mesh = *scene.mResources.meshes[q].renderable;
        if (!mesh.mBlueprint.skinInfo)
        {
            continue;
        }

        srand(0);
        std::vector<Billboard> letters(mesh.mBlueprint.vertexCount / LetterVertexStep);
        for (size_t letter = 0; letter < letters.size(); ++letter)
        {
            float const u = letterExtent * (rand() % lettersPerRow);
            float const v = letterExtent * (rand() % lettersPerRow);
            letters[letter].uvTopLeft = D3DXVECTOR2(u, v);
            letters[letter].uvBottomRight = D3DXVECTOR2(u + letterExtent, v + letterExtent);
        }
        replaceByBillboards(mesh, letters);
    }
}

void renderChars(RenderableSceneT const &scene)
{
    float const letterHalfSize = 0.03f;
    std::vector<size_t> const actors = billboardActors(scene);
    if (actors.empty())
    {
        return;
    }

    CharMorph const morph(scene.mState.time);
    size_t visibleLetters = meshOfActor(scene, actors[0]).mBillboards->billboards().size();
    for (size_t q = 1; q < actors.size(); ++q)
    {
        visibleLetters = std::min<size_t>(visibleLetters, meshOfActor(scene, actors[q]).mBillboards->billboards().size());
    }

    srand(0);
    std::vector<unsigned> const delays = shuffledOrder(visibleLetters);

    static std::vector<std::vector<D3DXVECTOR3>> positions;
    positions.resize(actors.size());
    for (size_t q = 0; q < actors.size(); ++q)
    {
        letterPositions(meshOfActor(scene, actors[q]), positions[q]);
    }

  // each character morphs towards the next one
    for (size_t q = 0; q < actors.size(); ++q)
    {
        RenderableMesh &mesh = meshOfActor(scene, actors[q]);
        std::vector<D3DXVECTOR3> const &from = positions[q];
        std::vector<D3DXVECTOR3> const &to = positions[(q + 1) % actors.size()];
        std::vector<Billboard> &letters = mesh.mBillboards->billboards();

        for (size_t letter = 0; letter < letters.size(); ++letter)
        {
            bool const visible = letter < visibleLetters;
            letters[letter].halfSize = visible ? letterHalfSize : 0.0f;
            if (visible)
            {
                float const delay = delays[letter] / static_cast<float>(visibleLetters);
                letters[letter].center = morph.position(from[letter], to[letter], to[0], delay);
            }
        }
        faceCamera(scene, actors[q], *mesh.mBillboards);
    }
}

} // namespace mutalisk
