#pragma once

#include <cassert>
#include <type_traits>

#include "core/ObjectEnums.h"
#include "game/objects/GameObjectFwd.h"

template <typename TResource>
class THandle;

namespace game
{
class PhysicsObject;
class MovableObject;
class Vehicle;
class Bullet;
class Wall;
class Pickup;

/**
 * Which EObjectType values a GameObjectState class stands for. Casting to a class without a specialization does not compile.
 * GetType() is the type to search the factory by (Undefined = every type).
 */
template <typename TObject>
struct ObjectClass;

template <>
struct ObjectClass<GameObjectState>
{
	static constexpr EObjectType GetType() { return EObjectType::Undefined; }
	static constexpr bool Matches(EObjectType) { return true; }
};

template <>
struct ObjectClass<PhysicsObject>
{
	static constexpr EObjectType GetType() { return EObjectType::Undefined; }
	static constexpr bool Matches(const EObjectType InType)
	{
		return InType == EObjectType::Vehicle || InType == EObjectType::Bullet || InType == EObjectType::Wall || InType == EObjectType::Pickup;
	}
};

template <>
struct ObjectClass<MovableObject>
{
	static constexpr EObjectType GetType() { return EObjectType::Vehicle; }
	static constexpr bool Matches(const EObjectType InType) { return InType == EObjectType::Vehicle; }
};

template <>
struct ObjectClass<Vehicle>
{
	static constexpr EObjectType GetType() { return EObjectType::Vehicle; }
	static constexpr bool Matches(const EObjectType InType) { return InType == EObjectType::Vehicle; }
};

template <>
struct ObjectClass<Bullet>
{
	static constexpr EObjectType GetType() { return EObjectType::Bullet; }
	static constexpr bool Matches(const EObjectType InType) { return InType == EObjectType::Bullet; }
};

template <>
struct ObjectClass<Wall>
{
	static constexpr EObjectType GetType() { return EObjectType::Wall; }
	static constexpr bool Matches(const EObjectType InType) { return InType == EObjectType::Wall; }
};

template <>
struct ObjectClass<Pickup>
{
	static constexpr EObjectType GetType() { return EObjectType::Pickup; }
	static constexpr bool Matches(const EObjectType InType) { return InType == EObjectType::Pickup; }
};

/**
 * static_cast for types that are only known at run time and have no type tag (engine nodes, actions).
 * The caller must know the type; Debug builds check it.
 */
template <typename TTarget, typename TSource>
TTarget* CheckedCast(TSource* const InSource)
{
	static_assert(std::is_base_of<TSource, TTarget>::value, "CheckedCast only casts down a class hierarchy");
	assert(InSource == nullptr || dynamic_cast<TTarget*>(InSource) != nullptr);
	return static_cast<TTarget*>(InSource);
}

template <typename TTarget, typename TSource>
const TTarget* CheckedCast(const TSource* const InSource)
{
	return CheckedCast<TTarget>(const_cast<TSource*>(InSource));
}

/**
 * Casts a game object down by its EObjectType tag: nullptr when the object is of another type.
 * The tag check happens in every build; Debug builds also check that the tag tells the truth.
 */
template <typename TTarget, typename TSource>
TTarget* ObjectCast(TSource* const InObject)
{
	static_assert(std::is_base_of<GameObjectState, TSource>::value, "ObjectCast works on game objects only");
	static_assert(std::is_base_of<TSource, TTarget>::value, "ObjectCast only casts down; casting up needs no cast");
	if (InObject == nullptr || !ObjectClass<TTarget>::Matches(InObject->GetType()))
	{
		return nullptr;
	}
	return CheckedCast<TTarget>(InObject);
}

template <typename TTarget, typename TSource>
THandle<TTarget> ObjectCast(const THandle<TSource>& InObject)
{
	return THandle<TTarget>(ObjectCast<TTarget>(InObject.Get()));
}

template <typename TTarget, typename TSource>
const TTarget* ObjectCast(const TSource* const InObject)
{
	return ObjectCast<TTarget>(const_cast<TSource*>(InObject));
}
} // namespace game
