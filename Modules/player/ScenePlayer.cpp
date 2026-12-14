#include "ScenePlayer.h"

#include <Modules/mutant/mutant.h>

namespace mutalisk
{
////////////////////////////////////////////////
std::string gResourcePath = "";
void setResourcePath(std::string const &path)
{
    gResourcePath = path;
}

std::string getResourcePath()
{
    return gResourcePath;
}

std::auto_ptr<mutant::mutant_reader> createFileReader(std::string const &fileName)
{
    std::cout << fileName << std::endl;
    std::auto_ptr<mutant::binary_input> input = mutant::reader_factory::createInput(gResourcePath + fileName);
    std::auto_ptr<mutant::mutant_reader> mutReader(new mutant::mutant_reader(input));
    mutReader->enableLog(true);

    return mutReader;
}

void setMatrix(CTransform::t_matrix &matrix, float const *matrixData)
{
  // new-age wants transposed matrix
    matrix = xMat34(matrixData[0],
                    matrixData[4],
                    matrixData[8],
                    matrixData[1],
                    matrixData[5],
                    matrixData[9],
                    matrixData[2],
                    matrixData[6],
                    matrixData[10],
                    matrixData[12],
                    matrixData[13],
                    matrixData[14]);
}

namespace
{
  // the matrices from each bone's bind pose to where its node is now
std::vector<CTransform::t_matrix> &boneWorldMatrices(mutalisk::data::skin_info const &skinInfo, CSkinnedAlgos::BoneMapT const &boneMap,
                                                     CTransform::t_matrix const *matrices)
{
    static std::vector<CTransform::t_matrix> worldMatrices;
    worldMatrices.resize(boneMap.size());
    for (size_t q = 0; q < boneMap.size(); ++q)
    {
        CTransform::t_matrix bindPose;
        setMatrix(bindPose, skinInfo.bones[boneMap[q].first].matrix.data);
        CTransform::t_matrix fromBindPose;
        Mat34_invertOrthogonal(&fromBindPose, &bindPose);
        CTransform::t_matrix current = matrices[boneMap[q].second];
        worldMatrices[q] = current * fromBindPose;
    }
    return worldMatrices;
}
} // namespace

void CSkinnedAlgos::processSkinPositions(Vec3 const *srcPositions, float const *srcWeights, uint8_t const *srcBoneIndices, Vec3 *dstPositions,
                                         size_t srcVertexStride, size_t dstVertexStride, size_t vertexCount, mutalisk::data::skin_info const &skinInfo,
                                         BoneMapT const &boneMap, CTransform::t_matrix const *matrices)
{
    std::vector<CTransform::t_matrix> &worldMatrices = boneWorldMatrices(skinInfo, boneMap, matrices);
    uint8_t const *source = reinterpret_cast<uint8_t const *>(srcPositions);
    uint8_t const *weightsRaw = reinterpret_cast<uint8_t const *>(srcWeights);
    uint8_t const *boneIndicesRaw = reinterpret_cast<uint8_t const *>(srcBoneIndices);
    uint8_t *destination = reinterpret_cast<uint8_t *>(dstPositions);
    for (size_t q = 0; q < vertexCount; ++q)
    {
        CTransform::t_vector position = *reinterpret_cast<CTransform::t_vector const *>(source + q * srcVertexStride);
        float const *weights = reinterpret_cast<float const *>(weightsRaw + q * srcVertexStride);
        uint8_t const *boneIndices = boneIndicesRaw + q * srcVertexStride;
        CTransform::t_vector skinned(0.0f, 0.0f, 0.0f);
        for (size_t w = 0; w < skinInfo.weightsPerVertex; ++w)
        {
            if (weights[w] < 0.001f)
            {
                continue;
            }
            Vec3 moved;
            Vec3_setMat34MulVec3(&moved, &worldMatrices[boneIndices[w]], &position);
            Vec3_scale(&moved, &moved, weights[w]);
            Vec3_add(&skinned, &skinned, &moved);
        }
        *reinterpret_cast<Vec3 *>(destination + q * dstVertexStride) = skinned;
    }
}

void CSkinnedAlgos::processSkinMesh(Vec3 const *srcPositions, Vec3 const *srcNormals, float const *srcWeights, uint8_t const *srcBoneIndices,
                                    Vec3 *dstPositions, Vec3 *dstNormals, size_t srcVertexStride, size_t srcWeightStride, size_t srcBoneIndexStride,
                                    size_t dstVertexStride, size_t vertexCount, mutalisk::data::skin_info const &skinInfo, BoneMapT const &boneMap,
                                    CTransform::t_matrix const *matrices)
{
    std::vector<CTransform::t_matrix> &worldMatrices = boneWorldMatrices(skinInfo, boneMap, matrices);

    uint8_t const *srcPositionsRaw = reinterpret_cast<uint8_t const *>(srcPositions);
    uint8_t const *srcNormalsRaw = reinterpret_cast<uint8_t const *>(srcNormals);
    uint8_t const *srcWeightsRaw = reinterpret_cast<uint8_t const *>(srcWeights);
    uint8_t const *srcBoneIndicesRaw = reinterpret_cast<uint8_t const *>(srcBoneIndices);

    uint8_t *dstPositionsRaw = reinterpret_cast<uint8_t *>(dstPositions);
    uint8_t *dstNormalsRaw = reinterpret_cast<uint8_t *>(dstNormals);
    for (size_t q = 0; q < vertexCount; ++q)
    {
        CTransform::t_vector pos3 = *reinterpret_cast<CTransform::t_vector const *>(srcPositionsRaw + q * srcVertexStride);
        CTransform::t_vector nrm3 = *reinterpret_cast<CTransform::t_vector const *>(srcNormalsRaw + q * srcVertexStride);
        float const *weights = reinterpret_cast<float const *>(srcWeightsRaw + q * srcWeightStride);
        uint8_t const *boneIndices = srcBoneIndicesRaw + q * srcBoneIndexStride;
        CTransform::t_vector accumP3(0.0f, 0.0f, 0.0f), accumN3(0.0f, 0.0f, 0.0f);

        for (size_t w = 0; w < skinInfo.weightsPerVertex; ++w)
        {
            uint8_t boneId = boneIndices[w];
            ASSERT(boneId < worldMatrices.size());
      // ASSERT(boneId <= lastI);
            float boneWeight = weights[w];

            if (boneWeight < 0.001f)
            {
                continue;
            }

            Mat34 &worldMatrix = worldMatrices[boneId];

            Vec3 v3;
            Vec3_setMat34MulVec3(&v3, &worldMatrix, &pos3);
            Vec3_scale(&v3, &v3, boneWeight);
            Vec3_add(&accumP3, &accumP3, &v3);

            Vec3 n3;
            Vec3_setMat33MulVec3(&n3, &worldMatrix.Rot, &nrm3);
            Vec3_scale(&n3, &n3, boneWeight);
            Vec3_add(&accumN3, &accumN3, &n3);
        }

        *dstPositions = accumP3;
        *dstNormals = accumN3;

        dstPositionsRaw += dstVertexStride;
        dstNormalsRaw += dstVertexStride;
        dstPositions = reinterpret_cast<Vec3 *>(dstPositionsRaw);
        dstNormals = reinterpret_cast<Vec3 *>(dstNormalsRaw);
    }
}
} // namespace mutalisk
