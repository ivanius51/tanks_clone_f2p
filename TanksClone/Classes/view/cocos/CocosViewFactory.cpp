#include "view/cocos/CocosViewFactory.h"

#include "core/GameConstants.h"
#include "core/ObjectCast.h"
#include "game/objects/GameObject.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "ui/CocosConvert.h"
#include "view/cocos/CocosObjectVisual.h"
#include "view/cocos/fx/Effects.h"
#include "view/cocos/HeadlessVisuals.h"
#include "view/cocos/NodeFactory.h"

namespace game::view::cocos
{
namespace
{
	constexpr std::size_t MaxPooledNodes{ 128 };
}

CocosViewFactory::~CocosViewFactory()
{
	ClearPool();
}

bool CocosViewFactory::Attach(GameObjectState& InObject, const EObjectType InType, const model::JsonValue::Object& InData, const ports::FViewLayer InLayer)
{
	const model::JsonValue* const NodeType = InData.Find("node_type");
	auto* const Parent = static_cast<cocos2d::Node*>(InLayer.Native);
	if (!NodeType || !Parent)
	{
		return false;
	}
	cocos2d::Node* const Node = TakeNode(InType, ParseNodeType(*NodeType), InData, Parent);
	if (!Node)
	{
		return false;
	}
	auto NodeVisual{ MakeUnique<CocosObjectVisual>() };
	CocosObjectVisual& Visual{ *NodeVisual };
	NodeVisual->Attach(Node);
	InObject.AdoptVisual(std::move(NodeVisual));
	InObject.FitVisualToConfiguredSize(TileSize);
	Nodes[&InObject] = Node;

	// Plain headless nodes carry no wall drawing or tank look.
	if (AreVisualsHeadless())
	{
		ColorHeadlessNode(*Node, InType, InObject.GetTeam());
	}
	else if (ObjectCast<game::Wall>(&InObject))
	{
		Visual.BindWall(ReadWallLook(InData));
	}
	else if (game::Vehicle* const CreatedVehicle = ObjectCast<game::Vehicle>(&InObject))
	{
		Visual.BindTank(*CreatedVehicle);
	}
	DecorateNode(InType, InData, ParseNodeType(*NodeType), *Node);
	return true;
}

cocos2d::Node* CocosViewFactory::TakeNode(const EObjectType InType, const ENodeType InNodeType, const model::JsonValue::Object& InData, cocos2d::Node* const InParent)
{
	cocos2d::Node* Node{ nullptr };
	// Only bullets are reused.
	while (InType == EObjectType::Bullet && !NodePool.IsEmpty() && !Node)
	{
		cocos2d::Node* const Pooled = NodePool.Back();
		NodePool.PopBack();
		// A plain size-only node and a sprite are not interchangeable.
		const bool bPlain{ dynamic_cast<cocos2d::Sprite*>(Pooled) == nullptr };
		if (bPlain == AreVisualsHeadless())
		{
			Node = ReuseNode(*Pooled, InNodeType, InData, InParent);
		}
		Pooled->release();
	}
	return Node ? Node : CreateNode(InNodeType, InData, InParent);
}

void CocosViewFactory::Release(const GameObjectState& InObject, const bool bInReusable)
{
	const auto Found{ Nodes.find(&InObject) };
	if (Found == Nodes.end())
	{
		return;
	}
	// The node is still alive here (the deferred removal holds it); keep it for the next object of its kind.
	if (bInReusable && NodePool.Size() < MaxPooledNodes)
	{
		Found->second->retain();
		NodePool.PushBack(Found->second);
	}
	Nodes.erase(Found);
}

cocos2d::Node* CocosViewFactory::FindNode(const GameObjectState& InObject) const
{
	const auto Found{ Nodes.find(&InObject) };
	return Found != Nodes.end() && InObject.GetVisual() ? Found->second : nullptr;
}

ports::FViewLayer CocosViewFactory::FindLayerOf(const GameObjectState& InObject) const
{
	cocos2d::Node* const Node = FindNode(InObject);
	return ports::FViewLayer(Node ? Node->getParent() : nullptr);
}

void CocosViewFactory::PlaySpawnFlash(const ports::FViewLayer InLayer, const model::Vec2f& InPosition)
{
	effects::SpawnFlash(static_cast<cocos2d::Node*>(InLayer.Native), ToCocos(InPosition));
}

void CocosViewFactory::ClearPool()
{
	for (cocos2d::Node* const Pooled : NodePool)
	{
		Pooled->release();
	}
	NodePool.Clear();
}
} // namespace game::view::cocos
