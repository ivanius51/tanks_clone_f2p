#pragma once

#include <string>
#include <string_view>

#include "core/ObjectCast.h"
#include "game/objects/GameObject.h"
#include "ports/IViewFactory.h"
#include "templates/TFunctionRef.h"
#include "templates/TContainers.h"
#include "templates/TTemplateHelper.h"

namespace game
{
/**
 * Creates game objects from JSON descriptions, has the view factory give them their views,
 * owns them, and destroys each one when its view leaves the scene.
 */
class ObjectsFactory : public FNonCopyableNonMovable
{
public:
	ObjectsFactory() = default;
	~ObjectsFactory();

	/** Set once, before the first object; it must outlive the factory. */
	void SetViewFactory(ports::IViewFactory& InViews) { Views = &InViews; }
	ports::IViewFactory* GetViewFactory() const { return Views; }

	void PlaySpawnFlash(const ports::FViewLayer InLayer, const model::Vec2f& InPosition) const { Views->PlaySpawnFlash(InLayer, InPosition); }

	/** Releases the pooled objects and views; call when a level ends. */
	void ClearPool();

	FGameObjectHandle CreateFromConfig(std::string_view InConfigId, ports::FViewLayer InLayer, const model::JsonValue::Object& InOverrides = model::JsonValue::Object());

	/** Creates an object in the layer that holds InSibling, so it appears beside it (a bullet beside its tank). */
	FGameObjectHandle CreateBeside(std::string_view InConfigId, const GameObjectState& InSibling, const model::JsonValue::Object& InOverrides = model::JsonValue::Object());

	model::JsonValue::Object ReadValues(std::string_view InConfigId) const;
	FGameObjectHandle Create(EObjectType InType, const model::JsonValue::Object& InData, ports::FViewLayer InLayer);

	FGameObjectHandle FindObject(std::string_view InName, EObjectType InType = EObjectType::Undefined) const;
	void ForEachObject(EObjectType InType, TFunctionRef<void(const FGameObjectHandle&)> InAction) const;
	FGameObjectHandle FindObjectIf(TFunctionRef<bool(const FGameObjectHandle&)> InPredicate) const;

	template <typename TObject>
	THandle<TObject> CreateFromConfig(const std::string_view InConfigId, ports::FViewLayer InLayer, const model::JsonValue::Object& InOverrides = model::JsonValue::Object())
	{
		return ObjectCast<TObject>(CreateFromConfig(InConfigId, InLayer, InOverrides));
	}

	template <typename TObject>
	THandle<TObject> CreateBeside(const std::string_view InConfigId, const GameObjectState& InSibling, const model::JsonValue::Object& InOverrides = model::JsonValue::Object())
	{
		return ObjectCast<TObject>(CreateBeside(InConfigId, InSibling, InOverrides));
	}

	template <typename TObject>
	THandle<TObject> FindObject(std::string_view InName) const
	{
		FGameObjectHandle Object{ FindObject(InName, ObjectClass<TObject>::GetType()) };
		if (!Object)
		{
			return nullptr;
		}
		auto Result{ ObjectCast<TObject>(Object) };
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
	ports::IViewFactory* Views{ nullptr };
	/** Destroyed bullets waiting to be reinitialized by the next shot of the session. */
	TArray<FGameObjectHandle> ObjectPool;
	/** The objects UpdateAll walks, so updates may add or remove objects meanwhile. */
	TArray<FGameObjectHandle> UpdateSnapshot;
};
} // namespace game
