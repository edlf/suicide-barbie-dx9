#include "Export.h"

#include <numeric>

using namespace fbxsdk;

namespace mutalisk
{

namespace
{
struct Corner
{
    int polygon;
    int position;
};

  // area weighted, the length of the Newell normal is twice the area of the polygon
FbxVector4 polygonNormal(FbxMesh const &mesh, int polygon)
{
    FbxVector4 const *points = mesh.GetControlPoints();
    FbxVector4 normal(0, 0, 0, 0);
    int const size = mesh.GetPolygonSize(polygon);
    for (int corner = 0; corner < size; ++corner)
    {
        FbxVector4 const &current = points[mesh.GetPolygonVertex(polygon, corner)];
        FbxVector4 const &next = points[mesh.GetPolygonVertex(polygon, (corner + 1) % size)];
        normal[0] += (current[1] - next[1]) * (current[2] + next[2]);
        normal[1] += (current[2] - next[2]) * (current[0] + next[0]);
        normal[2] += (current[0] - next[0]) * (current[1] + next[1]);
    }
    return normal;
}

class EdgeSmoothing
{
  public:
    explicit EdgeSmoothing(FbxMesh &mesh) : mesh(mesh), smoothing(0)
    {
        FbxLayerElementSmoothing const *element = mesh.GetLayer(0) ? mesh.GetLayer(0)->GetSmoothing() : 0;
        if (element && element->GetMappingMode() == FbxLayerElement::eByEdge && element->GetReferenceMode() == FbxLayerElement::eDirect)
        {
            smoothing = element;
        }
    }

    int edgeIndex(int polygon, int position) const
    {
        return mesh.GetMeshEdgeIndexForPolygon(polygon, position);
    }

    bool isSmooth(int edge) const
    {
        return !smoothing || edge < 0 || edge >= smoothing->GetDirectArray().GetCount() || smoothing->GetDirectArray().GetAt(edge) != 0;
    }

  private:
    FbxMesh &mesh;
    FbxLayerElementSmoothing const *smoothing;
};

int findRoot(std::vector<int> &parents, int corner)
{
    while (parents[corner] != corner)
    {
        corner = parents[corner] = parents[parents[corner]];
    }
    return corner;
}

  // the corners around one control point share a normal where their polygons meet along a smooth edge
std::vector<int> smoothingGroups(FbxMesh &mesh, EdgeSmoothing const &smoothing, std::vector<Corner> const &corners)
{
    std::vector<int> parents(corners.size());
    std::iota(parents.begin(), parents.end(), 0);
    std::map<int, size_t> cornerByEdge;
    for (size_t corner = 0; corner < corners.size(); ++corner)
    {
        int const size = mesh.GetPolygonSize(corners[corner].polygon);
        int const outgoing = smoothing.edgeIndex(corners[corner].polygon, corners[corner].position);
        int const incoming = smoothing.edgeIndex(corners[corner].polygon, (corners[corner].position + size - 1) % size);
        int const edges[] = {outgoing, incoming};
        for (int edge : edges)
        {
            if (!smoothing.isSmooth(edge))
            {
                continue;
            }
            std::pair<std::map<int, size_t>::iterator, bool> const inserted = cornerByEdge.insert(std::make_pair(edge, corner));
            if (!inserted.second)
            {
                parents[findRoot(parents, static_cast<int>(corner))] = findRoot(parents, static_cast<int>(inserted.first->second));
            }
        }
    }
    for (size_t corner = 0; corner < corners.size(); ++corner)
    {
        parents[corner] = findRoot(parents, static_cast<int>(corner));
    }
    return parents;
}
} // namespace

void generateSmoothedNormals(FbxMesh &mesh)
{
    std::vector<FbxVector4> polygonNormals(mesh.GetPolygonCount());
    std::vector<std::vector<Corner>> cornersByPoint(mesh.GetControlPointsCount());
    for (int polygon = 0; polygon < mesh.GetPolygonCount(); ++polygon)
    {
        polygonNormals[polygon] = polygonNormal(mesh, polygon);
        polygonNormals[polygon].Normalize();
        for (int position = 0; position < mesh.GetPolygonSize(polygon); ++position)
        {
            Corner const corner = {polygon, position};
            cornersByPoint[mesh.GetPolygonVertex(polygon, position)].push_back(corner);
        }
    }

    mesh.BeginGetMeshEdgeIndexForPolygon();
    EdgeSmoothing const smoothing(mesh);
    std::vector<FbxVector4> normals(mesh.GetPolygonVertexCount(), FbxVector4(0, 1, 0, 0));
    for (size_t point = 0; point < cornersByPoint.size(); ++point)
    {
        std::vector<Corner> const &corners = cornersByPoint[point];
        std::vector<int> const groups = smoothingGroups(mesh, smoothing, corners);
        std::map<int, FbxVector4> groupNormals;
        for (size_t corner = 0; corner < corners.size(); ++corner)
        {
            groupNormals[groups[corner]] += polygonNormals[corners[corner].polygon];
        }
        for (size_t corner = 0; corner < corners.size(); ++corner)
        {
            FbxVector4 normal = groupNormals[groups[corner]];
            normal.Normalize();
            normals[mesh.GetPolygonVertexIndex(corners[corner].polygon) + corners[corner].position] = normal;
        }
    }
    mesh.EndGetMeshEdgeIndexForPolygon();

    FbxLayerElementNormal *element = mesh.GetLayer(0)->GetNormals();
    element->SetMappingMode(FbxLayerElement::eByPolygonVertex);
    element->SetReferenceMode(FbxLayerElement::eDirect);
    element->GetDirectArray().Clear();
    for (size_t q = 0; q < normals.size(); ++q)
    {
        element->GetDirectArray().Add(normals[q]);
    }
}

} // namespace mutalisk
