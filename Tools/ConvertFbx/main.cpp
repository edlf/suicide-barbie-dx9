// Rewrites an FBX scene as binary FBX 7.4 (FBX 2014), the oldest version Blender imports.
// The scene goes through the FBX SDK unchanged: no axis, unit or animation conversion, media stays external.
//
// usage: ConvertFbx <source.fbx> <target.fbx>

#include <fbxsdk.h>

#include <stdexcept>
#include <stdio.h>
#include <string>

using namespace fbxsdk;

namespace
{
char const *const TARGET_VERSION = FBX_2014_00_COMPATIBLE;

FbxScene *loadScene(FbxManager *manager, std::string const &fileName)
{
    FbxImporter *importer = FbxImporter::Create(manager, "");
    if (!importer->Initialize(fileName.c_str(), -1, manager->GetIOSettings()))
    {
        throw std::runtime_error("cannot open " + fileName + ": " + importer->GetStatus().GetErrorString());
    }

    FbxScene *scene = FbxScene::Create(manager, "");
    bool const imported = importer->Import(scene);
    std::string const error = importer->GetStatus().GetErrorString();
    importer->Destroy();
    if (!imported)
    {
        throw std::runtime_error("cannot import " + fileName + ": " + error);
    }
    return scene;
}

int binaryFbxWriter(FbxManager *manager)
{
    int const writer = manager->GetIOPluginRegistry()->FindWriterIDByDescription("FBX binary (*.fbx)");
    if (writer < 0)
    {
        throw std::runtime_error("the FBX SDK has no binary FBX writer");
    }
    return writer;
}

void saveScene(FbxManager *manager, FbxScene *scene, std::string const &fileName)
{
    manager->GetIOSettings()->SetBoolProp(EXP_FBX_EMBEDDED, false);

    FbxExporter *exporter = FbxExporter::Create(manager, "");
    if (!exporter->Initialize(fileName.c_str(), binaryFbxWriter(manager), manager->GetIOSettings()))
    {
        throw std::runtime_error("cannot create " + fileName + ": " + exporter->GetStatus().GetErrorString());
    }
    if (!exporter->SetFileExportVersion(TARGET_VERSION, FbxSceneRenamer::eNone))
    {
        throw std::runtime_error(std::string("the FBX SDK cannot write ") + TARGET_VERSION);
    }

    bool const exported = exporter->Export(scene);
    std::string const error = exporter->GetStatus().GetErrorString();
    exporter->Destroy();
    if (!exported)
    {
        throw std::runtime_error("cannot write " + fileName + ": " + error);
    }
}

void convertScene(std::string const &sourceFileName, std::string const &targetFileName)
{
    FbxManager *manager = FbxManager::Create();
    manager->SetIOSettings(FbxIOSettings::Create(manager, IOSROOT));
    try
    {
        saveScene(manager, loadScene(manager, sourceFileName), targetFileName);
    }
    catch (...)
    {
        manager->Destroy();
        throw;
    }
    manager->Destroy();
    printf("Converted %s to %s (%s)\n", sourceFileName.c_str(), targetFileName.c_str(), TARGET_VERSION);
}
} // namespace

int main(int argumentCount, char *arguments[])
{
    if (argumentCount != 3)
    {
        fprintf(stderr, "usage: ConvertFbx <source.fbx> <target.fbx>\n");
        return 2;
    }
    try
    {
        convertScene(arguments[1], arguments[2]);
    }
    catch (std::exception const &error)
    {
        fprintf(stderr, "ConvertFbx: %s\n", error.what());
        return 1;
    }
    return 0;
}
