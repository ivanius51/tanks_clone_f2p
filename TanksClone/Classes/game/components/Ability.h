#pragma once

#include <memory>
#include <string>

#include "model/base/MathTypesFwd.h"
#include "model/combat/AbilityDef.h"

#include "model/base/ResourceId.h"
#include "templates/TStoredString.h"
#include "templates/TUniquePtr.h"

namespace game
{
class Vehicle;

/**
 * Something a tank can do on command: fire, raise a shield... Abilities are listed in
 * the tank's config ("abilities": [{"type": "Shoot"}, {"type": "Buff", "buff": "shield"}]),
 * so enemies and the player get their skills from data.
 * The first ability of a tank is its primary one (fired with the fire button / by AI shooting).
 *
 * To add an ability: derive from Ability and add one line to the table in Ability.cpp.
 */
class Ability
{
public:
	virtual ~Ability() = default;

	virtual void Configure(const model::AbilityDef& InDef);
	virtual void Update(Vehicle& InOwner, float InDelta);

	virtual bool Activate(Vehicle& InOwner) = 0;
	virtual float GetReadiness() const;
	virtual float GetCooldownRemaining() const;
	virtual std::string GetTitleKey() const = 0;
	virtual std::string GetIconFrame() const;
	virtual model::Color GetIconColor() const;

protected:
	static double Now();
};

TUniquePtr<Ability> CreateAbility(std::string_view InType);
} // namespace game
