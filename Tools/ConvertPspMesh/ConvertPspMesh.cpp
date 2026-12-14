// Converts a mesh of the PSP release (a .msh of its psp folders) into the DX9 mesh format of the player.
// The final FBX files of some scenes had polygons removed for speed after the first release candidate; the demo uses
// the more complete meshes of that candidate, kept next to those scenes and converted by their export scripts.
//
// usage: ConvertPspMesh <PSP .msh> <output .msh>
// Only rigid triangle lists with texture coordinates, normals, positions and optionally colours are supported.

#include <Modules/mutalisk/dx9Mesh.h>
#include <Modules/mutant/io_factory.h>
#include <Modules/mutant/reader.h>
#include <Modules/mutant/writer.h>

#include <iostream>
#include <stdexcept>
#include <stdint.h>
#include <string.h>
#include <string>

namespace
{
typedef mutalisk::data::dx9_mesh Dx9Mesh;

uint32_t const PspMeshVersion = 0x0103;
uint32_t const PspTriangles = 3;
  // the vertex declaration bits of the PSP's graphics library (sceGu)
uint32_t const PspTexture32 = 0x003;
uint32_t const PspColor8888 = 0x01c;
uint32_t const PspNormal32 = 0x060;
uint32_t const PspVertex32 = 0x180;
uint32_t const PspRigidLayout = PspTexture32 | PspNormal32 | PspVertex32;

struct PspLayout
{
    bool hasColor;
    uint32_t primitiveType;
};

  // reads the PSP mesh into the base of the output mesh, leaving the vertices in the PSP layout
PspLayout readPspMesh(std::string const &path, Dx9Mesh &mesh)
{
    mutant::mutant_reader reader(mutant::reader_factory::createInput(path));
    reader.enableLog(false);
    if (reader.readDword() != PspMeshVersion)
    {
        throw std::runtime_error(path + " is not a mesh of the PSP release");
    }
    reader >> mesh.base();

    uint32_t const vertexDecl = reader.readDword();
    PspLayout layout;
    layout.primitiveType = reader.readDword();
    layout.hasColor = (vertexDecl & PspColor8888) == PspColor8888;
    if (reader.readBool())
    {
        throw std::runtime_error(path + " is skinned, which is not supported");
    }
    if ((vertexDecl & ~PspColor8888) != PspRigidLayout || layout.primitiveType != PspTriangles)
    {
        throw std::runtime_error(path + " has a vertex layout or primitive type that is not supported");
    }
    return layout;
}

  // the PSP stores colours as ABGR, Direct3D as ARGB
uint32_t swapRedAndBlue(uint32_t color)
{
    return (color & 0xff00ff00) | ((color & 0x00ff0000) >> 16) | ((color & 0x000000ff) << 16);
}

  // PSP: texture coordinates, colour, normal, position; Direct3D: position, normal, colour, texture coordinates
void reorderVertex(unsigned char const *source, unsigned char *target, bool hasColor)
{
    size_t const uv = 0;
    size_t const color = uv + 2 * sizeof(float);
    size_t const normal = color + (hasColor ? sizeof(uint32_t) : 0);
    size_t const position = normal + 3 * sizeof(float);

    memcpy(target, source + position, 3 * sizeof(float));
    target += 3 * sizeof(float);
    memcpy(target, source + normal, 3 * sizeof(float));
    target += 3 * sizeof(float);
    if (hasColor)
    {
        uint32_t abgr;
        memcpy(&abgr, source + color, sizeof(abgr));
        uint32_t const argb = swapRedAndBlue(abgr);
        memcpy(target, &argb, sizeof(argb));
        target += sizeof(argb);
    }
    memcpy(target, source + uv, 2 * sizeof(float));
}

void convertVertices(Dx9Mesh &mesh, PspLayout const &layout)
{
    unsigned const stride = static_cast<unsigned>(8 * sizeof(float) + (layout.hasColor ? sizeof(uint32_t) : 0));
    if (mesh.vertexStride != stride)
    {
        throw std::runtime_error("the vertex size does not match the vertex layout");
    }

    unsigned char *const vertices = new unsigned char[mesh.vertexDataSize];
    for (unsigned vertex = 0; vertex < mesh.vertexCount; ++vertex)
    {
        reorderVertex(mesh.vertexData + vertex * stride, vertices + vertex * stride, layout.hasColor);
    }
    delete[] mesh.vertexData;
    mesh.vertexData = vertices;

    mesh.fvfVertexDecl = D3DFVF_XYZ | D3DFVF_NORMAL | (layout.hasColor ? D3DFVF_DIFFUSE : 0) | D3DFVF_TEX1 | D3DFVF_TEXCOORDSIZE2(0);
    mesh.primitiveType = D3DPT_TRIANGLELIST;
    mesh.skinInfo = 0;
}

void convert(std::string const &inputPath, std::string const &outputPath)
{
    Dx9Mesh mesh;
    PspLayout const layout = readPspMesh(inputPath, mesh);
    convertVertices(mesh, layout);
    mutant::mutant_writer writer(mutant::writer_factory::createOutput(outputPath));
    writer << mesh;
    std::cout << inputPath << " -> " << outputPath << ": " << mesh.vertexCount << " vertices, " << mesh.indexCount / 3 << " triangles" << std::endl;
}
} // namespace

int main(int argumentCount, char *arguments[])
{
    if (argumentCount != 3)
    {
        std::cerr << "usage: ConvertPspMesh <PSP .msh> <output .msh>" << std::endl;
        return 2;
    }
    try
    {
        convert(arguments[1], arguments[2]);
    }
    catch (std::exception const &error)
    {
        std::cerr << "ConvertPspMesh: " << error.what() << std::endl;
        return 1;
    }
    return 0;
}
