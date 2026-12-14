#ifndef IMPORT_SCENE_EXPORT_H_
#define IMPORT_SCENE_EXPORT_H_

// The scene exporter of the PSP release (Tools/TransformMesh2/mutalisk/mutaliskExport.h of the
// original repository) ported to the current FBX SDK. It writes the DX9 data only.

#include <fbxsdk.h>
#include <d3d9.h>
#include <d3dx9.h>

#include <list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <Modules/mutalisk/com_ptr.h>
#include <Modules/mutant/mutant.h>
#include <Modules/lua/Properties.h>

namespace mutalisk
{
float const WEIGHT_EPSILON = 1e-4f;
double const ANIM_SAMPLING_FREQ = 1.0f / 30.0;

void warning(std::string const &message);

struct BaseSkinnedMesh
{
    struct Vec3
    {
        Vec3()
        {
            std::fill_n(data, 3, 0.0f);
        }
        float const &operator[](size_t i) const
        {
            return data[i];
        }
        float &operator[](size_t i)
        {
            return data[i];
        }
        float data[3];
    };
    struct Mat16
    {
        Mat16()
        {
            std::fill_n(data, 16, 0.0f);
        }
        float data[16];
    };
    struct Bone
    {
        Mat16 matrix;
        std::string name;
    };
    struct Vertex
    {
        typedef unsigned short BoneIndexT;
        typedef std::vector<std::pair<BoneIndexT, float>> WeightsT;
        typedef DWORD ColorT;

        Vec3 pos;
        Vec3 normal;
        Vec3 uvw;
        ColorT color;

      // Warning: must stay the last member, vertices are compared bytewise up to it
        WeightsT weights;
    };
    typedef unsigned short IndexT;
    struct Subset
    {
        std::vector<IndexT> indices;
    };
    typedef std::vector<Subset> SubsetsT;

    std::vector<Vertex> vertices;
    std::vector<IndexT> indices;
    std::vector<Subset> subsets;
    std::vector<Bone> bones;
    bool hasVertexColor;
};

struct OutputSkinnedMesh : public BaseSkinnedMesh
{
    std::string source;
    std::string name;
    Vec3 pivotOffset;

    OutputSkinnedMesh()
    {
        hasVertexColor = false;
    }
};

struct OutputTexture
{
    std::string source;
    std::string name;
    com_ptr<IDirect3DTexture9> data;
};

struct OutputScene
{
    struct Material
    {
        OutputTexture *colorTexture;
        OutputTexture *envmapTexture;
        unsigned systemTextureIndex;
        fbxsdk::FbxSurfaceMaterial *parameters;
        std::string shader;
        std::string frameBufferOp;
        std::string zBufferOp;
        std::string xTexWrapOp;
        std::string yTexWrapOp;

        Material() : colorTexture(0), envmapTexture(0), systemTextureIndex(~0U), parameters(0)
        {
        }
    };
    typedef std::vector<Material> MaterialsT;

    struct Properties
    {
        struct CaseInsensitiveLess
        {
            bool operator()(std::string const &left, std::string const &right) const;
        };

        typedef std::map<std::string, std::string, CaseInsensitiveLess> StringPropertyMapT;
        typedef std::map<std::string, std::vector<double>, CaseInsensitiveLess> VectorPropertyMapT;
        typedef std::map<std::string, std::vector<fbxsdk::FbxAnimCurve *>, CaseInsensitiveLess> CurvePropertyMapT;

        bool hasString(std::string const &byName) const
        {
            return strings.find(byName) != strings.end();
        }
        bool hasVector(std::string const &byName) const
        {
            return vectors.find(byName) != vectors.end();
        }

        StringPropertyMapT strings;
        VectorPropertyMapT vectors;
        CurvePropertyMapT curves;
    };

    struct Actor
    {
        Actor() : mesh(0), transparency(0), node(0), active(true), slice(0)
        {
        }
        OutputSkinnedMesh *mesh;
        MaterialsT materials;
        float transparency;
        Properties properties;
        fbxsdk::FbxNode *node;
        unsigned active;
        unsigned slice;
    };

    typedef std::map<std::string, OutputSkinnedMesh> OutputMeshesT;
    typedef std::map<std::string, OutputTexture> OutputTexturesT;
    typedef std::vector<fbxsdk::FbxCamera *> CamerasT;
    typedef std::vector<fbxsdk::FbxLight *> LightsT;
    typedef std::vector<Actor> ActorsT;

    std::string source;
    std::string name;

    mutant::anim_character_set animResource;
    OutputMeshesT meshResources;
    OutputTexturesT textureResources;
    std::set<std::string> shaders;
    CamerasT cameras;
    LightsT lights;
    ActorsT actors;
};

  // settings of the scene, read from the RootNode entry of its .props file
struct SceneSettings
{
    float globalScale;
    bool enableScalingPivots;
    bool enableAnimatedProperties;
    bool enableVisibilityFlag;

    SceneSettings() : globalScale(0.01f), enableScalingPivots(true), enableAnimatedProperties(true), enableVisibilityFlag(false)
    {
    }
};

struct ExportContext
{
    OutputScene scene;
    mutalisk::lua::PropertiesByNameT luaProperties;
    SceneSettings settings;
    fbxsdk::FbxManager *fbxManager;
    fbxsdk::FbxScene *fbxScene;
    com_ptr<IDirect3DDevice9> textureDevice;
    // knot data refers to these vectors, a list keeps their addresses stable
    std::list<std::pair<std::vector<float>, std::vector<float>>> curveStorage;

    ExportContext() : fbxManager(0), fbxScene(0)
    {
    }
};
extern ExportContext gExport;

  // ExportNames.cpp
  // the animation addresses nodes by name, so repeated names get the suffix the old FBX SDK gave them on import
void makeNodeNamesUnique(fbxsdk::FbxScene *scene);
std::string nodeBaseName(std::string const &nodeName);
std::string shaderBaseName(std::string const &shaderName);
std::string withoutPath(std::string fileName);
std::string withoutExtension(std::string const &fileName);
std::string onlyExtension(std::string const &fileName);
std::string fileName2SceneName(std::string const &fileName);
std::string meshName2FileName(std::string nodeName);
std::string textureName2FileName(std::string const &textureName);
std::string sceneName2FileName(std::string const &sceneName);
std::string sceneName2AnimFileName(std::string const &sceneName);
std::string outputFileName(std::string const &fileName);

  // ExportProperties.cpp
void processProperties(fbxsdk::FbxNode *node, OutputScene::Properties &properties);
void processLuaProperties(mutalisk::lua::Properties const &source, OutputScene::Properties &target);
void processAnimatedProperties(fbxsdk::FbxNode *node, fbxsdk::FbxAnimLayer *layer, OutputScene::Properties &properties);
void applyProperties(OutputScene::Actor &actor, OutputScene::Properties &properties);
void readSceneSettings(std::string const &sceneFileName);

  // ExportNormals.cpp
  // fills the normal layer from the polygons, keeping the hard edges of the edge smoothing
void generateSmoothedNormals(fbxsdk::FbxMesh &mesh);

  // ExportMeshes.cpp
void processMesh(fbxsdk::FbxNode *node);
OutputTexture *processTextureResource(std::string const &resourceName);
void processMatrix(float *target, fbxsdk::FbxAMatrix const &source);
fbxsdk::FbxVector4 getPivot(fbxsdk::FbxNode *node);
void saveMeshes();
void saveTextures();

  // ExportAnimation.cpp
void processHierarchy(fbxsdk::FbxScene *scene);
void processAnimation(fbxsdk::FbxScene *scene);
  // the transform without animation, which the original exporter called the default take
fbxsdk::FbxAMatrix defaultGlobalTransform(fbxsdk::FbxNode *node);

  // ExportScene.cpp
void beginScene(std::string const &sceneFileName);
void processNodeContent(fbxsdk::FbxNode *node);
void saveScene();
} // namespace mutalisk

#endif // IMPORT_SCENE_EXPORT_H_
