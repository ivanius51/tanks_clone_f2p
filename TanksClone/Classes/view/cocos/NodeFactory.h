#pragma once

#include "core/ObjectEnums.h"
#include "model/base/JsonValue.h"

namespace cocos2d
{
class Node;
}

namespace game::view::cocos
{
/** Creates the Cocos node of an object from its config and applies the config's view parameters to it. */
cocos2d::Node* CreateNode(ENodeType InType, const model::JsonValue::Object& InData, cocos2d::Node* InParent);
/** Headless visuals are plain rectangles: this colors one by what it stands for (player green, enemy red, bullet yellow, wall brown, pickup cyan). */
void ColorHeadlessNode(cocos2d::Node& InNode, EObjectType InType, ETeam InTeam);
/** Puts a node that served an object back into its freshly created state (no children, actions or schedules). */
void ResetNode(cocos2d::Node& InNode);
/** Like CreateNode, but on a node that was reset: adds it to InParent and applies the config's view parameters. */
cocos2d::Node* ReuseNode(cocos2d::Node& InNode, ENodeType InType, const model::JsonValue::Object& InData, cocos2d::Node* InParent);
void SetObjectParams(const model::JsonValue::Object& InData, cocos2d::Node* InNode, ENodeType InNodeType);
/** A gentle pulsing so that the node stands out (pickups). */
void PulseNode(cocos2d::Node& InNode);
/** Attaches the ground shadow named by "shadow_caster" in the config, if any. */
/** Gives the node of an object its type-specific look: pickups pulse, then the ground shadow is attached. */
void DecorateNode(EObjectType InType, const model::JsonValue::Object& InData, ENodeType InNodeType, cocos2d::Node& InNode);
void AttachGroundShadow(const model::JsonValue::Object& InData, ENodeType InNodeType, cocos2d::Node& InNode);
} // namespace game::view::cocos
