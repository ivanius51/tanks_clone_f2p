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
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "game/fx/GroundShadow.h"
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
	constexpr float DefaultAnimationFrameDelay = 0.15f;

	void AttachNode(const FGameObjectHandle& InObject, cocos2d::Node* const InNode)
	{
		if (InObject)
		{
			InObject->SetVisualNode(InNode);
		}
	}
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

	cocos2d::Node* CurrentVisualNode = view::cocos::CreateNode(ParseNodeType(*NodeType), InData, InParent);
	if (!CurrentVisualNode)
	{
		return nullptr;
	}

	FGameObjectHandle Object;
	switch (InType)
	{
	case EObjectType::Vehicle:
	{
		Object = CreateVehicle(InData, CurrentVisualNode);
		break;
	}
	case EObjectType::Bullet:
	{
		Object = Bullet::Create();
		AttachNode(Object, CurrentVisualNode);
		break;
	}
	case EObjectType::Wall:
	{
		Object = Wall::Create(CurrentVisualNode);
		break;
	}
	case EObjectType::Pickup:
	{
		Object = Pickup::Create();
		AttachNode(Object, CurrentVisualNode);
		view::cocos::PulseNode(*CurrentVisualNode);
		break;
	}
	default: // TODO: ground
		break;
	}

	if (!Object)
	{
		CurrentVisualNode->removeFromParent();
		return nullptr;
	}

	Object->Configure(InData);
	view::cocos::AttachGroundShadow(InData, ParseNodeType(*NodeType), *CurrentVisualNode);

	if (const model::JsonValue* const Name = InData.Find("name"))
	{
		Object->SetName(Name->AsString());
	}
	Object->SetOnDestroyCallback([this](GameObject* const InObject)
		{ OnObjectDestroy(InObject); });

	Objects[InType].EmplaceBack(Object);
	return Object;
}

FGameObjectHandle ObjectsFactory::CreateVehicle(const model::JsonValue::Object& InData, cocos2d::Node* const InNode)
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
		return Vehicle::Create(InNode);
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

void ObjectsFactory::OnObjectDestroy(GameObject* const InObject)
{
	TArray<FGameObjectHandle>& CurrentObjects = Objects[InObject->GetType()];
	CurrentObjects.RemoveIf([InObject](const FGameObjectHandle& InItem)
		{ return InItem.Get() == InObject; });
}

void ObjectsFactory::UpdateAll(const float InDelta)
{
	for (const auto& TypeIt : Objects)
	{
		for (const auto& Object : TypeIt.Value)
		{
			if (Object && !Object->IsDestroying() && Object->IsUpdating()
				&& (!Object->GetVisual() || Object->GetVisual()->IsRunning()))
			{
				Object->Update(InDelta);
			}
		}
	}
}


} // namespace game
