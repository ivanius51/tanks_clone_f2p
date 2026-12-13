#pragma once

#include <string>
#include <string_view>
#include <utility>

#include "model/base/JsonValue.h"
#include "templates/TContainers.h"

namespace game::model
{
/** The named numbers a decision looks at: distances, timers, flags (1 = yes). A missing input reads as 0. */
class UtilityInputs
{
public:
	void Set(std::string_view InName, float InValue);
	float Get(std::string_view InName) const;
	bool Has(std::string_view InName) const;
	const TArray<std::pair<std::string, float>>& GetValues() const { return Values; }

private:
	TArray<std::pair<std::string, float>> Values;
};

/** How a normalized input (0..1 between Min and Max) turns into a score share (0..1). */
enum class EUtilityCurve
{
	Linear,
	Inverse,
	Square,
	Step,
	Logistic
};

/** How an action's considerations combine: Add sums Weight * Share; Multiply scales the bias by 1 - Weight * (1 - Share) per consideration (weight 1 = a full veto). */
enum class EUtilityCombine
{
	Add,
	Multiply
};

/**
 * One input of one action: Weight * Curve((Input - Min) / (Max - Min)) ^ Exponent. A gate scores the action out completely when the curve gives 0.
 * Logistic is a smooth step: 1 / (1 + e^(-Slope * (n - Mid))), Mid and Slope on the normalized 0..1 scale.
 */
struct UtilityConsideration
{
	std::string Input;
	EUtilityCurve Curve{ EUtilityCurve::Linear };
	float Min{ 0.0f };
	float Max{ 1.0f };
	float Weight{ 1.0f };
	float Exponent{ 1.0f };
	float Mid{ 0.5f };
	float Slope{ 10.0f };
	bool bGate{ false };
};

struct UtilityAction
{
	std::string Id;
	float Bias{ 0.0f };
	EUtilityCombine Combine{ EUtilityCombine::Add };
	TArray<UtilityConsideration> Considerations;
};

struct UtilityScore
{
	std::string Id;
	float Score{ 0.0f };
	bool bAllowed{ true };
};

/**
 * A scored decision table: every action adds up its considerations, the highest score wins.
 * It is data (JSON, see ToJson / FromJson) so the weights can be edited without code.
 */
class UtilityTable
{
public:
	static UtilityTable FromJson(const JsonValue& InValue);
	JsonValue ToJson() const;

	const TArray<UtilityAction>& GetActions() const;
	void AddAction(UtilityAction InAction);

	TArray<UtilityScore> Score(const UtilityInputs& InInputs) const;

	/** The best action id; InCurrent (the action chosen last time) gets InStickiness added, so near ties do not flip. Empty when nothing is allowed. */
	std::string Choose(const UtilityInputs& InInputs, std::string_view InCurrent = {}, float InStickiness = 0.0f) const;

	/** The best InCount actions with their scores, for a log: "wait 0.60 > shoot_wall 1.72 (gated)". */
	std::string Explain(const UtilityInputs& InInputs, size_t InCount = 3) const;

	static float Evaluate(const UtilityConsideration& InConsideration, float InValue);

	/** The table's own "stickiness" when its JSON sets one, else InFallback (the code's default). */
	float GetStickiness(float InFallback) const;

	/** Inputs the considerations read that InInputs never set: a typo or a renamed input, which would silently read as 0. */
	TArray<std::string> FindMissingInputs(const UtilityInputs& InInputs) const;

private:
	TArray<UtilityAction> Actions;
	float Stickiness{ -1.0f };
};
} // namespace game::model
