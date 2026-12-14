#include "Export.h"

#include <stdio.h>
#include <Modules/mutalisk/mutalisk.h>
#include <Modules/mutalisk/dx9.h>
#include <Modules/mutant/writer.h>
#include <Modules/mutant/io_factory.h>
#include <Modules/effects/Library.h>

using namespace fbxsdk;

namespace mutalisk
{

ExportContext gExport;

void warning(std::string const &message)
{
    printf("WARNING: %s\n", message.c_str());
}

namespace
{
typedef mutalisk::data::shader_fixed Shader;

template <typename Value> Value byName(char const *const *names, Value const *values, size_t count, std::string const &name, Value defaultValue)
{
    for (size_t q = 0; q < count; ++q)
    {
        if (_stricmp(names[q], name.c_str()) == 0)
        {
            return values[q];
        }
    }
    return defaultValue;
}

Shader::FrameBufferOp frameBufferOpByName(std::string const &name)
{
    char const *const names[] = {"Replace", "Add", "Sub", "Lerp", "Mul", "Madd", "Reject"};
    Shader::FrameBufferOp const values[] = {
        Shader::fboReplace, Shader::fboAdd, Shader::fboSub, Shader::fboLerp, Shader::fboMul, Shader::fboMadd, Shader::fboReject};
    return byName(names, values, _countof(names), name, Shader::fboReplace);
}

Shader::ZBufferOp zBufferOpByName(std::string const &name)
{
    char const *const names[] = {"ReadWrite", "ReadOnly", "WriteOnly", "None", "TwoPassReadWrite"};
    Shader::ZBufferOp const values[] = {Shader::zboReadWrite, Shader::zboRead, Shader::zboWrite, Shader::zboNone, Shader::zboTwoPassReadWrite};
    return byName(names, values, _countof(names), name, Shader::zboReadWrite);
}

Shader::TexWrapOp texWrapOpByName(std::string const &name)
{
    char const *const names[] = {"Clamp", "Repeat"};
    Shader::TexWrapOp const values[] = {Shader::twoClamp, Shader::twoRepeat};
    return byName(names, values, _countof(names), name, Shader::twoClamp);
}

void toColor(mutalisk::data::Color &color, FbxDouble3 const &value)
{
    color.r = static_cast<float>(value[0]);
    color.g = static_cast<float>(value[1]);
    color.b = static_cast<float>(value[2]);
    color.a = 1.0f;
}

void readColor(mutalisk::data::Color &color, std::vector<double> const &value)
{
    if (value.size() >= 3)
    {
        color.r = static_cast<float>(value[0]);
        color.g = static_cast<float>(value[1]);
        color.b = static_cast<float>(value[2]);
    }
    if (value.size() >= 4)
    {
        color.a = static_cast<float>(value[3]);
    }
}

unsigned textureIndex(OutputTexture const *texture)
{
    OutputScene::OutputTexturesT const &textures = gExport.scene.textureResources;
    OutputScene::OutputTexturesT::const_iterator found = textures.find(texture ? texture->source : std::string());
    if (found == textures.end())
    {
        return ~0U;
    }
    return static_cast<unsigned>(std::distance(textures.begin(), found)) + mutalisk::effects::nSystemTexture_Count;
}

void blitSurface(Shader &shader, FbxSurfaceMaterial const *material)
{
    shader.specular.r = shader.specular.g = shader.specular.b = 0.0f;
    shader.specular.a = 1.0f;
    if (!material || !material->Is<FbxSurfaceLambert>())
    {
        return;
    }

    FbxSurfaceLambert const *lambert = static_cast<FbxSurfaceLambert const *>(material);
    toColor(shader.ambient, lambert->Ambient.Get());
    toColor(shader.diffuse, lambert->Diffuse.Get());
    toColor(shader.emissive, lambert->Emissive.Get());
    if (material->Is<FbxSurfacePhong>())
    {
        toColor(shader.specular, static_cast<FbxSurfacePhong const *>(material)->Specular.Get());
    }
}

void blitMaterial(mutalisk::data::scene::Actor::Material &target, OutputScene::Material const &source, float transparency)
{
    Shader &shader = target.shaderInput;
    shader.diffuseTexture = (source.systemTextureIndex != ~0U) ? source.systemTextureIndex : textureIndex(source.colorTexture);
    shader.envmapTexture = textureIndex(source.envmapTexture);

    mutalisk::effects::IndexT shaderIndex = mutalisk::effects::getIndexByName(source.shader);
    target.shaderIndex = (shaderIndex == mutalisk::effects::NotFound) ? mutalisk::effects::Default : shaderIndex;

    if (!source.frameBufferOp.empty())
    {
        shader.frameBufferOp = frameBufferOpByName(source.frameBufferOp);
    }
    if (!source.zBufferOp.empty())
    {
        shader.zBufferOp = zBufferOpByName(source.zBufferOp);
    }
    if (!source.xTexWrapOp.empty())
    {
        shader.xTexWrapOp = texWrapOpByName(source.xTexWrapOp);
    }
    if (!source.yTexWrapOp.empty())
    {
        shader.yTexWrapOp = texWrapOpByName(source.yTexWrapOp);
    }
    shader.transparency = transparency;

    blitSurface(shader, source.parameters);
}

void blitLight(mutalisk::data::scene::Light &target, FbxLight *light, unsigned id)
{
    FbxNode *node = light->GetNode();
    target = mutalisk::data::scene::Light();
    target.id = id;
    target.nodeName = node->GetName();
    target.active = true;
    processMatrix(target.worldMatrix.data, defaultGlobalTransform(node));

    OutputScene::Properties properties;
    processProperties(node, properties);

    switch (light->LightType.Get())
    {
    case FbxLight::eDirectional:
        target.type = mutalisk::data::scene::Light::Directional;
        break;
    case FbxLight::ePoint:
        target.type = mutalisk::data::scene::Light::Point;
        break;
    case FbxLight::eSpot:
        target.type = mutalisk::data::scene::Light::Spot;
        break;
    default:
        break;
    }

    if (properties.hasString("typeExt") && properties.strings["typeExt"] == "DirectionalExt")
    {
        if (!properties.hasVector("backColor") || properties.vectors["backColor"].size() < 3)
        {
            warning("DirectionalExt light type misses a 'Back Color' property of 3 or 4 values");
        }
        if (!properties.hasVector("equatorColor") || properties.vectors["equatorColor"].size() < 3)
        {
            warning("DirectionalExt light type misses an 'Equator Color' property of 3 or 4 values");
        }
        target.type = mutalisk::data::scene::Light::DirectionalExt;
        readColor(target.ambient, properties.vectors["equatorColor"]);
        readColor(target.diffuseAux0, properties.vectors["backColor"]);
    }
    else if (!properties.hasString("typeExt"))
    {
        target.ambient.r = target.ambient.g = target.ambient.b = 0.0f;
        target.ambient.a = 1.0f;
    }

    FbxDouble3 const color = light->Color.Get();
    float const intensity = static_cast<float>(light->Intensity.Get()) * 0.01f;
    target.diffuse.r = static_cast<float>(color[0]) * intensity;
    target.diffuse.g = static_cast<float>(color[1]) * intensity;
    target.diffuse.b = static_cast<float>(color[2]) * intensity;
    target.diffuse.a = intensity;
    if (properties.hasVector("diffuseColor"))
    {
        readColor(target.diffuse, properties.vectors["diffuseColor"]);
    }
    target.specular = target.diffuse;
    target.diffuseAux1.r = target.diffuseAux1.g = target.diffuseAux1.b = 0.0f;
    target.diffuseAux1.a = 1.0f;

    // TODO: export the FBX decay type, until then lights do not fall off with distance
    target.attenuation[0] = 1.0f;
    target.attenuation[1] = target.attenuation[2] = 0.0f;

    target.phi = static_cast<float>(light->OuterAngle.Get()) * (D3DX_PI / 180.0f);
    target.theta = 0.0f;
}

void blitCamera(mutalisk::data::scene::Camera &target, FbxCamera *camera, unsigned id)
{
    FbxNode *node = camera->GetNode();
    target.id = id;
    target.nodeName = node->GetName();
    target.active = true;
    processMatrix(target.worldMatrix.data, defaultGlobalTransform(node));

    // the PSP screen
    double const aspect = 480.0 / 272.0;
    double fovy = 30.0f;
    switch (camera->GetApertureMode())
    {
    case FbxCamera::eHorizontal:
        fovy = camera->FieldOfView.Get() / aspect;
        break;
    case FbxCamera::eVertical:
        fovy = camera->FieldOfView.Get();
        break;
    case FbxCamera::eHorizAndVert:
    case FbxCamera::eFocalLength:
        fovy = camera->ComputeFieldOfView(camera->FocalLength.Get()) / aspect;
        break;
    }
    target.fov = static_cast<float>(fovy);
    target.aspect = static_cast<float>(aspect);
    toColor(target.background, camera->BackgroundColor.Get());
}

void blitActor(mutalisk::data::scene::Actor &target, OutputScene::Actor const &actor, unsigned id)
{
    OutputScene::OutputMeshesT const &meshes = gExport.scene.meshResources;
    target.id = id;
    target.nodeName = actor.node->GetName();
    target.active = actor.active != 0;
    processMatrix(target.worldMatrix.data, defaultGlobalTransform(actor.node));
    target.meshIndex = static_cast<unsigned>(std::distance(meshes.begin(), meshes.find(actor.mesh->source)));
    target.slice = actor.slice;

    target.materials.resize(actor.materials.size());
    for (size_t q = 0; q < actor.materials.size(); ++q)
    {
        blitMaterial(target.materials[q], actor.materials[q], actor.transparency);
    }
}

void blit(OutputScene const &scene, mutalisk::data::scene &data)
{
    size_t q = 0;
    data.meshIds.resize(scene.meshResources.size());
    for (OutputScene::OutputMeshesT::const_iterator it = scene.meshResources.begin(); it != scene.meshResources.end(); ++it)
    {
        data.meshIds[q++] = meshName2FileName(it->second.name);
    }

    data.textureIds.resize(scene.textureResources.size() + mutalisk::effects::nSystemTexture_Count);
    for (q = 0; q < mutalisk::effects::nSystemTexture_Count; ++q)
    {
        data.textureIds[q] = "sys_texture";
    }
    for (OutputScene::OutputTexturesT::const_iterator it = scene.textureResources.begin(); it != scene.textureResources.end(); ++it)
    {
        data.textureIds[q++] = textureName2FileName(it->second.name);
    }
    data.shaderLibraryVersion = mutalisk::effects::version();

    data.lights.resize(scene.lights.size());
    for (q = 0; q < scene.lights.size(); ++q)
    {
        blitLight(data.lights[q], scene.lights[q], static_cast<unsigned>(q));
    }

    data.cameras.resize(scene.cameras.size());
    data.defaultCameraIndex = scene.cameras.empty() ? ~0U : 0;
    for (q = 0; q < scene.cameras.size(); ++q)
    {
        blitCamera(data.cameras[q], scene.cameras[q], static_cast<unsigned>(q));
    }

    data.actors.resize(scene.actors.size());
    for (q = 0; q < scene.actors.size(); ++q)
    {
        blitActor(data.actors[q], scene.actors[q], static_cast<unsigned>(q));
    }

    data.animCharId = sceneName2AnimFileName(scene.name);
    mutant::anim_character_set &animations = const_cast<mutant::anim_character_set &>(scene.animResource);
    data.defaultClipIndex = (animations.charPair(0).second && animations.charPair(0).second->size() > 0) ? 0 : ~0U;
}
} // namespace

void beginScene(std::string const &sceneFileName)
{
    readSceneSettings(sceneFileName);
    gExport.scene.source = sceneFileName;
    gExport.scene.name = fileName2SceneName(sceneFileName);
    gExport.scene.animResource.insertCharacter("scene", std::auto_ptr<mutant::anim_character>(new mutant::anim_character()));
}

void processNodeContent(FbxNode *node)
{
    FbxNodeAttribute *attribute = node->GetNodeAttribute();
    if (attribute)
    {
        switch (attribute->GetAttributeType())
        {
        case FbxNodeAttribute::eMesh:
            processMesh(node);
            break;
        case FbxNodeAttribute::eCamera:
            gExport.scene.cameras.push_back(static_cast<FbxCamera *>(attribute));
            break;
        case FbxNodeAttribute::eLight:
            gExport.scene.lights.push_back(static_cast<FbxLight *>(attribute));
            break;
        default:
            break;
        }
    }
    for (int child = 0; child < node->GetChildCount(); ++child)
    {
        processNodeContent(node->GetChild(child));
    }
}

void saveScene()
{
    mutalisk::data::scene data;
    blit(gExport.scene, data);
    {
        mutant::mutant_writer writer(mutant::writer_factory::createOutput(outputFileName(sceneName2FileName(gExport.scene.name))));
        writer << data;
    }
    saveMeshes();
    saveTextures();

    mutant::mutant_writer writer(mutant::writer_factory::createOutput(outputFileName(sceneName2AnimFileName(gExport.scene.name))));
    writer.write(gExport.scene.animResource);
}

} // namespace mutalisk
