#include "Export.h"

#include <algorithm>
#include <string.h>

#include <Modules/mutalisk/utility.h>
#include <Modules/mutalisk/dx9.h>
#include <Modules/mutant/writer.h>
#include <Modules/mutant/io_factory.h>

using namespace fbxsdk;

namespace mutalisk
{

namespace
{
int const PolygonSize = 3;

OutputSkinnedMesh::IndexT processIndex(int index)
{
    if (index < 0 || index > 0xffff)
    {
        warning("Couldn't convert 32bit index to 16bit index");
        return 0;
    }
    return static_cast<OutputSkinnedMesh::IndexT>(index);
}

template <typename Element> int elementIndex(Element const *element, int directIndex)
{
    return (element->GetReferenceMode() == FbxLayerElement::eIndexToDirect) ? element->GetIndexArray().GetAt(directIndex) : directIndex;
}

void samplePosition(OutputSkinnedMesh::Vec3 &position, FbxMesh &mesh, int polygon, int corner, FbxVector4 const &pivot)
{
    FbxVector4 const &point = mesh.GetControlPoints()[mesh.GetPolygonVertex(polygon, corner)];
    for (int axis = 0; axis < 3; ++axis)
    {
        position[axis] = static_cast<float>(point[axis] - pivot[axis]) * gExport.settings.globalScale;
    }
}

void sampleNormal(OutputSkinnedMesh::Vec3 &normal, FbxMesh &mesh, FbxLayerElementNormal const *normals, int polygon, int corner)
{
    FbxVector4 value(0, 1, 0);
    if (normals && normals->GetMappingMode() == FbxLayerElement::eByControlPoint)
    {
        int const controlPoint = mesh.GetPolygonVertex(polygon, corner);
        if (normals->GetReferenceMode() == FbxLayerElement::eDirect || normals->GetReferenceMode() == FbxLayerElement::eIndexToDirect)
        {
            value = normals->GetDirectArray().GetAt(elementIndex(normals, controlPoint));
        }
    }
    else
    {
        mesh.GetPolygonVertexNormal(polygon, corner, value);
    }
    for (int axis = 0; axis < 3; ++axis)
    {
        normal[axis] = static_cast<float>(value[axis]);
    }
}

void sampleUv(OutputSkinnedMesh::Vec3 &uvw, FbxMesh &mesh, FbxLayerElementUV const *uvs, int polygon, int corner)
{
    FbxVector2 uv(0.0, 0.0);
    if (uvs && uvs->GetMappingMode() == FbxLayerElement::eByControlPoint)
    {
        if (uvs->GetReferenceMode() == FbxLayerElement::eDirect || uvs->GetReferenceMode() == FbxLayerElement::eIndexToDirect)
        {
            uv = uvs->GetDirectArray().GetAt(elementIndex(uvs, mesh.GetPolygonVertex(polygon, corner)));
        }
    }
    else if (uvs && uvs->GetMappingMode() == FbxLayerElement::eByPolygonVertex)
    {
        int const uvIndex = (std::max)(mesh.GetTextureUVIndex(polygon, corner), 0);
        if (uvs->GetReferenceMode() == FbxLayerElement::eDirect || uvs->GetReferenceMode() == FbxLayerElement::eIndexToDirect)
        {
            uv = uvs->GetDirectArray().GetAt(uvIndex);
        }
    }

    uvw[0] = static_cast<float>(uv[0]);
    uvw[1] = static_cast<float>(1.0 - uv[1]);
    uvw[2] = 0.0f;
}

void sampleColor(OutputSkinnedMesh::Vertex::ColorT &color, FbxMesh &mesh, FbxLayerElementVertexColor const *colors, int polygon, int corner)
{
    FbxColor value(1.0, 1.0, 1.0);
    if (colors && (colors->GetReferenceMode() == FbxLayerElement::eDirect || colors->GetReferenceMode() == FbxLayerElement::eIndexToDirect))
    {
        if (colors->GetMappingMode() == FbxLayerElement::eByControlPoint)
        {
            value = colors->GetDirectArray().GetAt(elementIndex(colors, mesh.GetPolygonVertex(polygon, corner)));
        }
        else if (colors->GetMappingMode() == FbxLayerElement::eByPolygonVertex)
        {
            value = colors->GetDirectArray().GetAt(elementIndex(colors, mesh.GetPolygonVertexIndex(polygon) + corner));
        }
    }
    // D3DCOLOR is stored as BGRA
    color = mutalisk::data::colorRGBAtoDWORD(
        static_cast<float>(value.mBlue), static_cast<float>(value.mGreen), static_cast<float>(value.mRed), static_cast<float>(value.mAlpha));
}

FbxSkin *skinOf(FbxMesh &mesh)
{
    return (mesh.GetDeformerCount(FbxDeformer::eSkin) > 0) ? static_cast<FbxSkin *>(mesh.GetDeformer(0, FbxDeformer::eSkin)) : 0;
}

void sampleWeights(OutputSkinnedMesh::Vertex::WeightsT &weights, FbxSkin const *skin, int controlPoint)
{
    if (!skin)
    {
        return;
    }
    for (int bone = 0; bone < skin->GetClusterCount(); ++bone)
    {
        FbxCluster const *cluster = skin->GetCluster(bone);
        int const *indices = cluster->GetControlPointIndices();
        double const *values = cluster->GetControlPointWeights();
        for (int q = 0; q < cluster->GetControlPointIndicesCount(); ++q)
        {
            float const weight = static_cast<float>(values[q]);
            if (indices[q] == controlPoint && weight > WEIGHT_EPSILON)
            {
                weights.push_back(std::make_pair(static_cast<OutputSkinnedMesh::Vertex::BoneIndexT>(bone), weight));
            }
        }
    }
}

  // orders vertices by everything except their bone weights, like the original exporter
struct VertexLess
{
    bool operator()(OutputSkinnedMesh::Vertex const &left, OutputSkinnedMesh::Vertex const &right) const
    {
        return memcmp(&left, &right, offsetof(OutputSkinnedMesh::Vertex, weights)) < 0;
    }
};

OutputTexture *textureResourceOf(FbxFileTexture *texture)
{
    return texture ? processTextureResource(std::string(texture->GetRelativeFileName())) : 0;
}

  // The FBX 6 files assign textures per polygon; the current SDK connects them to the material.
FbxFileTexture *diffuseTexture(FbxLayerElementTexture const *textures, int textureIndex, FbxSurfaceMaterial *material)
{
    if (textures && textureIndex >= 0 && textureIndex < textures->GetDirectArray().GetCount())
    {
        return FbxCast<FbxFileTexture>(textures->GetDirectArray().GetAt(textureIndex));
    }
    if (!material)
    {
        return 0;
    }
    FbxProperty const diffuse = material->FindProperty(FbxSurfaceMaterial::sDiffuse);
    return diffuse.IsValid() ? diffuse.GetSrcObject<FbxFileTexture>(0) : 0;
}

int perPolygonCount(FbxLayerElement const *element, FbxMesh const &mesh)
{
    if (element->GetMappingMode() == FbxLayerElement::eByPolygon)
    {
        return mesh.GetPolygonCount();
    }
    if (element->GetMappingMode() == FbxLayerElement::eAllSame)
    {
        return 1;
    }
    return 0;
}

struct Triangle
{
    int polygon;
    int corners[PolygonSize];
};
typedef std::vector<Triangle> TrianglesT;

  // The triangulation of the FBX SDK the demo data was made with (the "legacy" one of the current SDK, which refuses some
  // of the meshes): a strip that zig-zags between the front and the back of the polygon, (0 1 2) (2 3 0) (0 3 n-1) (3 4 n-1) ...
void triangulatePolygon(int polygon, int cornerCount, TrianglesT &triangles)
{
    if (cornerCount < 3)
    {
        return;
    }
    Triangle const first = {polygon, {0, 1, 2}};
    triangles.push_back(first);

    int front = 2;
    int back = cornerCount;
    for (int step = 1; step < cornerCount - 2; ++step)
    {
        bool const advanceFront = (step % 2) == 1;
        if (advanceFront)
        {
            Triangle const triangle = {polygon, {front, front + 1, back % cornerCount}};
            triangles.push_back(triangle);
            ++front;
        }
        else
        {
            Triangle const triangle = {polygon, {back % cornerCount, front, back - 1}};
            triangles.push_back(triangle);
            --back;
        }
    }
}

TrianglesT triangulate(FbxMesh const &mesh)
{
    TrianglesT triangles;
    for (int polygon = 0; polygon < mesh.GetPolygonCount(); ++polygon)
    {
        triangulatePolygon(polygon, mesh.GetPolygonSize(polygon), triangles);
    }
    return triangles;
}

  // every unique combination of material and texture becomes a subset of the mesh
void processMaterials(FbxNode *node, FbxMesh *mesh, TrianglesT const &triangles, std::vector<OutputSkinnedMesh::IndexT> const &indices,
                      OutputScene::MaterialsT &materials, OutputSkinnedMesh::SubsetsT *subsets)
{
    if (mesh->GetLayerCount() == 0)
    {
        return;
    }
    FbxLayer *layer = mesh->GetLayer(0);
    FbxLayerElementMaterial const *materialElement = layer->GetMaterials();
    FbxLayerElementTexture const *textureElement = layer->GetTextures(FbxLayerElement::eTextureDiffuse);
    if (!materialElement)
    {
        warning("No materials found");
        return;
    }

    int const materialIndexCount = perPolygonCount(materialElement, *mesh);
    int const textureIndexCount = textureElement ? perPolygonCount(textureElement, *mesh) : 0;
    if (materialIndexCount == 0 || (textureElement && textureIndexCount == 0))
    {
        warning("Not supported mapping mode for the materials or textures");
        return;
    }

    typedef std::pair<int, int> CombinationT;
    std::map<CombinationT, size_t> combinations;
    materials.clear();
    if (subsets)
    {
        subsets->clear();
    }

    for (size_t triangle = 0; triangle < triangles.size(); ++triangle)
    {
        int const polygon = triangles[triangle].polygon;
        int const materialIndex = materialElement->GetIndexArray().GetAt((std::min)(polygon, materialIndexCount - 1));
        int const textureIndex = textureElement ? textureElement->GetIndexArray().GetAt((std::min)(polygon, textureIndexCount - 1)) : -1;

        CombinationT const key(materialIndex, textureIndex);
        if (combinations.find(key) == combinations.end())
        {
            combinations[key] = materials.size();
            FbxSurfaceMaterial *material = (materialIndex >= 0 && materialIndex < node->GetMaterialCount()) ? node->GetMaterial(materialIndex) : 0;
            OutputScene::Material output;
            output.parameters = material;
            output.colorTexture = textureResourceOf(diffuseTexture(textureElement, textureIndex, material));
            output.shader = material ? shaderBaseName(material->GetName()) : "";
            if (material)
            {
                gExport.scene.shaders.insert(output.shader);
            }
            materials.push_back(output);
            if (subsets)
            {
                subsets->push_back(OutputSkinnedMesh::Subset());
            }
        }

        if (subsets)
        {
            OutputSkinnedMesh::Subset &subset = (*subsets)[combinations[key]];
            for (int corner = 0; corner < PolygonSize; ++corner)
            {
                subset.indices.push_back(indices[triangle * PolygonSize + corner]);
            }
        }
    }
}

OutputSkinnedMesh &processMeshResource(FbxNode *node, FbxMesh *mesh, TrianglesT const &triangles)
{
    std::string const resourceName = node->GetName();
    FbxVector4 const pivot = getPivot(node);

    OutputScene::OutputMeshesT::iterator existing = gExport.scene.meshResources.find(resourceName);
    if (existing != gExport.scene.meshResources.end())
    {
        return existing->second;
    }

    OutputSkinnedMesh &result = gExport.scene.meshResources[resourceName];
    for (int axis = 0; axis < 3; ++axis)
    {
        result.pivotOffset[axis] = static_cast<float>(pivot[axis]);
    }
    result.source = resourceName;
    result.name = nodeBaseName(resourceName);

    FbxLayer *layer = (mesh->GetLayerCount() > 0) ? mesh->GetLayer(0) : 0;
    FbxLayerElementNormal const *normals = layer ? layer->GetNormals() : 0;
    FbxLayerElementVertexColor const *colors = layer ? layer->GetVertexColors() : 0;
    FbxLayerElementUV const *uvs = layer ? layer->GetUVs() : 0;
    result.hasVertexColor = colors != 0;

    FbxSkin const *skin = skinOf(*mesh);
    result.indices.assign(triangles.size() * PolygonSize, 0);

    std::map<OutputSkinnedMesh::Vertex, int, VertexLess> uniqueVertices;
    for (size_t triangle = 0; triangle < triangles.size(); ++triangle)
    {
        int const polygon = triangles[triangle].polygon;
        for (int vertexIndex = 0; vertexIndex < PolygonSize; ++vertexIndex)
        {
            int const corner = triangles[triangle].corners[vertexIndex];
            OutputSkinnedMesh::Vertex vertex;
            samplePosition(vertex.pos, *mesh, polygon, corner, pivot);
            sampleNormal(vertex.normal, *mesh, normals, polygon, corner);
            sampleUv(vertex.uvw, *mesh, uvs, polygon, corner);
            sampleColor(vertex.color, *mesh, colors, polygon, corner);
            sampleWeights(vertex.weights, skin, mesh->GetPolygonVertex(polygon, corner));

            std::pair<std::map<OutputSkinnedMesh::Vertex, int, VertexLess>::iterator, bool> const inserted =
                uniqueVertices.insert(std::make_pair(vertex, static_cast<int>(uniqueVertices.size())));
            result.indices[triangle * PolygonSize + vertexIndex] = processIndex(inserted.first->second);
        }
    }
    result.vertices.resize(uniqueVertices.size());
    for (std::map<OutputSkinnedMesh::Vertex, int, VertexLess>::const_iterator it = uniqueVertices.begin(); it != uniqueVertices.end(); ++it)
    {
        result.vertices[it->second] = it->first;
    }

    OutputScene::MaterialsT unused;
    processMaterials(node, mesh, triangles, result.indices, unused, &result.subsets);

    if (skin)
    {
        result.bones.resize(skin->GetClusterCount());
        for (int bone = 0; bone < skin->GetClusterCount(); ++bone)
        {
            FbxCluster const *cluster = skin->GetCluster(bone);
            FbxAMatrix linkMatrix;
            cluster->GetTransformLinkMatrix(linkMatrix);
            result.bones[bone].name = cluster->GetLink()->GetName();
            processMatrix(result.bones[bone].matrix.data, linkMatrix);
        }
    }
    return result;
}

  // vertex layouts of the DX9 player
void blitVertex(OutputSkinnedMesh::Vertex const &vertex, bool hasColor, float *target)
{
    int i = 0;
    target[i++] = vertex.normal[0];
    target[i++] = vertex.normal[1];
    target[i++] = vertex.normal[2];
    if (hasColor)
    {
        reinterpret_cast<DWORD *>(target)[i++] = vertex.color;
    }
    target[i++] = vertex.uvw[0];
    target[i++] = vertex.uvw[1];
}

size_t weightsPerVertex(OutputSkinnedMesh const &mesh)
{
    size_t count = 0;
    for (size_t q = 0; q < mesh.vertices.size(); ++q)
    {
        count = (std::max)(count, mesh.vertices[q].weights.size());
    }
    return count;
}

std::pair<OutputSkinnedMesh::Vertex::BoneIndexT, float> boneWeight(OutputSkinnedMesh const &mesh, size_t vertex, size_t weight)
{
    if (weight < mesh.vertices[vertex].weights.size())
    {
        return mesh.vertices[vertex].weights[weight];
    }
    return std::make_pair<OutputSkinnedMesh::Vertex::BoneIndexT, float>(0, 0.0f);
}

void blitRigid(OutputSkinnedMesh const &mesh, mutalisk::data::dx9_mesh &data)
{
    data.fvfVertexDecl = D3DFVF_XYZ | D3DFVF_NORMAL | (mesh.hasVertexColor ? D3DFVF_DIFFUSE : 0) | D3DFVF_TEX1 | D3DFVF_TEXCOORDSIZE2(0);
    data.vertexStride = D3DXGetFVFVertexSize(data.fvfVertexDecl);
    data.skinInfo = 0;
    data.vertexCount = static_cast<unsigned>(mesh.vertices.size());
    data.vertexDataSize = data.vertexCount * data.vertexStride;
    data.vertexData = new byte[data.vertexDataSize];
    for (size_t q = 0; q < data.vertexCount; ++q)
    {
        float *target = reinterpret_cast<float *>(data.vertexData + q * data.vertexStride);
        for (int axis = 0; axis < 3; ++axis)
        {
            target[axis] = mesh.vertices[q].pos[axis];
        }
        blitVertex(mesh.vertices[q], mesh.hasVertexColor, target + 3);
    }
}

void blitSkinned(OutputSkinnedMesh const &mesh, mutalisk::data::dx9_mesh &data)
{
    size_t const weightCount = weightsPerVertex(mesh);
    int const MaxWeights = 4;
    data.fvfVertexDecl =
        D3DFVF_XYZB5 | D3DFVF_LASTBETA_UBYTE4 | D3DFVF_NORMAL | (mesh.hasVertexColor ? D3DFVF_DIFFUSE : 0) | D3DFVF_TEX1 | D3DFVF_TEXCOORDSIZE2(0);
    data.vertexStride = D3DXGetFVFVertexSize(data.fvfVertexDecl);
    data.vertexCount = static_cast<unsigned>(mesh.vertices.size());
    data.vertexDataSize = data.vertexCount * data.vertexStride;
    data.vertexData = new byte[data.vertexDataSize];

    data.skinInfo = new mutalisk::data::skin_info;
    data.skinInfo->weightsPerVertex = static_cast<unsigned>(weightCount);
    data.skinInfo->bones.resize(mesh.bones.size());
    for (size_t q = 0; q < mesh.bones.size(); ++q)
    {
        memcpy(&data.skinInfo->bones[q].matrix, &mesh.bones[q].matrix, sizeof(mesh.bones[q].matrix));
        data.skinInfo->bones[q].name = mesh.bones[q].name;
    }

    for (size_t q = 0; q < data.vertexCount; ++q)
    {
        float *target = reinterpret_cast<float *>(data.vertexData + q * data.vertexStride);
        int i = 0;
        for (int axis = 0; axis < 3; ++axis)
        {
            target[i++] = mesh.vertices[q].pos[axis];
        }
        for (int weight = 0; weight < MaxWeights; ++weight)
        {
            target[i++] = (weight < static_cast<int>(weightCount)) ? boneWeight(mesh, q, weight).second : 0.0f;
        }

        DWORD boneIndices = 0;
        for (size_t weight = 0; weight < weightCount; ++weight)
        {
            boneIndices |= (0xff & boneWeight(mesh, q, weight).first) << (weight * 8);
        }
        reinterpret_cast<DWORD *>(target)[i++] = boneIndices;

        blitVertex(mesh.vertices[q], mesh.hasVertexColor, target + i);
    }
}

void blitIndices(OutputSkinnedMesh const &mesh, mutalisk::data::base_mesh &data)
{
    data.indexCount = static_cast<unsigned>(mesh.indices.size());
    data.indexSize = sizeof(OutputSkinnedMesh::IndexT);
    data.indexData = new byte[data.indexCount * data.indexSize];
    OutputSkinnedMesh::IndexT *target = reinterpret_cast<OutputSkinnedMesh::IndexT *>(data.indexData);

    data.subsets.resize(mesh.subsets.size());
    if (mesh.subsets.empty())
    {
        std::copy(mesh.indices.begin(), mesh.indices.end(), target);
        return;
    }

    unsigned offset = 0;
    for (size_t q = 0; q < mesh.subsets.size(); ++q)
    {
        std::vector<OutputSkinnedMesh::IndexT> const &indices = mesh.subsets[q].indices;
        std::copy(indices.begin(), indices.end(), target + offset);
        data.subsets[q].offset = offset;
        data.subsets[q].count = static_cast<unsigned>(indices.size());
        offset += static_cast<unsigned>(indices.size());
    }
}

void blit(OutputSkinnedMesh const &mesh, mutalisk::data::dx9_mesh &data)
{
    if (weightsPerVertex(mesh) > 0)
    {
        blitSkinned(mesh, data);
    }
    else
    {
        blitRigid(mesh, data);
    }
    blitIndices(mesh, data);
    data.primitiveType = D3DPT_TRIANGLELIST;
}

D3DXIMAGE_FILEFORMAT imageFormat(std::string const &fileName)
{
    std::string const extension = onlyExtension(fileName);
    char const *const names[] = {"bmp", "jpg", "tga", "png", "dds", "ppm", "dib", "hdr", "pfm"};
    D3DXIMAGE_FILEFORMAT const formats[] = {
        D3DXIFF_BMP, D3DXIFF_JPG, D3DXIFF_TGA, D3DXIFF_PNG, D3DXIFF_DDS, D3DXIFF_PPM, D3DXIFF_DIB, D3DXIFF_HDR, D3DXIFF_PFM};
    for (size_t q = 0; q < _countof(names); ++q)
    {
        if (extension == names[q])
        {
            return formats[q];
        }
    }
    warning("Texture format not recognized, defaulting to DDS");
    return D3DXIFF_DDS;
}
} // namespace

void processMatrix(float *target, FbxAMatrix const &source)
{
    for (int row = 0; row < 4; ++row)
    {
        for (int column = 0; column < 4; ++column)
        {
            target[row * 4 + column] = static_cast<float>(source.Get(row, column));
        }
    }

    for (int axis = 12; axis < 15; ++axis)
    {
        target[axis] *= gExport.settings.globalScale;
    }
}

FbxVector4 getPivot(FbxNode *node)
{
    if (!gExport.settings.enableScalingPivots)
    {
        return FbxVector4(0, 0, 0, 0);
    }

    FbxVector4 const rotationPivot = node->GetRotationPivot(FbxNode::eSourcePivot);
    FbxVector4 const scalingPivot = node->GetScalingPivot(FbxNode::eSourcePivot);
    for (int axis = 0; axis < 3; ++axis)
    {
        if (rotationPivot[axis] != scalingPivot[axis])
        {
            warning("Scaling and rotation pivot must be the same");
        }
    }
    return scalingPivot;
}

OutputTexture *processTextureResource(std::string const &resourceName)
{
    OutputScene::OutputTexturesT::iterator existing = gExport.scene.textureResources.find(resourceName);
    if (existing != gExport.scene.textureResources.end())
    {
        return &existing->second;
    }

    com_ptr<IDirect3DTexture9> texture;
    if (FAILED(D3DXCreateTextureFromFileA(gExport.textureDevice, resourceName.c_str(), &texture)))
    {
        warning("Failed to load texture: " + resourceName);
        return 0;
    }

    OutputTexture &result = gExport.scene.textureResources[resourceName];
    result.source = resourceName;
    result.name = fileName2SceneName(resourceName);
    result.data = texture;
    return &result;
}

void processMesh(FbxNode *node)
{
    FbxMesh *mesh = static_cast<FbxMesh *>(node->GetNodeAttribute());
  // some meshes carry an empty normal layer, which the old FBX SDK filled in on import
    FbxLayerElementNormal const *normals = mesh->GetLayer(0) ? mesh->GetLayer(0)->GetNormals() : 0;
    if (normals && normals->GetDirectArray().GetCount() == 0)
    {
        generateSmoothedNormals(*mesh);
    }

    TrianglesT const triangles = triangulate(*mesh);
    OutputScene::Actor actor;
    actor.mesh = &processMeshResource(node, mesh, triangles);
    processMaterials(node, mesh, triangles, actor.mesh->indices, actor.materials, 0);
    if (actor.mesh->subsets.size() != actor.materials.size())
    {
        warning("Mesh subset count and actor material count doesn't match.");
    }
    processProperties(node, actor.properties);
    actor.node = node;
    applyProperties(actor, actor.properties);
    gExport.scene.actors.push_back(actor);
}

void saveMeshes()
{
    for (OutputScene::OutputMeshesT::const_iterator it = gExport.scene.meshResources.begin(); it != gExport.scene.meshResources.end(); ++it)
    {
        mutalisk::data::dx9_mesh data;
        blit(it->second, data);
        mutant::mutant_writer writer(mutant::writer_factory::createOutput(outputFileName(meshName2FileName(it->second.name))));
        writer << data;
    }
}

void saveTextures()
{
    for (OutputScene::OutputTexturesT::const_iterator it = gExport.scene.textureResources.begin(); it != gExport.scene.textureResources.end(); ++it)
    {
        std::string const fileName = outputFileName(textureName2FileName(it->second.name));
        if (FAILED(D3DXSaveTextureToFileA(fileName.c_str(), imageFormat(fileName), it->second.data, 0)))
        {
            warning("Failed to save texture: " + fileName);
        }
    }
}

} // namespace mutalisk
