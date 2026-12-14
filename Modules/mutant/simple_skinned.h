#ifndef MUTANT_SIMPLE_SKINNED_H_
#define MUTANT_SIMPLE_SKINNED_H_

#include "Base/Common/Types.h"

namespace mutant
{
struct simple_skinned
{
    struct Vec3
    {
        float data[3];
    };
    struct Mat16
    {
        float data[16];
    };
    struct Bone
    {
        Mat16 matrix;
        std::string name;
    };

    unsigned int vertexCount;
    Vec3 *positions;
    Vec3 *normals;

    unsigned int weightsPerVertex;
    float *weights;
    uint16_t *boneIndices;

    unsigned int indexCount;
    uint16_t *indices;

    unsigned int boneCount;
    Bone *bones;
};
} // namespace mutant

#endif // MUTANT_SIMPLE_SKINNED_H_
