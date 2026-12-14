#include "Export.h"

#include <algorithm>

namespace mutalisk
{

namespace
{
  // removes a trailing "(...)" and the spaces before it
std::string cutEnd(std::string const &nodeName)
{
    std::string::const_reverse_iterator position = std::find(nodeName.rbegin(), nodeName.rend(), ')');
    if (position == nodeName.rend())
    {
        return nodeName;
    }

    position = std::find(position, nodeName.rend(), '(');
    if (position == nodeName.rend())
    {
        return nodeName;
    }

    do
    {
        ++position;
    } while (position != nodeName.rend() && *position == ' ');
    return std::string(nodeName.begin(), position.base());
}

  // removes the namespaces in front of the last ':'
std::string cutFront(std::string const &nodeName)
{
    std::string::const_reverse_iterator position = nodeName.rbegin();
    while (position != nodeName.rend() && *position != ':')
    {
        ++position;
    }
    return std::string(position.base(), nodeName.end());
}

std::string withoutPath(std::string const &fileName, char delimiter)
{
    std::string::const_reverse_iterator tail = fileName.rbegin();
    while (tail != fileName.rend() && *tail == delimiter)
    {
        ++tail;
    }

    std::string::const_reverse_iterator head = tail;
    while (head != fileName.rend() && *head != delimiter)
    {
        ++head;
    }
    return std::string(head.base(), tail.base());
}

void renameClashingNodes(fbxsdk::FbxNode *node, std::map<std::string, int> &occurrences)
{
    int const previous = occurrences[node->GetName()]++;
    if (previous > 0)
    {
        node->SetName((std::string(node->GetName()) + "_ncl1_" + std::to_string(previous)).c_str());
    }
    for (int child = 0; child < node->GetChildCount(); ++child)
    {
        renameClashingNodes(node->GetChild(child), occurrences);
    }
}
} // namespace

void makeNodeNamesUnique(fbxsdk::FbxScene *scene)
{
    std::map<std::string, int> occurrences;
    renameClashingNodes(scene->GetRootNode(), occurrences);
}

std::string nodeBaseName(std::string const &nodeName)
{
    return cutFront(cutEnd(nodeName));
}

std::string shaderBaseName(std::string const &shaderName)
{
    std::string const name = nodeBaseName(shaderName);
    return name.substr(0, name.find_last_of("_"));
}

std::string withoutPath(std::string fileName)
{
    fileName = withoutPath(fileName, '/');
    return withoutPath(fileName, '\\');
}

std::string withoutExtension(std::string const &fileName)
{
    return fileName.substr(0, fileName.find_last_of("."));
}

std::string onlyExtension(std::string const &fileName)
{
    size_t const position = fileName.find_last_of(".");
    if (position == std::string::npos)
    {
        return "";
    }
    return fileName.substr(position + 1);
}

std::string fileName2SceneName(std::string const &fileName)
{
    return withoutExtension(withoutPath(fileName));
}

std::string meshName2FileName(std::string nodeName)
{
    std::replace(nodeName.begin(), nodeName.end(), ':', '_');
    std::replace(nodeName.begin(), nodeName.end(), '.', '_');
    std::replace(nodeName.begin(), nodeName.end(), ' ', '_');
    return nodeName + ".msh";
}

std::string textureName2FileName(std::string const &textureName)
{
    return withoutExtension(textureName) + ".png";
}

std::string sceneName2FileName(std::string const &sceneName)
{
    return sceneName + ".msk";
}

std::string sceneName2AnimFileName(std::string const &sceneName)
{
    return sceneName + ".man";
}

std::string outputFileName(std::string const &fileName)
{
    return "dx9\\" + fileName;
}

} // namespace mutalisk
