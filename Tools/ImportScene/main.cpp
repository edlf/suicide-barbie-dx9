// Exports an FBX scene and its .props file to the DX9 data of the demo (.msk, .msh, .man, .png),
// written to the dx9 folder under the current directory.
//
// usage: ImportScene dx9 <scene.fbx>

#include "Export.h"

#include <stdexcept>
#include <stdio.h>

using namespace fbxsdk;

namespace
{
  // a reference device without hardware, D3DX needs a device to convert textures
IDirect3DDevice9 *createTextureDevice()
{
    com_ptr<IDirect3D9> direct3D;
    direct3D = Direct3DCreate9(D3D_SDK_VERSION);
    if (!direct3D)
    {
        return 0;
    }

    D3DDISPLAYMODE mode;
    direct3D->GetAdapterDisplayMode(0, &mode);

    D3DPRESENT_PARAMETERS parameters;
    ZeroMemory(&parameters, sizeof(parameters));
    parameters.BackBufferWidth = 1;
    parameters.BackBufferHeight = 1;
    parameters.BackBufferFormat = mode.Format;
    parameters.BackBufferCount = 1;
    parameters.SwapEffect = D3DSWAPEFFECT_COPY;
    parameters.Windowed = TRUE;

    IDirect3DDevice9 *device = 0;
    if (FAILED(direct3D->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_NULLREF, GetDesktopWindow(), D3DCREATE_HARDWARE_VERTEXPROCESSING, &parameters, &device)))
    {
        return 0;
    }
    return device;
}

FbxScene *loadScene(FbxManager *manager, char const *fileName)
{
    FbxImporter *importer = FbxImporter::Create(manager, "");
    if (!importer->Initialize(fileName, -1, manager->GetIOSettings()))
    {
        throw std::runtime_error(std::string("cannot open ") + fileName + ": " + importer->GetStatus().GetErrorString());
    }

    FbxScene *scene = FbxScene::Create(manager, "");
    bool const imported = importer->Import(scene);
    std::string const error = importer->GetStatus().GetErrorString();
    importer->Destroy();
    if (!imported)
    {
        throw std::runtime_error(std::string("cannot import ") + fileName + ": " + error);
    }
    return scene;
}

void printSummary()
{
    mutalisk::OutputScene const &scene = mutalisk::gExport.scene;
    printf("Exported %s: %u actors, %u meshes, %u textures, %u cameras, %u lights, %u animation clips\n",
           scene.name.c_str(),
           unsigned(scene.actors.size()),
           unsigned(scene.meshResources.size()),
           unsigned(scene.textureResources.size()),
           unsigned(scene.cameras.size()),
           unsigned(scene.lights.size()),
           unsigned(const_cast<mutant::anim_character_set &>(scene.animResource)["scene"].size()));
}

void exportScene(char const *fileName)
{
    mutalisk::ExportContext &context = mutalisk::gExport;
    context.fbxManager = FbxManager::Create();
    context.fbxManager->SetIOSettings(FbxIOSettings::Create(context.fbxManager, IOSROOT));
    context.textureDevice = createTextureDevice();
    if (!context.textureDevice)
    {
        throw std::runtime_error("cannot create a Direct3D 9 reference device for the textures");
    }

    printf("Platform: dx9\nFile: %s\n", fileName);
    context.fbxScene = loadScene(context.fbxManager, fileName);
    mutalisk::makeNodeNamesUnique(context.fbxScene);
    mutalisk::beginScene(fileName);
    mutalisk::processHierarchy(context.fbxScene);
    mutalisk::processNodeContent(context.fbxScene->GetRootNode());
    mutalisk::processAnimation(context.fbxScene);

    CreateDirectoryA("dx9", NULL);
    mutalisk::saveScene();
    printSummary();
    context.fbxManager->Destroy();
}
} // namespace

int main(int argumentCount, char *arguments[])
{
    if (argumentCount != 3 || std::string(arguments[1]) != "dx9")
    {
        fprintf(stderr, "usage: ImportScene dx9 <scene.fbx>\n");
        return 2;
    }
    try
    {
        exportScene(arguments[2]);
    }
    catch (std::exception const &error)
    {
        fprintf(stderr, "ImportScene: %s\n", error.what());
        return 1;
    }
    return 0;
}
