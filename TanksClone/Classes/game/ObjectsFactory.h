#pragma once

#include <unordered_map>

#include <string>
#include <string_view>

#include "core/ObjectCast.h"
#include "game/objects/GameObject.h"
#include "templates/TFunctionRef.h"
#include "templates/TContainers.h"
#include "templates/TTemplateHelper.h"

namespace cocos2d
{
class Node;
}

namespace game
{
/**
 * Creates game objects (and their visual nodes) from JSON descriptions,
 * owns them, and destroys each one when its node leaves the scene.
 */
class ObjectsFactory : public FNonCopyableNonMovable
{
public:
	ObjectsFactory() = default;
	~ObjectsFactory();

	/** Releases the pooled nodes; call when a level ends. */
	void ClearPool();

	FGameObjectHandle CreateFromConfig(std::string_view InConfigId, cocos2d::Node* InParent, const model::JsonValue::Object& InOverrides = model::JsonValue::Object());

	/** Creates an object in the layer that holds InSibling, so it appears beside it (a bullet beside its tank). */
	FGameObjectHandle CreateBeside(std::string_view InConfigId, const GameObjectState& InSibling, const model::JsonValue::Object& InOverrides = model::JsonValue::Object());

	/** The Cocos node that draws InObject; null once its visual is gone. For view code and tests only. */
	cocos2d::Node* FindNode(const GameObjectState& InObject) const;

	model::JsonValue::Object ReadValues(std::string_view InConfigId) const;
	FGameObjectHandle Create(EObjectType InType, const model::JsonValue::Object& InData, cocos2d::Node* InParent);

	FGameObjectHandle FindObject(std::string_view InName, EObjectType InType = EObjectType::Undefined) const;
	void ForEachObject(EObjectType InType, TFunctionRef<void(const FGameObjectHandle&)> InAction) const;
	FGameObjectHandle FindObjectIf(TFunctionRef<bool(const FGameObjectHandle&)> InPredicate) const;

	template <typename TObject>
	THandle<TObject> CreateFromConfig(const std::string_view InConfigId, cocos2d::Node* const InParent, const model::JsonValue::Object& InOverrides = model::JsonValue::Object())
	{
		return ObjectCast<TObject>(CreateFromConfig(InConfigId, InParent, InOverrides));
	}

	template <typename TObject>
	THandle<TObject> CreateBeside(const std::string_view InConfigId, const GameObjectState& InSibling, const model::JsonValue::Object& InOverrides = model::JsonValue::Object())
	{
		return ObjectCast<TObject>(CreateBeside(InConfigId, InSibling, InOverrides));
	}

	template <typename TObject>
	THandle<TObject> FindObject(std::string_view InName) const
	{
		FGameObjectHandle Object = FindObject(InName, ObjectClass<TObject>::GetType());
		if (!Object)
		{
			return nullptr;
		}
		auto Result = ObjectCast<TObject>(Object);
		if (!Result)
		{
			return nullptr;
		}
		return Result;
	}

	template <typename TObjectType, typename TAction>
	void ForEachObject(TAction&& InAction) const
	{
		ForEachObject(ObjectClass<TObjectType>::GetType(), [&InAction](const FGameObjectHandle& InObject)
			{
					if (InObject)
					{
						InAction(*ObjectCast<TObjectType>(InObject.Get()));
					} });
	}

	template <typename TObjectType>
	THandle<TObjectType> FindObjectIf(TFunctionRef<bool(TObjectType&)> InPredicate) const
	{
		for (const auto& TypeIt : Objects)
		{
			if (!ObjectClass<TObjectType>::Matches(TypeIt.Key))
			{
				continue;
			}
			for (const auto& Object : TypeIt.Value)
			{
				if (THandle<TObjectType> Typed = ObjectCast<TObjectType>(Object))
				{
					if (!Typed->IsDestroying() && InPredicate(*Typed))
					{
						return Typed;
					}
				}
			}
		}
		return nullptr;
	}

	/** Objects that slow the world run on InDelta, everything else on InDelta * GetWorldTimeScale(). */
	void UpdateAll(float InDelta);
	/** The strongest slow motion any object has on now; 1 when none. */
	float GetWorldTimeScale() const;
	/** Starts tracking an object: it is updated by UpdateAll and forgotten when it is destroyed. */
	void Register(EObjectType InType, const FGameObjectHandle& InObject);

private:
	void ResolveMoveAnimation(model::JsonValue::Object& InOutValues) const;

	FGameObjectHandle CreateVehicle(const model::JsonValue::Object& InData);
	void OnObjectDestroy(GameObjectState* InObject);
	static bool IsPooledType(EObjectType InType);

	TMap<EObjectType, TArray<FGameObjectHandle>> Objects;
	std::unordered_map<const GameObjectState*, cocos2d::Node*> Nodes;
	/** Nodes of destroyed bullets, each holding one retain, reset and reused by the next bullet of the level session. */
	TArray<cocos2d::Node*> NodePool;
	/** Destroyed bullets waiting to be reinitialized by the next shot of the session. */
	TArray<FGameObjectHandle> ObjectPool;
	/** The objects UpdateAll walks, so updates may add or remove objects meanwhile. */
	TArray<FGameObjectHandle> UpdateSnapshot;
};
} // namespace game
