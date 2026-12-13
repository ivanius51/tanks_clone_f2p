#include "model/ai/UtilityTable.h"

#include <algorithm>
#include <cmath>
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
		case EUtilityCurve::Logistic:
			return "logistic";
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
		if (InName == "logistic")
		{
			return EUtilityCurve::Logistic;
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

bool UtilityInputs::Has(const std::string_view InName) const
{
	for (const auto& Entry : Values)
	{
		if (Entry.first == InName)
		{
			return true;
		}
	}
	return false;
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
	const float Range{ InConsideration.Max - InConsideration.Min };
	const float Normalized{ Range == 0.0f ? 0.0f : std::clamp((InValue - InConsideration.Min) / Range, 0.0f, 1.0f) };
	float Share{ Normalized };
	switch (InConsideration.Curve)
	{
	case EUtilityCurve::Inverse:
		Share = 1.0f - Normalized;
		break;
	case EUtilityCurve::Square:
		Share = Normalized * Normalized;
		break;
	case EUtilityCurve::Step:
		Share = Normalized > 0.0f ? 1.0f : 0.0f;
		break;
	case EUtilityCurve::Logistic:
		Share = 1.0f / (1.0f + std::exp(-InConsideration.Slope * (Normalized - InConsideration.Mid)));
		break;
	default:
		break;
	}
	return InConsideration.Exponent == 1.0f ? Share : std::pow(Share, InConsideration.Exponent);
}

float UtilityTable::GetStickiness(const float InFallback) const
{
	return Stickiness >= 0.0f ? Stickiness : InFallback;
}

TArray<std::string> UtilityTable::FindMissingInputs(const UtilityInputs& InInputs) const
{
	TArray<std::string> Missing;
	for (const UtilityAction& Action : Actions)
	{
		for (const UtilityConsideration& Consideration : Action.Considerations)
		{
			if (!InInputs.Has(Consideration.Input) && std::find(Missing.begin(), Missing.end(), Consideration.Input) == Missing.end())
			{
				Missing.PushBack(Consideration.Input);
			}
		}
	}
	return Missing;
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
			const float Share{ Evaluate(Consideration, InInputs.Get(Consideration.Input)) };
			if (Consideration.bGate && Share <= 0.0f)
			{
				Entry.bAllowed = false;
			}
			if (Action.Combine == EUtilityCombine::Multiply)
			{
				Entry.Score *= std::clamp(1.0f - Consideration.Weight * (1.0f - Share), 0.0f, 1.0f);
				continue;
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
	float BestScore{ 0.0f };
	for (const UtilityScore& Entry : Score(InInputs))
	{
		if (!Entry.bAllowed)
		{
			continue;
		}
		const float Total{ Entry.Score + (Entry.Id == InCurrent ? InStickiness : 0.0f) };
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
	TArray<UtilityScore> Scores{ Score(InInputs) };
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
	Table.Stickiness = InValue.GetFloat("stickiness", -1.0f);
	const JsonValue& ActionList{ InValue.Get("actions") };
	if (!ActionList.IsArray())
	{
		return Table;
	}
	for (const JsonValue& ActionValue : ActionList.GetArray())
	{
		UtilityAction Action;
		Action.Id = ActionValue.GetString("id", "");
		Action.Bias = ActionValue.GetFloat("bias", 0.0f);
		Action.Combine = ActionValue.GetString("combine", "add") == "multiply" ? EUtilityCombine::Multiply : EUtilityCombine::Add;
		const JsonValue& Inputs{ ActionValue.Get("considerations") };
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
				Consideration.Exponent = InputValue.GetFloat("exponent", 1.0f);
				Consideration.Mid = InputValue.GetFloat("mid", 0.5f);
				Consideration.Slope = InputValue.GetFloat("slope", 10.0f);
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
			if (Consideration.Exponent != 1.0f)
			{
				InputObject.InsertOrAssign("exponent", JsonValue(static_cast<double>(Consideration.Exponent)));
			}
			if (Consideration.Curve == EUtilityCurve::Logistic)
			{
				InputObject.InsertOrAssign("mid", JsonValue(static_cast<double>(Consideration.Mid)));
				InputObject.InsertOrAssign("slope", JsonValue(static_cast<double>(Consideration.Slope)));
			}
			if (Consideration.bGate)
			{
				InputObject.InsertOrAssign("gate", JsonValue(true));
			}
			Inputs.PushBack(JsonValue(std::move(InputObject)));
		}
		JsonValue::Object ActionObject;
		ActionObject.InsertOrAssign("id", JsonValue(Action.Id));
		ActionObject.InsertOrAssign("bias", JsonValue(static_cast<double>(Action.Bias)));
		if (Action.Combine == EUtilityCombine::Multiply)
		{
			ActionObject.InsertOrAssign("combine", JsonValue("multiply"));
		}
		ActionObject.InsertOrAssign("considerations", JsonValue(std::move(Inputs)));
		ActionList.PushBack(JsonValue(std::move(ActionObject)));
	}
	JsonValue::Object Root;
	Root.InsertOrAssign("actions", JsonValue(std::move(ActionList)));
	if (Stickiness >= 0.0f)
	{
		Root.InsertOrAssign("stickiness", JsonValue(static_cast<double>(Stickiness)));
	}
	return JsonValue(std::move(Root));
}
} // namespace game::model
