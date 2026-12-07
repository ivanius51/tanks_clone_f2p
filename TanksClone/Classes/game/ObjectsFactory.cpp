#include "game/ObjectsFactory.h"

#include <algorithm>
#include <array>
#include <limits>
#include <string>

#include "model/base/Log.h"
#include "ui/UIImageView.h"

#include "core/ConfigReader.h"
#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "view/cocos/HeadlessVisuals.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/fx/GroundShadow.h"
#include "view/cocos/CocosObjectVisual.h"
#include "view/cocos/NodeFactory.h"
#include "game/objects/Pickup.h"
#include "game/objects/Bullet.h"
#include "game/objects/Vehicle.h"
#include "game/objects/TankLoader.h"
#include "game/objects/Wall.h"
#include "model/base/JsonValue.h"
#include "services/ConfigRefs.h"
#include "services/ResourceManager.h"
#include "templates/TContainers.h"
#include "ui/RenderOrder.h"

namespace game
{
namespace
{
	constexpr std::size_t MaxPooledNodes = 128;
}


namespace
{
	constexpr float DefaultAnimationFrameDelay = 0.15f;
}


// "move_animation": "vfx.<id>" names an effect of views/effects.json; its frames, count and delay become the animation.
void ObjectsFactory::ResolveMoveAnimation(model::JsonValue::Object& InOutValues) const
{
	constexpr std::string_view VfxPrefix = "vfx.";
	const model::JsonValue* const AnimationReference = InOutValues.Find("move_animation");
	if (!AnimationReference || !AnimationReference->IsString())
	{
		return;
	}
	const std::string Reference = AnimationReference->AsString();
	const model::JsonValue& Effects = GameContext::Get<ConfigReader>().GetObjectData(config_refs::ResolveId(ids::configs::Effects)).Values;
	const model::JsonValue* const Effect = Reference.compare(0, VfxPrefix.size(), VfxPrefix) == 0
											   ? Effects.GetMembers().Find(Reference.substr(VfxPrefix.size()))
											   : nullptr;
	if (!Effect || !Effect->IsObject())
	{
		model::Log::Error("ObjectsFactory: unknown move_animation '%s'", Reference.c_str());
		InOutValues.Remove(FPersistentString::Find("move_animation"));
		return;
	}
	model::JsonValue::Object Animation;
	Animation.InsertOrAssign("name", model::JsonValue(Effect->GetString("frames", "")));
	Animation.InsertOrAssign("frames_count", model::JsonValue(Effect->GetInt("count", 0)));
	Animation.InsertOrAssign("delay", model::JsonValue(static_cast<double>(Effect->GetFloat("delay", DefaultAnimationFrameDelay))));
	InOutValues.InsertOrAssign("move_animation", model::JsonValue(std::move(Animation)));
}

model::JsonValue::Object ObjectsFactory::ReadValues(const std::string_view InConfigId) const
{
	const ConfigReader& Reader = GameContext::Get<ConfigReader>();
	const model::JsonValue& Config = Reader.GetObjectData(InConfigId).Values;
	model::JsonValue::Object Result = Config.IsObject() ? Config.GetMembers() : model::JsonValue::Object();
	for (const char* const PartKey : { "look", "balance" })
	{
		const model::JsonValue* const Part = Result.Find(PartKey);
		if (!Part || !Part->IsString())
		{
			continue;
		}
		const FPersistentString PartPath = config_refs::ResolveName(Part->AsString());
		for (const auto& Entry : Reader.GetObjectData(PartPath).Values.GetMembers())
		{
			if (!Result.Find(Entry.Key.View()))
			{
				Result.InsertOrAssign(Entry.Key, Entry.Value);
			}
		}
	}
	ResolveMoveAnimation(Result);
	return Result;
}

FGameObjectHandle ObjectsFactory::CreateFromConfig(const std::string_view InConfigId, cocos2d::Node* const InParent, const model::JsonValue::Object& InOverrides)
{
	model::JsonValue::Object ConfigData = ReadValues(InConfigId);
	if (ConfigData.IsEmpty())
	{
		return nullptr;
	}

	for (const auto& Override : InOverrides)
	{
		ConfigData.InsertOrAssign(Override.Key, Override.Value);
	}

	const model::JsonValue* const Type = ConfigData.Find("object_type");
	if (!Type)
	{
		model::Log::Error("ObjectsFactory: no object_type in %.*s", static_cast<int>(InConfigId.size()), InConfigId.data());
		return nullptr;
	}
	FGameObjectHandle Result = Create(ParseObjectType(*Type), ConfigData, InParent);
	if (Vehicle* const CreatedTank = ObjectCast<Vehicle>(Result.Get()))
	{
		CreatedTank->ApplyDef(TankLoader::ReadTank(GameContext::Get<ConfigReader>().GetConfig(InConfigId)));
	}
	return Result;
}

cocos2d::Node* ObjectsFactory::FindNode(const GameObjectState& InObject) const
{
	const auto Found = Nodes.find(&InObject);
	return Found != Nodes.end() && InObject.GetVisual() ? Found->second : nullptr;
}

FGameObjectHandle ObjectsFactory::CreateBeside(const std::string_view InConfigId, const GameObjectState& InSibling, const model::JsonValue::Object& InOverrides)
{
	cocos2d::Node* const SiblingNode = FindNode(InSibling);
	return CreateFromConfig(InConfigId, SiblingNode ? SiblingNode->getParent() : nullptr, InOverrides);
}

FGameObjectHandle ObjectsFactory::Create(const EObjectType InType, const model::JsonValue::Object& InData, cocos2d::Node* const InParent)
{
	if (!InParent)
	{
		return nullptr;
	}

	const model::JsonValue* const NodeType = InData.Find("node_type");
	if (!NodeType)
	{
		return nullptr;
	}

	FGameObjectHandle Object;
	switch (InType)
	{
	case EObjectType::Vehicle:
	{
		Object = CreateVehicle(InData);
		break;
	}
	case EObjectType::Bullet:
	{
		if (!ObjectPool.IsEmpty())
		{
			Object = ObjectPool.Back();
			ObjectPool.PopBack();
		}
		else
		{
			Object = Bullet::Create();
		}
		break;
	}
	case EObjectType::Wall:
	{
		Object = Wall::Create();
		break;
	}
	case EObjectType::Pickup:
	{
		Object = Pickup::Create();
		break;
	}
	default: // TODO: ground
		break;
	}

	if (!Object)
	{
		return nullptr;
	}

	// The object is built and configured first and knows nothing of a view; the node of its config becomes the view here.
	Object->Configure(InData);
	cocos2d::Node* CurrentVisualNode = nullptr;
	while (IsPooledType(InType) && !NodePool.IsEmpty() && !CurrentVisualNode)
	{
		cocos2d::Node* const Pooled = NodePool.Back();
		NodePool.PopBack();
		// A plain size-only node and a sprite are not interchangeable.
		const bool bPlain = dynamic_cast<cocos2d::Sprite*>(Pooled) == nullptr;
		if (bPlain == view::cocos::AreVisualsHeadless())
		{
			CurrentVisualNode = view::cocos::ReuseNode(*Pooled, ParseNodeType(*NodeType), InData, InParent);
		}
		Pooled->release();
	}
	if (!CurrentVisualNode)
	{
		CurrentVisualNode = view::cocos::CreateNode(ParseNodeType(*NodeType), InData, InParent);
	}
	if (!CurrentVisualNode)
	{
		Object->Destroy();
		return nullptr;
	}
	auto NodeVisual = MakeUnique<view::cocos::CocosObjectVisual>();
	NodeVisual->Attach(CurrentVisualNode);
	Object->AdoptVisual(std::move(NodeVisual));
	Object->FitVisualToConfiguredSize(TileSize);
	Nodes[Object.Get()] = CurrentVisualNode;
	if (view::cocos::AreVisualsHeadless())
	{
		// Plain nodes carry no wall drawing or tank look.
	}
	else if (Wall* const CreatedWall = ObjectCast<Wall>(Object.Get()))
	{
		CreatedWall->BindView(CurrentVisualNode);
	}
	if (Vehicle* const CreatedVehicle = view::cocos::AreVisualsHeadless() ? nullptr : ObjectCast<Vehicle>(Object.Get()))
	{
		CreatedVehicle->BindView(CurrentVisualNode);
	}
	if (view::cocos::AreVisualsHeadless())
	{
		view::cocos::ColorHeadlessNode(*CurrentVisualNode, InType, Object->GetTeam());
	}
	view::cocos::DecorateNode(InType, InData, ParseNodeType(*NodeType), *CurrentVisualNode);

	if (const model::JsonValue* const Name = InData.Find("name"))
	{
		Object->SetName(Name->AsString());
	}
	Object->SetDestroyOnDetach(true);
	Register(InType, Object);
	return Object;
}

FGameObjectHandle ObjectsFactory::CreateVehicle(const model::JsonValue::Object& InData)
{
	const model::JsonValue* const Type = InData.Find("type");
	if (!Type)
	{
		return nullptr;
	}

	switch (ParseVehicleType(*Type))
	{
	case EVehicleType::Tank:
	{
		return Vehicle::Create();
	}
	default:
		return nullptr;
	}
}

FGameObjectHandle ObjectsFactory::FindObject(std::string_view InName, const EObjectType InType) const
{
	for (const auto& TypeIt : Objects)
	{
		if (InType != EObjectType::Undefined && TypeIt.Key != InType)
		{
			continue;
		}
		for (const auto& Object : TypeIt.Value)
		{
			if (Object->GetName().View() == InName)
			{
				return Object;
			}
		}
	}
	return nullptr;
}

void ObjectsFactory::ForEachObject(const EObjectType InType, const TFunctionRef<void(const FGameObjectHandle&)> InAction) const
{
	for (const auto& TypeIt : Objects)
	{
		if (InType != EObjectType::Undefined && TypeIt.Key != InType)
		{
			continue;
		}
		for (const auto& Object : TypeIt.Value)
		{
			InAction(Object);
		}
	}
}

FGameObjectHandle ObjectsFactory::FindObjectIf(const TFunctionRef<bool(const FGameObjectHandle&)> InPredicate) const
{
	for (const auto& TypeIt : Objects)
	{
		for (const auto& Object : TypeIt.Value)
		{
			if (!Object->IsDestroying() && InPredicate(Object))
			{
				return Object;
			}
		}
	}
	return nullptr;
}

ObjectsFactory::~ObjectsFactory()
{
	ClearPool();
}

bool ObjectsFactory::IsPooledType(const EObjectType InType)
{
	return InType == EObjectType::Bullet;
}

void ObjectsFactory::ClearPool()
{
	ObjectPool.Clear();
	for (cocos2d::Node* const Pooled : NodePool)
	{
		Pooled->release();
	}
	NodePool.Clear();
}

void ObjectsFactory::OnObjectDestroy(GameObjectState* const InObject)
{
	// The node is still alive here (the deferred removal holds it); keep it for the next object of its kind.
	const auto FoundNode = Nodes.find(InObject);
	if (FoundNode != Nodes.end() && IsPooledType(InObject->GetType()) && NodePool.Size() < MaxPooledNodes)
	{
		FoundNode->second->retain();
		NodePool.PushBack(FoundNode->second);
	}
	Nodes.erase(InObject);
	const FGameObjectHandle Self(InObject);
	TArray<FGameObjectHandle>& CurrentObjects = Objects[InObject->GetType()];
	CurrentObjects.RemoveIf([InObject](const FGameObjectHandle& InItem)
		{ return InItem.Get() == InObject; });
	if (IsPooledType(InObject->GetType()) && ObjectPool.Size() < MaxPooledNodes)
	{
		// Reinitialized now: its bodies leave the physics world as they did when the object was deleted.
		Self->Reinit();
		ObjectPool.PushBack(Self);
	}
}

void ObjectsFactory::Register(const EObjectType InType, const FGameObjectHandle& InObject)
{
	InObject->SetOnDestroyCallback([this](GameObjectState* const InDestroyed)
		{ OnObjectDestroy(InDestroyed); });
	Objects[InType].EmplaceBack(InObject);
}

float ObjectsFactory::GetWorldTimeScale() const
{
	float Result = 1.0f;
	for (const auto& TypeIt : Objects)
	{
		for (const auto& Object : TypeIt.Value)
		{
			if (Object && !Object->IsDestroying())
			{
				Result = std::min(Result, Object->GetWorldTimeScale());
			}
		}
	}
	return Result;
}

void ObjectsFactory::UpdateAll(const float InDelta)
{
	const float WorldDelta = InDelta * GetWorldTimeScale();
	// An update spawns or removes objects (shots, explosions, destroyed enemies), which reshapes the lists, so walk a copy.
	UpdateSnapshot.Clear();
	for (const auto& TypeIt : Objects)
	{
		for (const auto& Object : TypeIt.Value)
		{
			UpdateSnapshot.PushBack(Object);
		}
	}
	for (std::size_t Index = 0; Index < UpdateSnapshot.Size(); ++Index)
	{
		const FGameObjectHandle& Object = UpdateSnapshot[Index];
		if (Object && !Object->IsDestroying() && Object->IsUpdating()
			&& (!Object->GetVisual() || Object->GetVisual()->IsRunning()))
		{
			Object->Update(Object->GetWorldTimeScale() < 1.0f ? InDelta : WorldDelta);
		}
	}
	UpdateSnapshot.Clear();
}


} // namespace game
