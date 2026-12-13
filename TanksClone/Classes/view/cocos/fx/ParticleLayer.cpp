#include "view/cocos/fx/ParticleLayer.h"

#include <algorithm>
#include <cmath>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "services/ResourceManager.h"
#include "ui/CocosConvert.h"
#include "ui/RenderOrder.h"
#include "model/base/Random.h"

namespace game::view::cocos
{
namespace
{
	/** Share of a height that shows up the screen under the camera's tilt. */
	constexpr float HeightOnScreen{ 0.7f };
	/** What is higher is nearer to the camera and so a little bigger. */
	constexpr float GrowPerTileHeight{ 0.12f };
	constexpr float ShadowOpacity{ 0.35f };
	constexpr float StreakSeconds{ 0.045f };
	/** A long stutter must not drop a wall of snow at once. */
	constexpr float MaxStep{ 0.1f };
	constexpr unsigned PuffSegments{ 24 };

	ParticleLayer* GCurrent{ nullptr };

	cocos2d::Color4F Paint(const model::Color& InColor, const float InAlpha)
	{
		return cocos2d::Color4F(InColor.R / 255.0f, InColor.G / 255.0f, InColor.B / 255.0f, InAlpha);
	}

	void DrawShard(cocos2d::DrawNode& InNode, const cocos2d::Vec2& InCentre, const float InSize, const float InAngle, const cocos2d::Color4F& InColor)
	{
		const cocos2d::Vec2 Along(std::cos(InAngle) * InSize, std::sin(InAngle) * InSize);
		const cocos2d::Vec2 Across(-Along.y * 0.65f, Along.x * 0.65f);
		cocos2d::Vec2 Corners[4] = { InCentre + Along, InCentre + Across, InCentre - Along * 0.8f, InCentre - Across };
		InNode.drawSolidPoly(Corners, 4, InColor);
	}
}

ParticleLayer* ParticleLayer::Create(cocos2d::Node& InWorld, const cocos2d::Size& InArea, const std::string& InTileset)
{
	auto* const Layer = new (std::nothrow) ParticleLayer();
	if (Layer && Layer->InitLayer(InWorld, InArea, InTileset))
	{
		Layer->autorelease();
		InWorld.addChild(Layer, view::cocos::GetZOrder(model::RenderLayer::EffectsTop));
		return Layer;
	}
	delete Layer;
	return nullptr;
}

ParticleLayer* ParticleLayer::GetCurrent()
{
	return GCurrent;
}

bool ParticleLayer::InitLayer(cocos2d::Node& InWorld, const cocos2d::Size& InArea, const std::string& InTileset)
{
	if (!Node::init())
	{
		return false;
	}
	Area = InArea;
	Marks = cocos2d::DrawNode::create();
	InWorld.addChild(Marks, view::cocos::GetZOrder(model::RenderLayer::Debris));
	Air = cocos2d::DrawNode::create();
	addChild(Air);
	LoadWeather(InTileset);
	// The weather is already falling when the level opens.
	for (int Step = 0; Step < 90; ++Step)
	{
		SpawnWeather(MaxStep);
		Field.Tick(MaxStep);
	}
	Redraw();
	scheduleUpdate();
	return true;
}

void ParticleLayer::LoadWeather(const std::string& InTileset)
{
	const FPersistentString Path{ GameContext::Get<ResourceManager>().ResolvePath(ids::configs::Weather, model::ResourceKind::Config) };
	const model::IConfigNode* const Kinds = GameContext::Get<ConfigReader>().GetConfig(Path).FindChild(InTileset);
	for (std::size_t Index = 0; Kinds && Index < Kinds->GetItemCount(); ++Index)
	{
		const model::IConfigNode& Node{ *Kinds->GetItem(Index) };
		WeatherKind Kind;
		Kind.Def = model::ParticleDef::FromNode(Node);
		Kind.Def.Count = 1;
		Kind.Rate = Node.GetValueOr("per_tile", Kind.Rate);
		Kind.Wind = model::Vec2f(Node.GetValueOr("wind_x", 0.0f), Node.GetValueOr("wind_y", 0.0f));
		Kind.Sway = Node.GetValueOr("sway", Kind.Sway);
		Kind.Linger = Node.GetValueOr("linger", Kind.Linger);
		Weather.PushBack(Kind);
	}
}

void ParticleLayer::SpawnWeather(const float InDelta)
{
	model::Random& Random{ model::VisualRandom() };
	const float Tiles{ Area.width * Area.height / (TileSize * TileSize) };
	for (WeatherKind& Kind : Weather)
	{
		for (Kind.Owed += Kind.Rate * Tiles * InDelta; Kind.Owed >= 1.0f; Kind.Owed -= 1.0f)
		{
			const model::ParticleDef& Def{ Kind.Def };
			model::Particle Item;
			Item.Position = model::Vec2f(Random.Float(0.0f, Area.width), Random.Float(0.0f, Area.height));
			Item.Velocity = Kind.Wind * TileSize;
			Item.Height = Random.Float(Def.Height.Min, Def.Height.Max) * TileSize;
			Item.Rise = Random.Float(Def.Rise.Min, Def.Rise.Max) * TileSize;
			Item.Sway = Kind.Sway * TileSize;
			Item.Size = Random.Float(Def.Size.Min, Def.Size.Max) * TileSize;
			Item.Angle = Random.Float(0.0f, 6.28f);
			Item.Spin = Def.Shape == model::EParticleShape::Shard ? Random.Float(-3.0f, 3.0f) : 0.0f;
			Item.Life = Random.Float(Def.Life.Min, Def.Life.Max);
			Item.Linger = Kind.Linger;
			Item.Opacity = Def.Opacity;
			Item.Tint = Def.Colors[static_cast<std::size_t>(std::min(Def.ColorCount - 1, static_cast<int>(Random.Float(0.0f, static_cast<float>(Def.ColorCount)))))];
			Item.Shape = Def.Shape;
			Field.Add(Item);
		}
	}
}

void ParticleLayer::Burst(const model::IConfigNode& InNode, const cocos2d::Vec2& InPosition, const cocos2d::Vec2& InShotDirection)
{
	const cocos2d::Vec2 Back{ InShotDirection.isZero() ? cocos2d::Vec2::ZERO : -InShotDirection.getNormalized() };
	for (std::size_t Index = 0; Index < InNode.GetItemCount(); ++Index)
	{
		Field.Burst(model::ParticleDef::FromNode(*InNode.GetItem(Index)), view::cocos::FromCocos(InPosition), view::cocos::FromCocos(Back), TileSize,
			model::VisualRandom());
	}
}

void ParticleLayer::update(const float InDelta)
{
	const float Step{ std::min(InDelta, MaxStep) };
	SpawnWeather(Step);
	Field.Tick(Step);
	Redraw();
}

void ParticleLayer::Redraw()
{
	Marks->clear();
	Air->clear();
	for (const model::Particle& Item : Field.GetItems())
	{
		const float Alpha{ Item.GetAlpha() };
		const float Size{ Item.GetSize() * (1.0f + GrowPerTileHeight * Item.Height / TileSize) };
		const cocos2d::Vec2 Foot(Item.Position.X, Item.Position.Y);
		const cocos2d::Vec2 At{ Foot + cocos2d::Vec2(0.0f, Item.Height * HeightOnScreen) };
		cocos2d::DrawNode& Node{ Item.bGround ? *Marks : *Air };
		const cocos2d::Color4F Color{ Paint(Item.Tint, Alpha) };
		switch (Item.Shape)
		{
		case model::EParticleShape::Shard:
			if (Item.Height > 0.0f)
			{
				DrawShard(Node, Foot, Size, Item.Angle, cocos2d::Color4F(0.0f, 0.0f, 0.0f, Alpha * ShadowOpacity));
			}
			DrawShard(Node, At, Size, Item.Angle, Color);
			break;
		case model::EParticleShape::Streak:
		{
			const cocos2d::Vec2 Move(Item.Velocity.X, Item.Velocity.Y + Item.Rise * HeightOnScreen);
			Node.drawSegment(At - Move * StreakSeconds, At, std::max(0.5f, Size * 0.5f), Color);
			break;
		}
		case model::EParticleShape::Puff:
			// nested discs of growing strength: a soft falloff, no hard rim
			Node.drawSolidCircle(At, Size, Item.Angle, PuffSegments, cocos2d::Color4F(Color.r, Color.g, Color.b, Color.a * 0.22f));
			Node.drawSolidCircle(At, Size * 0.75f, Item.Angle, PuffSegments, cocos2d::Color4F(Color.r, Color.g, Color.b, Color.a * 0.22f));
			Node.drawSolidCircle(At, Size * 0.5f, Item.Angle, PuffSegments, cocos2d::Color4F(Color.r, Color.g, Color.b, Color.a * 0.22f));
			break;
		case model::EParticleShape::Dot:
			Node.drawDot(At, Size, Color);
			break;
		}
	}
}

void ParticleLayer::onEnter()
{
	Node::onEnter();
	GCurrent = this;
}

void ParticleLayer::onExit()
{
	if (GCurrent == this)
	{
		GCurrent = nullptr;
	}
	Node::onExit();
}
} // namespace game::view::cocos
