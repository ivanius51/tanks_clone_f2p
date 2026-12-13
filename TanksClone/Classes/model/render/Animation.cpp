#include "model/render/Animation.h"
#include "templates/TContainers.h"

#include <algorithm>
#include <array>
#include <cmath>
#include "model/base/ConfigNode.h"
#include "model/base/MathTypes.h"

namespace game::model
{

namespace
{
	constexpr float BackOvershoot{ 1.70158f };

	float BounceOut(float InProgress)
	{
		constexpr float AmplitudeScale{ 7.5625f };
		constexpr float SegmentWidth{ 2.75f };
		if (InProgress < 1.0f / SegmentWidth)
		{
			return AmplitudeScale * InProgress * InProgress;
		}
		if (InProgress < 2.0f / SegmentWidth)
		{
			InProgress -= 1.5f / SegmentWidth;
			return AmplitudeScale * InProgress * InProgress + 0.75f;
		}
		if (InProgress < 2.5f / SegmentWidth)
		{
			InProgress -= 2.25f / SegmentWidth;
			return AmplitudeScale * InProgress * InProgress + 0.9375f;
		}
		InProgress -= 2.625f / SegmentWidth;
		return AmplitudeScale * InProgress * InProgress + 0.984375f;
	}

	float Identity(const AnimProperty InProperty)
	{
		return InProperty == AnimProperty::Alpha || InProperty == AnimProperty::Scale || InProperty == AnimProperty::ScaleX || InProperty == AnimProperty::ScaleY ? 1.0f : 0.0f;
	}
} // namespace

bool EnumFromName(const std::string_view InName, Easing& OutEasing)
{
	struct NamedEasing
	{
		std::string_view Name;
		Easing Value;
	};
	static constexpr std::array<NamedEasing, 14> Easings{ {
		{ "linear", Easing::Linear },
		{ "in", Easing::In },
		{ "out", Easing::Out },
		{ "in_out", Easing::InOut },
		{ "back_in", Easing::BackIn },
		{ "back_out", Easing::BackOut },
		{ "back_in_out", Easing::BackInOut },
		{ "sine_in", Easing::SineIn },
		{ "sine_out", Easing::SineOut },
		{ "sine_in_out", Easing::SineInOut },
		{ "bounce_in", Easing::BounceIn },
		{ "bounce_out", Easing::BounceOut },
		{ "bounce_in_out", Easing::BounceInOut },
		{ "elastic_out", Easing::ElasticOut },
	} };
	for (const NamedEasing& Entry : Easings)
	{
		if (Entry.Name == InName)
		{
			OutEasing = Entry.Value;
			return true;
		}
	}
	return false;
}

bool EnumFromName(const std::string_view InName, AnimProperty& OutProperty)
{
	if (InName == "alpha")
	{
		OutProperty = AnimProperty::Alpha;
		return true;
	}
	if (InName == "scale")
	{
		OutProperty = AnimProperty::Scale;
		return true;
	}
	if (InName == "scale_x")
	{
		OutProperty = AnimProperty::ScaleX;
		return true;
	}
	if (InName == "scale_y")
	{
		OutProperty = AnimProperty::ScaleY;
		return true;
	}
	if (InName == "rotation")
	{
		OutProperty = AnimProperty::Rotation;
		return true;
	}
	if (InName == "move_x")
	{
		OutProperty = AnimProperty::MoveX;
		return true;
	}
	if (InName == "move_y")
	{
		OutProperty = AnimProperty::MoveY;
		return true;
	}
	return false;
}

std::string_view NameOf(const Easing InEasing)
{
	static constexpr std::array<std::string_view, 14> EasingNames{
		"linear", "in", "out", "in_out", "back_in", "back_out", "back_in_out",
		"sine_in", "sine_out", "sine_in_out", "bounce_in", "bounce_out", "bounce_in_out", "elastic_out"
	};
	static_assert(static_cast<size_t>(Easing::ElasticOut) + 1 == 14, "the names follow the enum order");
	return EasingNames[static_cast<size_t>(InEasing)];
}

float ApplyEasing(const Easing InEasing, const float InTime)
{
	const float ClampedTime{ std::clamp(InTime, 0.0f, 1.0f) };
	constexpr float BackInOutOvershoot{ BackOvershoot * 1.525f };
	switch (InEasing)
	{
	case Easing::In:
		return ClampedTime * ClampedTime;
	case Easing::Out:
	{
		const float Remaining{ 1.0f - ClampedTime };
		return 1.0f - Remaining * Remaining;
	}
	case Easing::InOut:
	{
		if (ClampedTime < 0.5f)
		{
			return 2.0f * ClampedTime * ClampedTime;
		}
		const float Remaining{ 1.0f - ClampedTime };
		return 1.0f - 2.0f * Remaining * Remaining;
	}
	case Easing::BackIn:
		return (BackOvershoot + 1.0f) * ClampedTime * ClampedTime * ClampedTime - BackOvershoot * ClampedTime * ClampedTime;
	case Easing::BackOut:
	{
		const float ShiftedTime{ ClampedTime - 1.0f };
		return 1.0f + (BackOvershoot + 1.0f) * ShiftedTime * ShiftedTime * ShiftedTime + BackOvershoot * ShiftedTime * ShiftedTime;
	}
	case Easing::BackInOut:
	{
		if (ClampedTime < 0.5f)
		{
			const float ScaledTime{ 2.0f * ClampedTime };
			return (ScaledTime * ScaledTime * ((BackInOutOvershoot + 1.0f) * ScaledTime - BackInOutOvershoot)) / 2.0f;
		}
		const float ShiftedScaledTime{ 2.0f * ClampedTime - 2.0f };
		return (ShiftedScaledTime * ShiftedScaledTime * ((BackInOutOvershoot + 1.0f) * ShiftedScaledTime + BackInOutOvershoot) + 2.0f) / 2.0f;
	}
	case Easing::SineIn:
		return 1.0f - std::cos(ClampedTime * Pi / 2.0f);
	case Easing::SineOut:
		return std::sin(ClampedTime * Pi / 2.0f);
	case Easing::SineInOut:
		return -(std::cos(Pi * ClampedTime) - 1.0f) / 2.0f;
	case Easing::BounceIn:
		return 1.0f - BounceOut(1.0f - ClampedTime);
	case Easing::BounceOut:
		return BounceOut(ClampedTime);
	case Easing::BounceInOut:
		if (ClampedTime < 0.5f)
		{
			return (1.0f - BounceOut(1.0f - 2.0f * ClampedTime)) / 2.0f;
		}
		return (1.0f + BounceOut(2.0f * ClampedTime - 1.0f)) / 2.0f;
	case Easing::ElasticOut:
		if (ClampedTime <= 0.0f || ClampedTime >= 1.0f)
		{
			return ClampedTime;
		}
		return std::pow(2.0f, -10.0f * ClampedTime) * std::sin((ClampedTime * 10.0f - 0.75f) * (2.0f * Pi / 3.0f)) + 1.0f;
	default:
		return ClampedTime;
	}
}

bool AnimStep::FromConfig(const IConfigNode& InNode)
{
	if (!InNode.TryRead("property", Property))
	{
		return false;
	}
	bHasFrom = InNode.TryRead("from", From);
	InNode.TryRead("to", To);
	InNode.TryRead("delay", Delay);
	InNode.TryRead("duration", Duration);
	InNode.TryRead("easing", Ease);
	Delay = std::max(Delay, 0.0f);
	Duration = std::max(Duration, 0.0f);
	return true;
}

AnimationDef AnimationDef::FromConfig(const IConfigNode& InNode, const std::string& InId, TArray<std::string>& OutMissing)
{
	AnimationDef Definition;
	Definition.Id = InId;
	InNode.TryRead("sequence", Definition.bSequence);
	InNode.TryRead("loop", Definition.bLoop);
	InNode.TryRead("ping_pong", Definition.bPingPong);
	const IConfigNode* const StepsNode = InNode.FindChild("steps");
	for (std::size_t StepIndex = 0; StepsNode && StepIndex < StepsNode->GetItemCount(); ++StepIndex)
	{
		AnimStep Step;
		if (Step.FromConfig(*StepsNode->GetItem(StepIndex)))
		{
			Definition.Steps.PushBack(Step);
		}
		else
		{
			OutMissing.PushBack(InId + ".steps[" + std::to_string(StepIndex) + "].property");
		}
	}
	return Definition;
}

AnimationPlayer::AnimationPlayer(const AnimationDef& InDef)
	: bLoop(InDef.bLoop)
	, bPingPong(InDef.bLoop && InDef.bPingPong)
{
	std::array<float, 7> LastValues{};
	std::array<bool, 7> bHasLastValue{};
	float SequenceCursor{ 0.0f };
	for (const AnimStep& StepDef : InDef.Steps)
	{
		Resolved ResolvedStep;
		ResolvedStep.Step = StepDef;
		ResolvedStep.Start = InDef.bSequence ? SequenceCursor + StepDef.Delay : StepDef.Delay;
		const std::size_t PropertySlot{ static_cast<std::size_t>(StepDef.Property) };
		if (!StepDef.bHasFrom)
		{
			ResolvedStep.Step.From = bHasLastValue[PropertySlot] ? LastValues[PropertySlot] : Identity(StepDef.Property);
			ResolvedStep.Step.bHasFrom = true;
		}
		LastValues[PropertySlot] = StepDef.To;
		bHasLastValue[PropertySlot] = true;
		const float StepEnd{ ResolvedStep.Start + StepDef.Duration };
		SequenceCursor = StepEnd;
		Total = std::max(Total, StepEnd);
		Steps.PushBack(ResolvedStep);
	}
}

void AnimationPlayer::Advance(const float InDelta)
{
	Time += std::max(InDelta, 0.0f);
	if (!bLoop && Time > Total)
	{
		Time = Total;
	}
}

void AnimationPlayer::Restart()
{
	Time = 0.0f;
}

bool AnimationPlayer::IsFinished() const
{
	return !bLoop && Time >= Total;
}

float AnimationPlayer::GetTime() const
{
	return Time;
}

float AnimationPlayer::GetTotalTime() const
{
	return Total;
}

float AnimationPlayer::LocalTime() const
{
	if (!bLoop || Total <= 0.0f)
	{
		return Time;
	}
	if (bPingPong)
	{
		const float CyclePhase{ std::fmod(Time, 2.0f * Total) };
		return CyclePhase <= Total ? CyclePhase : 2.0f * Total - CyclePhase;
	}
	return std::fmod(Time, Total);
}

void AnimationPlayer::Apply(AnimationValues& OutValues, const AnimProperty InProperty, const float InValue)
{
	switch (InProperty)
	{
	case AnimProperty::Alpha:
		OutValues.Alpha = InValue;
		break;
	case AnimProperty::Scale:
		OutValues.ScaleX = OutValues.ScaleY = InValue;
		break;
	case AnimProperty::ScaleX:
		OutValues.ScaleX = InValue;
		break;
	case AnimProperty::ScaleY:
		OutValues.ScaleY = InValue;
		break;
	case AnimProperty::Rotation:
		OutValues.Rotation = InValue;
		break;
	case AnimProperty::MoveX:
		OutValues.MoveX = InValue;
		break;
	case AnimProperty::MoveY:
		OutValues.MoveY = InValue;
		break;
	}
}

AnimationValues AnimationPlayer::Sample() const
{
	AnimationValues SampledValues;
	const float CurrentTime{ LocalTime() };
	for (const Resolved& ResolvedStep : Steps)
	{
		if (CurrentTime < ResolvedStep.Start)
		{
			continue;
		}
		const float StepProgress{ ResolvedStep.Step.Duration > 0.0f ? (CurrentTime - ResolvedStep.Start) / ResolvedStep.Step.Duration : 1.0f };
		const float EasedProgress{ ApplyEasing(ResolvedStep.Step.Ease, StepProgress) };
		const float InterpolatedValue{ ResolvedStep.Step.From + (ResolvedStep.Step.To - ResolvedStep.Step.From) * EasedProgress };
		Apply(SampledValues, ResolvedStep.Step.Property, InterpolatedValue);
	}
	return SampledValues;
}

} // namespace game::model