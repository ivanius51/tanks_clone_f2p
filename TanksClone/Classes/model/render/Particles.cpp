#include "model/render/Particles.h"

#include <algorithm>
#include <cmath>
#include <string>
#include "model/base/Random.h"

namespace game::model
{
namespace
{
	constexpr float DegToRad{ 3.14159265f / 180.0f };
	constexpr float FadeShare{ 0.35f };
	constexpr float MaxSpinDeg{ 540.0f };
	/** Below this fall speed a bouncing particle stays down. */
	constexpr float RestSpeed{ 20.0f };

	ParticleRange ReadRange(const IConfigNode& InNode, const std::string_view InKey, const ParticleRange InDefault)
	{
		const IConfigNode* const Node = InNode.FindChild(InKey);
		if (!Node || Node->GetItemCount() < 2)
		{
			return InDefault;
		}
		return { static_cast<float>(Node->GetItem(0)->ReadNumber().value_or(InDefault.Min)), static_cast<float>(Node->GetItem(1)->ReadNumber().value_or(InDefault.Max)) };
	}

	EParticleShape ParseShape(const std::string& InName)
	{
		return InName == "shard" ? EParticleShape::Shard : InName == "streak" ? EParticleShape::Streak
													   : InName == "puff"	  ? EParticleShape::Puff
																			  : EParticleShape::Dot;
	}
}

ParticleDef ParticleDef::FromNode(const IConfigNode& InNode)
{
	ParticleDef Result;
	Result.Shape = ParseShape(InNode.GetValueOr("shape", "dot"));
	Result.Count = InNode.GetValueOr("count", Result.Count);
	if (const IConfigNode* const Colors = InNode.FindChild("colors"))
	{
		Result.ColorCount = std::clamp(static_cast<int>(Colors->GetItemCount()), 1, MaxColors);
		for (int Index = 0; Index < Result.ColorCount; ++Index)
		{
			const IConfigNode* const Entry = Colors->GetItem(static_cast<std::size_t>(Index));
			if (Entry && Entry->GetItemCount() >= 3)
			{
				const auto Channel = [Entry](const std::size_t InChannel)
				{
					return static_cast<std::uint8_t>(Entry->GetItem(InChannel)->ReadNumber().value_or(255.0));
				};
				Result.Colors[static_cast<std::size_t>(Index)] = Color(Channel(0), Channel(1), Channel(2));
			}
		}
	}
	Result.Opacity = InNode.GetValueOr("opacity", Result.Opacity);
	Result.Size = ReadRange(InNode, "size", Result.Size);
	Result.Life = ReadRange(InNode, "life", Result.Life);
	Result.Speed = ReadRange(InNode, "speed", Result.Speed);
	Result.Height = ReadRange(InNode, "height", Result.Height);
	Result.Rise = ReadRange(InNode, "rise", Result.Rise);
	Result.Gravity = InNode.GetValueOr("gravity", Result.Gravity);
	Result.Drag = InNode.GetValueOr("drag", Result.Drag);
	Result.Bounce = InNode.GetValueOr("bounce", Result.Bounce);
	Result.SpreadDeg = InNode.GetValueOr("spread", Result.SpreadDeg);
	Result.Grow = InNode.GetValueOr("grow", Result.Grow);
	Result.bGround = InNode.GetValueOr("ground", Result.bGround);
	return Result;
}

float Particle::GetAlpha() const
{
	const float Left{ std::clamp((Life - Age) / (Life * FadeShare), 0.0f, 1.0f) };
	return Opacity * Left;
}

void ParticleField::Add(const Particle& InParticle)
{
	if (Items.Size() < Capacity)
	{
		Items.PushBack(InParticle);
	}
}

void ParticleField::Burst(const ParticleDef& InDef, const Vec2f& InPosition, const Vec2f& InBack, const float InUnit, Random& InRandom)
{
	const bool bAimed{ (InBack.X != 0.0f || InBack.Y != 0.0f) && InDef.SpreadDeg < 180.0f };
	const float Heading{ bAimed ? std::atan2(InBack.Y, InBack.X) : 0.0f };
	const float Spread{ (bAimed ? InDef.SpreadDeg : 180.0f) * DegToRad };
	const auto Pick = [&InRandom](const ParticleRange InRange)
	{
		return InRange.Max > InRange.Min ? InRandom.Float(InRange.Min, InRange.Max) : InRange.Min;
	};
	for (int Index = 0; Index < InDef.Count; ++Index)
	{
		const float Angle{ Heading + InRandom.Float(-Spread, Spread) };
		const float Speed{ Pick(InDef.Speed) * InUnit };
		Particle Item;
		Item.Position = InPosition;
		Item.Velocity = Vec2f(std::cos(Angle) * Speed, std::sin(Angle) * Speed);
		Item.Height = Pick(InDef.Height) * InUnit;
		Item.Rise = Pick(InDef.Rise) * InUnit;
		Item.Gravity = InDef.Gravity * InUnit;
		Item.Drag = InDef.Drag;
		Item.Bounce = InDef.Bounce;
		Item.Size = Pick(InDef.Size) * InUnit;
		Item.Grow = InDef.Grow;
		Item.Angle = InRandom.Float(0.0f, 360.0f) * DegToRad;
		Item.Spin = InRandom.Float(-MaxSpinDeg, MaxSpinDeg) * DegToRad;
		Item.Life = std::max(0.05f, Pick(InDef.Life));
		Item.Opacity = InDef.Opacity;
		const int ColorIndex{ std::min(InDef.ColorCount - 1, static_cast<int>(InRandom.Float(0.0f, static_cast<float>(InDef.ColorCount)))) };
		Item.Tint = InDef.Colors[static_cast<std::size_t>(std::max(0, ColorIndex))];
		Item.Shape = InDef.Shape;
		Item.bGround = InDef.bGround;
		Add(Item);
	}
}

void ParticleField::Tick(const float InDelta)
{
	std::size_t Kept{ 0 };
	for (std::size_t Index = 0; Index < Items.Size(); ++Index)
	{
		Particle Item{ Items[Index] };
		Item.Age += InDelta;
		if (Item.Age >= Item.Life)
		{
			continue;
		}
		if (!Item.bLanded)
		{
			const float Keep{ std::max(0.0f, 1.0f - Item.Drag * InDelta) };
			Item.Velocity = Item.Velocity * Keep;
			const float Sway{ Item.Sway != 0.0f ? std::sin(Item.Age * 2.2f + Item.Angle) * Item.Sway : 0.0f };
			Item.Position = Item.Position + Vec2f(Item.Velocity.X + Sway, Item.Velocity.Y) * InDelta;
			Item.Rise -= Item.Gravity * InDelta;
			Item.Height += Item.Rise * InDelta;
			Item.Angle += Item.Spin * InDelta;
			if (Item.Height <= 0.0f && Item.Rise < 0.0f)
			{
				Item.Height = 0.0f;
				if (Item.Bounce > 0.0f && -Item.Rise > RestSpeed)
				{
					Item.Rise = -Item.Rise * Item.Bounce;
					Item.Velocity = Item.Velocity * 0.6f;
				}
				else
				{
					Item.bLanded = true;
					if (Item.Linger >= 0.0f)
					{
						Item.Life = std::min(Item.Life, Item.Age + Item.Linger);
					}
				}
			}
		}
		Items[Kept++] = Item;
	}
	Items.Resize(Kept);
}
} // namespace game::model
