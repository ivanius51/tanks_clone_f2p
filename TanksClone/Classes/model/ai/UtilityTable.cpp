#include "model/ai/UtilityTable.h"

#include <algorithm>
#include <cstdio>

namespace game::model
{
namespace
{
	const char* CurveName(const EUtilityCurve InCurve)
	{
		switch (InCurve)
		{
		case EUtilityCurve::Inverse:
			return "inverse";
		case EUtilityCurve::Square:
			return "square";
		case EUtilityCurve::Step:
			return "step";
		default:
			return "linear";
		}
	}

	EUtilityCurve ParseCurve(const std::string_view InName)
	{
		if (InName == "inverse")
		{
			return EUtilityCurve::Inverse;
		}
		if (InName == "square")
		{
			return EUtilityCurve::Square;
		}
		if (InName == "step")
		{
			return EUtilityCurve::Step;
		}
		return EUtilityCurve::Linear;
	}
}

void UtilityInputs::Set(const std::string_view InName, const float InValue)
{
	for (auto& Entry : Values)
	{
		if (Entry.first == InName)
		{
			Entry.second = InValue;
			return;
		}
	}
	Values.PushBack({ std::string(InName), InValue });
}

float UtilityInputs::Get(const std::string_view InName) const
{
	for (const auto& Entry : Values)
	{
		if (Entry.first == InName)
		{
			return Entry.second;
		}
	}
	return 0.0f;
}

float UtilityTable::Evaluate(const UtilityConsideration& InConsideration, const float InValue)
{
	const float Range = InConsideration.Max - InConsideration.Min;
	const float Normalized = Range == 0.0f ? 0.0f : std::clamp((InValue - InConsideration.Min) / Range, 0.0f, 1.0f);
	switch (InConsideration.Curve)
	{
	case EUtilityCurve::Inverse:
		return 1.0f - Normalized;
	case EUtilityCurve::Square:
		return Normalized * Normalized;
	case EUtilityCurve::Step:
		return Normalized > 0.0f ? 1.0f : 0.0f;
	default:
		return Normalized;
	}
}

const TArray<UtilityAction>& UtilityTable::GetActions() const
{
	return Actions;
}

void UtilityTable::AddAction(UtilityAction InAction)
{
	Actions.PushBack(std::move(InAction));
}

TArray<UtilityScore> UtilityTable::Score(const UtilityInputs& InInputs) const
{
	TArray<UtilityScore> Result;
	for (const UtilityAction& Action : Actions)
	{
		UtilityScore Entry;
		Entry.Id = Action.Id;
		Entry.Score = Action.Bias;
		for (const UtilityConsideration& Consideration : Action.Considerations)
		{
			const float Share = Evaluate(Consideration, InInputs.Get(Consideration.Input));
			if (Consideration.bGate && Share <= 0.0f)
			{
				Entry.bAllowed = false;
			}
			Entry.Score += Consideration.Weight * Share;
		}
		Result.PushBack(std::move(Entry));
	}
	return Result;
}

std::string UtilityTable::Choose(const UtilityInputs& InInputs, const std::string_view InCurrent, const float InStickiness) const
{
	std::string Best;
	float BestScore = 0.0f;
	for (const UtilityScore& Entry : Score(InInputs))
	{
		if (!Entry.bAllowed)
		{
			continue;
		}
		const float Total = Entry.Score + (Entry.Id == InCurrent ? InStickiness : 0.0f);
		if (Best.empty() || Total > BestScore)
		{
			Best = Entry.Id;
			BestScore = Total;
		}
	}
	return Best;
}

std::string UtilityTable::Explain(const UtilityInputs& InInputs, const size_t InCount) const
{
	TArray<UtilityScore> Scores = Score(InInputs);
	std::stable_sort(Scores.begin(), Scores.end(), [](const UtilityScore& InLeft, const UtilityScore& InRight)
		{ return InLeft.bAllowed != InRight.bAllowed ? InLeft.bAllowed : InLeft.Score > InRight.Score; });
	std::string Text;
	for (size_t Index = 0; Index < Scores.Size() && Index < InCount; ++Index)
	{
		char Number[24];
		std::snprintf(Number, sizeof(Number), "%.2f", Scores[Index].Score);
		Text += (Index ? " > " : "") + Scores[Index].Id + " " + Number + (Scores[Index].bAllowed ? "" : " (gated)");
	}
	return Text;
}

UtilityTable UtilityTable::FromJson(const JsonValue& InValue)
{
	UtilityTable Table;
	const JsonValue& ActionList = InValue.Get("actions");
	if (!ActionList.IsArray())
	{
		return Table;
	}
	for (const JsonValue& ActionValue : ActionList.GetArray())
	{
		UtilityAction Action;
		Action.Id = ActionValue.GetString("id", "");
		Action.Bias = ActionValue.GetFloat("bias", 0.0f);
		const JsonValue& Inputs = ActionValue.Get("considerations");
		if (Inputs.IsArray())
		{
			for (const JsonValue& InputValue : Inputs.GetArray())
			{
				UtilityConsideration Consideration;
				Consideration.Input = InputValue.GetString("input", "");
				Consideration.Curve = ParseCurve(InputValue.GetString("curve", "linear"));
				Consideration.Min = InputValue.GetFloat("min", 0.0f);
				Consideration.Max = InputValue.GetFloat("max", 1.0f);
				Consideration.Weight = InputValue.GetFloat("weight", 1.0f);
				Consideration.bGate = InputValue.GetBool("gate", false);
				Action.Considerations.PushBack(std::move(Consideration));
			}
		}
		if (!Action.Id.empty())
		{
			Table.Actions.PushBack(std::move(Action));
		}
	}
	return Table;
}

JsonValue UtilityTable::ToJson() const
{
	JsonValue::Array ActionList;
	for (const UtilityAction& Action : Actions)
	{
		JsonValue::Array Inputs;
		for (const UtilityConsideration& Consideration : Action.Considerations)
		{
			JsonValue::Object InputObject;
			InputObject.InsertOrAssign("input", JsonValue(Consideration.Input));
			InputObject.InsertOrAssign("curve", JsonValue(CurveName(Consideration.Curve)));
			InputObject.InsertOrAssign("min", JsonValue(static_cast<double>(Consideration.Min)));
			InputObject.InsertOrAssign("max", JsonValue(static_cast<double>(Consideration.Max)));
			InputObject.InsertOrAssign("weight", JsonValue(static_cast<double>(Consideration.Weight)));
			if (Consideration.bGate)
			{
				InputObject.InsertOrAssign("gate", JsonValue(true));
			}
			Inputs.PushBack(JsonValue(std::move(InputObject)));
		}
		JsonValue::Object ActionObject;
		ActionObject.InsertOrAssign("id", JsonValue(Action.Id));
		ActionObject.InsertOrAssign("bias", JsonValue(static_cast<double>(Action.Bias)));
		ActionObject.InsertOrAssign("considerations", JsonValue(std::move(Inputs)));
		ActionList.PushBack(JsonValue(std::move(ActionObject)));
	}
	JsonValue::Object Root;
	Root.InsertOrAssign("actions", JsonValue(std::move(ActionList)));
	return JsonValue(std::move(Root));
}
} // namespace game::model
