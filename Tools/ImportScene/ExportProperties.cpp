#include "Export.h"

#include <ctype.h>
#include <Modules/lua/LuaPlayer.h>
#include <Modules/effects/Library.h>

using namespace fbxsdk;

namespace mutalisk
{

bool OutputScene::Properties::CaseInsensitiveLess::operator()(std::string const &left, std::string const &right) const
{
    return _stricmp(left.c_str(), right.c_str()) < 0;
}

namespace
{
  // the FBX 6 files name their user properties by label
std::string propertyName(FbxProperty const &property)
{
    FbxString const label = property.GetLabel();
    return label.IsEmpty() ? std::string(property.GetName().Buffer()) : std::string(label.Buffer());
}

std::string enumValueName(FbxProperty &property)
{
    int const value = property.Get<int>();
    char const *const valueName = property.GetEnumValue(value);
    if (valueName)
    {
        return valueName;
    }
    warning("Enum property " + propertyName(property) + " has no name for its value " + std::to_string(value));
    return std::string();
}

void readUserProperty(FbxProperty &property, OutputScene::Properties &properties)
{
    std::string const name = propertyName(property);
    std::vector<double> &vector = properties.vectors[name];
    switch (property.GetPropertyDataType().GetType())
    {
    case eFbxBool:
        vector.assign(1, property.Get<FbxBool>() ? 1.0 : 0.0);
        break;
    case eFbxInt:
    case eFbxFloat:
    case eFbxDouble:
        vector.assign(1, property.Get<FbxDouble>());
        break;
    case eFbxDouble3: {
        FbxDouble3 const value = property.Get<FbxDouble3>();
        vector.assign(4, 0.0);
        for (int component = 0; component < 3; ++component)
        {
            vector[component] = value[component];
        }
    }
    break;
    case eFbxDouble4: {
        FbxDouble4 const value = property.Get<FbxDouble4>();
        vector.assign(value.mData, value.mData + 4);
    }
    break;
    case eFbxDouble4x4: {
        FbxDouble4x4 const value = property.Get<FbxDouble4x4>();
        vector.resize(16);
        for (int row = 0, index = 0; row < 4; ++row)
        {
            for (int column = 0; column < 4; ++column)
            {
                vector[index++] = value[row][column];
            }
        }
    }
    break;
    case eFbxEnum:
        properties.vectors.erase(name);
        properties.strings[name] = enumValueName(property);
        break;
    case eFbxString:
        properties.vectors.erase(name);
        properties.strings[name] = property.Get<FbxString>().Buffer();
        break;
    default:
        properties.vectors.erase(name);
        warning("Property type not supported");
        break;
    }
}

FbxDouble3 readColorFromProperties(OutputScene::Properties &properties, std::string const &name)
{
    FbxDouble3 color(0.0, 0.0, 0.0);
    std::vector<double> const &vector = properties.vectors[name];
    if (vector.size() >= 3)
    {
        color = FbxDouble3(vector[0], vector[1], vector[2]);
    }
    return color;
}

void applyColorProperties(FbxSurfaceMaterial *material, OutputScene::Properties &properties)
{
    if (!material || !material->Is<FbxSurfaceLambert>())
    {
        return;
    }

    FbxSurfaceLambert *lambert = static_cast<FbxSurfaceLambert *>(material);
    if (properties.hasVector("ambient"))
    {
        lambert->Ambient.Set(readColorFromProperties(properties, "ambient"));
    }
    if (properties.hasVector("diffuse"))
    {
        lambert->Diffuse.Set(readColorFromProperties(properties, "diffuse"));
    }
    if (properties.hasVector("emissive"))
    {
        lambert->Emissive.Set(readColorFromProperties(properties, "emissive"));
    }
    if (properties.hasVector("specular") && material->Is<FbxSurfacePhong>())
    {
        static_cast<FbxSurfacePhong *>(material)->Specular.Set(readColorFromProperties(properties, "specular"));
    }
}

void readFlag(OutputScene::Properties &properties, std::string const &name, bool &flag)
{
    if (properties.hasVector(name) && !properties.vectors[name].empty())
    {
        flag = properties.vectors[name][0] > 0;
    }
}
} // namespace

void processProperties(FbxNode *node, OutputScene::Properties &properties)
{
    for (FbxProperty property = node->GetFirstProperty(); property.IsValid(); property = node->GetNextProperty(property))
    {
        if (property.GetFlag(FbxPropertyFlags::eUserDefined))
        {
            readUserProperty(property, properties);
        }
    }

  // the .props entries of all parents and of the node itself; the ones closer to the node win
    std::vector<FbxNode *> path;
    for (FbxNode *parent = node; parent != 0; parent = parent->GetParent())
    {
        path.push_back(parent);
    }

    for (std::vector<FbxNode *>::const_reverse_iterator it = path.rbegin(); it != path.rend(); ++it)
    {
        mutalisk::lua::PropertiesByNameT::const_iterator entry = gExport.luaProperties.find((*it)->GetName());
        if (entry != gExport.luaProperties.end())
        {
            processLuaProperties(entry->second, properties);
        }
    }
}

void processLuaProperties(mutalisk::lua::Properties const &source, OutputScene::Properties &target)
{
    for (mutalisk::lua::Properties::StringsT::const_iterator it = source.strings.begin(); it != source.strings.end(); ++it)
    {
        target.strings[it->first] = it->second;
    }
    for (mutalisk::lua::Properties::VectorsT::const_iterator it = source.vectors.begin(); it != source.vectors.end(); ++it)
    {
        target.vectors[it->first] = it->second;
    }
    for (mutalisk::lua::Properties::NumbersT::const_iterator it = source.numbers.begin(); it != source.numbers.end(); ++it)
    {
        target.vectors[it->first].assign(1, it->second);
    }
}

void processAnimatedProperties(FbxNode *node, FbxAnimLayer *layer, OutputScene::Properties &properties)
{
    for (FbxProperty property = node->GetFirstProperty(); property.IsValid(); property = node->GetNextProperty(property))
    {
        std::string const name = propertyName(property);
        bool const visibility = name == "Visibility" && gExport.settings.enableVisibilityFlag;
        if (!property.GetFlag(FbxPropertyFlags::eUserDefined) && !visibility)
        {
            continue;
        }

    // a curve node without curves is a take channel without keys in the FBX 6 file, the original exported it as zeros
        FbxAnimCurveNode *curves = property.GetCurveNode(layer);
        if (!curves)
        {
            continue;
        }

        unsigned componentCount = 0;
        switch (property.GetPropertyDataType().GetType())
        {
        case eFbxBool:
        case eFbxInt:
        case eFbxFloat:
        case eFbxDouble:
            componentCount = 1;
            break;
        case eFbxDouble3:
            componentCount = 3;
            break;
        case eFbxDouble4:
            componentCount = 4;
            break;
        case eFbxDouble4x4:
            componentCount = 16;
            break;
        default:
            warning("Property type not supported");
            continue;
        }

        std::vector<FbxAnimCurve *> &channels = properties.curves[name];
        channels.resize(componentCount);
        for (unsigned component = 0; component < componentCount && component < curves->GetChannelsCount(); ++component)
        {
            channels[component] = curves->GetCurve(component);
        }
    }
}

void applyProperties(OutputScene::Actor &actor, OutputScene::Properties &properties)
{
  // the original read "texWrapX" when "xTexWrap" was given, and only ever set the x wrap
    if (properties.hasString("xTexWrap"))
    {
        for (size_t q = 0; q < actor.materials.size(); ++q)
        {
            actor.materials[q].xTexWrapOp = properties.strings["texWrapX"];
        }
    }
    if (properties.hasString("yTexWrap"))
    {
        for (size_t q = 0; q < actor.materials.size(); ++q)
        {
            actor.materials[q].xTexWrapOp = properties.strings["texWrapY"];
        }
    }
    if (properties.hasString("texWrap"))
    {
        for (size_t q = 0; q < actor.materials.size(); ++q)
        {
            actor.materials[q].xTexWrapOp = properties.strings["texWrap"];
            actor.materials[q].yTexWrapOp = properties.strings["texWrap"];
        }
    }

    if (properties.hasString("systemMap"))
    {
        for (size_t q = 0; q < actor.materials.size(); ++q)
        {
            actor.materials[q].systemTextureIndex = mutalisk::effects::getSystemTextureIndexByName(properties.strings["systemMap"]);
        }
    }
    if (properties.hasString("diffuseMap"))
    {
        for (size_t q = 0; q < actor.materials.size(); ++q)
        {
            actor.materials[q].colorTexture = processTextureResource(properties.strings["diffuseMap"]);
        }
    }
    if (properties.hasString("envMap"))
    {
        for (size_t q = 0; q < actor.materials.size(); ++q)
        {
            actor.materials[q].envmapTexture = processTextureResource(properties.strings["envMap"]);
        }
    }

    if (properties.hasString("frameOp") || properties.hasString("blendOp"))
    {
        std::string const value = properties.hasString("frameOp") ? properties.strings["frameOp"] : properties.strings["blendOp"];
        for (size_t q = 0; q < actor.materials.size(); ++q)
        {
            actor.materials[q].frameBufferOp = value;
        }
    }
    if (properties.hasString("zOp") || properties.hasString("depthOp"))
    {
        std::string const value = properties.hasString("zOp") ? properties.strings["zOp"] : properties.strings["depthOp"];
        for (size_t q = 0; q < actor.materials.size(); ++q)
        {
            actor.materials[q].zBufferOp = value;
        }
    }
    if (properties.hasString("shader"))
    {
        gExport.scene.shaders.insert(properties.strings["shader"]);
        for (size_t q = 0; q < actor.materials.size(); ++q)
        {
            actor.materials[q].shader = properties.strings["shader"];
        }
    }

    if (properties.hasString("active") && properties.strings["active"] == "false")
    {
        actor.active = false;
    }
    if (properties.hasVector("slice") && !properties.vectors["slice"].empty())
    {
        actor.slice = static_cast<unsigned>(properties.vectors["slice"][0]);
    }
    if (properties.hasVector("opacity"))
    {
        actor.transparency = 1.0f - static_cast<float>(properties.vectors["opacity"][0]);
    }
    if (properties.hasVector("transparency"))
    {
        actor.transparency = static_cast<float>(properties.vectors["transparency"][0]);
    }

  // Warning: changes the FBX material itself, so it applies to every actor that shares it
    for (size_t q = 0; q < actor.materials.size(); ++q)
    {
        applyColorProperties(actor.materials[q].parameters, properties);
    }
}

void readSceneSettings(std::string const &sceneFileName)
{
    mutalisk::lua::LuaPlayer &lua = mutalisk::lua::LuaPlayer::getInstance();
    lua.exec(fileName2SceneName(sceneFileName) + ".props");
    mutalisk::lua::readFromResult(gExport.luaProperties);
    lua.garbageCollect();

    OutputScene::Properties properties;
    mutalisk::lua::PropertiesByNameT::const_iterator root = gExport.luaProperties.find("RootNode");
    if (root != gExport.luaProperties.end())
    {
        processLuaProperties(root->second, properties);
    }

    if (properties.hasVector("globalScale") && !properties.vectors["globalScale"].empty())
    {
        gExport.settings.globalScale = static_cast<float>(properties.vectors["globalScale"][0]);
    }
    readFlag(properties, "enableAnimatedProperties", gExport.settings.enableAnimatedProperties);
    readFlag(properties, "enableVisibilityFlag", gExport.settings.enableVisibilityFlag);
    readFlag(properties, "enableScalingPivots", gExport.settings.enableScalingPivots);
}

} // namespace mutalisk
