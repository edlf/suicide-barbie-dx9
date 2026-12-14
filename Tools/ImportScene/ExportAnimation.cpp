#include "Export.h"

#include <Base/Math/Quat.hpp>
#include <Modules/mutant/compose_algo.h>

using namespace fbxsdk;

namespace mutalisk
{

namespace
{
size_t const VecQuatVecComponents = 3 + 4 + 3;

  // Evaluates an animation curve the way the FBX 2006 take nodes did: without keys the default value applies,
  // and exactly on a key that ends a constant segment the value of that segment still holds.
struct CurveSampler
{
    FbxAnimCurve *curve;
    float defaultValue;
    int lastKey;

    CurveSampler(FbxAnimCurve *curve_, float defaultValue_) : curve(curve_), defaultValue(defaultValue_), lastKey(0)
    {
    }

    float operator()(FbxTime const &time)
    {
        if (!curve || curve->KeyGetCount() == 0)
        {
            return defaultValue;
        }

        double const keyPosition = curve->KeyFind(time, &lastKey);
        int const key = static_cast<int>(keyPosition);
        bool const onKey = keyPosition == static_cast<double>(key);
        if (onKey && key > 0 && curve->KeyGetInterpolation(key - 1) == FbxAnimCurveDef::eInterpolationConstant)
        {
            return curve->KeyGetValue(key - 1);
        }
        return curve->Evaluate(time, &lastKey);
    }
};

CurveSampler channel(FbxPropertyT<FbxDouble3> &property, FbxAnimLayer *layer, int component)
{
    char const *const names[] = {FBXSDK_CURVENODE_COMPONENT_X, FBXSDK_CURVENODE_COMPONENT_Y, FBXSDK_CURVENODE_COMPONENT_Z};
    return CurveSampler(property.GetCurve(layer, names[component]), static_cast<float>(property.Get()[component]));
}

FbxAMatrix rotationAround(int axis, double degrees)
{
    FbxVector4 angles(0, 0, 0);
    angles[axis] = degrees;
    FbxAMatrix rotation;
    rotation.SetR(angles);
    return rotation;
}

FbxAMatrix eulerRotation(FbxVector4 const &degrees, EFbxRotationOrder order)
{
    FbxAMatrix const x = rotationAround(0, degrees[0]);
    FbxAMatrix const y = rotationAround(1, degrees[1]);
    FbxAMatrix const z = rotationAround(2, degrees[2]);
    switch (order)
    {
    case eEulerXZY:
        return y * z * x;
    case eEulerYZX:
        return x * z * y;
    case eEulerYXZ:
        return z * x * y;
    case eEulerZXY:
        return y * x * z;
    case eEulerZYX:
        return x * y * z;
    default:
        return z * y * x;
    }
}

FbxQuaternion negated(FbxQuaternion const &quaternion)
{
    return FbxQuaternion(-quaternion[0], -quaternion[1], -quaternion[2], -quaternion[3]);
}

  // q and -q are the same rotation, but the keys are interpolated, so the sign has to be the one the FBX 2006 SDK gave:
  // w is never negative, and when w is only rounding noise (half turns) the first non-zero of x, y and z is positive
FbxQuaternion rotationQuaternion(FbxAMatrix const &rotation)
{
    double const roundingNoise = 1e-6;
    FbxQuaternion const quaternion = rotation.GetQ();
    int const order[] = {3, 0, 1, 2};
    for (int component : order)
    {
        if (fabs(quaternion[component]) > roundingNoise)
        {
            return (quaternion[component] < 0.0) ? negated(quaternion) : quaternion;
        }
    }
    return quaternion;
}

  // the sample times of the original exporter: every 1/30 s from the start up to and including the end.
  // Its time step was rounded down, so it also sampled the end of the take, which an exact step only does with <=.
std::vector<FbxTime> sampleTimes(FbxTime const &from, FbxTime last)
{
    FbxTime step;
    step.SetSecondDouble(ANIM_SAMPLING_FREQ);
    if (from == last)
    {
        last += step;
    }

    std::vector<FbxTime> times;
    for (FbxTime time = from; time <= last; time += step)
    {
        times.push_back(time);
    }
    return times;
}

mutant::knot_data<float, float> &storeCurve(std::vector<float> const &keys, std::vector<float> const &values, size_t components)
{
    gExport.curveStorage.push_back(std::make_pair(keys, values));
    std::pair<std::vector<float>, std::vector<float>> &stored = gExport.curveStorage.back();
    static std::list<mutant::knot_data<float, float>> knots;
    knots.push_back(mutant::knot_data<float, float>(stored.first, stored.second, components));
    return knots.back();
}

std::auto_ptr<mutant::anim_bundle> processChannels(FbxNode *node, FbxAnimLayer *layer, FbxTime const &from, FbxTime const &last)
{
    CurveSampler translation[3] = {channel(node->LclTranslation, layer, 0), channel(node->LclTranslation, layer, 1), channel(node->LclTranslation, layer, 2)};
    CurveSampler rotation[3] = {channel(node->LclRotation, layer, 0), channel(node->LclRotation, layer, 1), channel(node->LclRotation, layer, 2)};
    CurveSampler scaling[3] = {channel(node->LclScaling, layer, 0), channel(node->LclScaling, layer, 1), channel(node->LclScaling, layer, 2)};

    FbxVector4 const pivot = getPivot(node);
    FbxAMatrix const preRotation = eulerRotation(node->GetPreRotation(FbxNode::eSourcePivot), eEulerXYZ);
    EFbxRotationOrder order = eEulerXYZ;
    node->GetRotationOrder(FbxNode::eSourcePivot, order);

    std::vector<FbxTime> const times = sampleTimes(from, last);
    std::vector<float> keys;
    std::vector<float> values;
    keys.reserve(times.size());
    values.reserve(times.size() * VecQuatVecComponents);
    for (size_t q = 0; q < times.size(); ++q)
    {
        keys.push_back(static_cast<float>(times[q].GetSecondDouble()));
        for (int axis = 0; axis < 3; ++axis)
        {
            values.push_back((translation[axis](times[q]) + static_cast<float>(pivot[axis])) * gExport.settings.globalScale);
        }

        FbxVector4 const angles(rotation[0](times[q]), rotation[1](times[q]), rotation[2](times[q]));
        FbxQuaternion const quaternion = rotationQuaternion(preRotation * eulerRotation(angles, order));
        for (int component = 0; component < 4; ++component)
        {
            values.push_back(static_cast<float>(quaternion[component]));
        }

        for (int axis = 0; axis < 3; ++axis)
        {
            values.push_back(scaling[axis](times[q]));
        }
    }

    std::auto_ptr<mutant::anim_bundle> bundle(new mutant::anim_bundle());
    bundle->insertData(mutant::sTypeNames::VEC_QUAT_VEC, storeCurve(keys, values, VecQuatVecComponents));

    if (!gExport.settings.enableAnimatedProperties)
    {
        return bundle;
    }

    // only the first component of a property is exported
    OutputScene::Properties properties;
    processAnimatedProperties(node, layer, properties);
    for (OutputScene::Properties::CurvePropertyMapT::const_iterator it = properties.curves.begin(); it != properties.curves.end(); ++it)
    {
        CurveSampler sampler(it->second[0], 0.0f);
        std::vector<float> propertyKeys;
        std::vector<float> propertyValues;
        for (size_t q = 0; q < times.size(); ++q)
        {
            propertyKeys.push_back(static_cast<float>(times[q].GetSecondDouble()));
            propertyValues.push_back(sampler(times[q]));
        }
        bundle->insertData(it->first, storeCurve(propertyKeys, propertyValues, 1));
    }
    return bundle;
}

void processAnimation(mutant::anim_clip &clip, FbxNode *node, FbxAnimLayer *layer, FbxTimeSpan const &span)
{
    clip.set_length(static_cast<float>(span.GetStop().GetSecondDouble() - span.GetStart().GetSecondDouble()));
    clip.insertBundle(node->GetName(), processChannels(node, layer, span.GetStart(), span.GetStop()));
    for (int child = 0; child < node->GetChildCount(); ++child)
    {
        processAnimation(clip, node->GetChild(child), layer, span);
    }
}

int processHierarchy(mutant::anim_hierarchy &hierarchy, FbxNode *node)
{
    hierarchy.push_back(mutant::anim_hierarchy::node_t(node->GetName()));
    int const index = static_cast<int>(hierarchy.size()) - 1;
    for (int child = 0; child < node->GetChildCount(); ++child)
    {
      // the recursion grows the hierarchy, so the node is looked up only after it
        int const childIndex = processHierarchy(hierarchy, node->GetChild(child));
        hierarchy[index].add_child(childIndex);
    }
    return index;
}
} // namespace

void processHierarchy(FbxScene *scene)
{
    std::auto_ptr<mutant::anim_hierarchy> hierarchy(new mutant::anim_hierarchy());
    hierarchy->setName(mutant::sTypeNames::HIERARCHY_DEFAULT);
    hierarchy->push_back(mutant::anim_hierarchy::node_t("root"));

    FbxNode *root = scene->GetRootNode();
    for (int child = 0; child < root->GetChildCount(); ++child)
    {
        int const childIndex = processHierarchy(*hierarchy, root->GetChild(child));
        (*hierarchy)[0].add_child(childIndex);
    }
    mutant::anim_hierarchy::node_t::update_parent_all(*hierarchy);

    gExport.scene.animResource["scene"].insert_hierarchy(hierarchy);
}

void processAnimation(FbxScene *scene)
{
    mutant::anim_character &character = gExport.scene.animResource["scene"];
    for (int stackIndex = 0; stackIndex < scene->GetSrcObjectCount<FbxAnimStack>(); ++stackIndex)
    {
        FbxAnimStack *stack = scene->GetSrcObject<FbxAnimStack>(stackIndex);
        FbxTakeInfo const *take = scene->GetTakeInfo(stack->GetName());
        if (!take || stack->GetMemberCount<FbxAnimLayer>() == 0)
        {
            continue;
        }

        scene->SetCurrentAnimationStack(stack);
        std::auto_ptr<mutant::anim_clip> clip(new mutant::anim_clip());
        processAnimation(*clip, scene->GetRootNode(), stack->GetMember<FbxAnimLayer>(0), take->mLocalTimeSpan);
        character.insertClip(stack->GetName(), clip);
    }
}

FbxAMatrix defaultGlobalTransform(FbxNode *node)
{
  // an empty animation stack makes the evaluator use the property values
    static FbxAnimStack *noAnimation = 0;
    if (!noAnimation)
    {
        noAnimation = FbxAnimStack::Create(gExport.fbxScene, "mutalisk default values");
        noAnimation->AddMember(FbxAnimLayer::Create(gExport.fbxScene, "mutalisk default layer"));
    }
    gExport.fbxScene->SetCurrentAnimationStack(noAnimation);
    return node->EvaluateGlobalTransform();
}

} // namespace mutalisk
