#include "view/cocos/fx/BattleLightLayer.h"

#include <algorithm>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "services/ConfigRefs.h"
#include "game/ObjectsFactory.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "model/base/ConfigNode.h"
#include "core/ConfigReader.h"
#include "core/ResourceIds.h"
#include "services/DepthLook.h"
#include "services/ResourceManager.h"
#include "view/cocos/FrameLookup.h"
#include "view/cocos/fx/SpriteLight.h"
#include "ui/RenderOrder.h"

namespace game::view::cocos
{
namespace
{
	constexpr const char* PoolFrame = "lamp_glow";

	cocos2d::Color4F Paint(const model::Color& InColor, const float InAlpha)
	{
		return cocos2d::Color4F(InColor.R / 255.0f, InColor.G / 255.0f, InColor.B / 255.0f, InAlpha);
	}
}

BattleLightSettings BattleLightSettings::Load()
{
	BattleLightSettings Result;
	if (const model::IConfigNode* const Node = config_refs::FindChild(ids::configs::DepthLook, "trail"))
	{
		Result.TrailTiles = Node->GetValueOr("length_tiles", Result.TrailTiles);
		Result.TrailWidth = Node->GetValueOr("width", Result.TrailWidth);
		Result.TrailSlowBoost = Node->GetValueOr("slow_boost", Result.TrailSlowBoost);
		Node->TryRead("player_color", Result.PlayerTrail);
		Node->TryRead("enemy_color", Result.EnemyTrail);
	}
	if (const model::IConfigNode* const Node = config_refs::FindChild(ids::configs::DepthLook, "dynamic_light"))
	{
		Result.MaxLights = Node->GetValueOr("max_lights", Result.MaxLights);
		Result.BulletRadiusTiles = Node->GetValueOr("bullet_radius_tiles", Result.BulletRadiusTiles);
		Result.BulletIntensity = Node->GetValueOr("bullet_intensity", Result.BulletIntensity);
		Result.bTankShadows = Node->GetValueOr("tank_shadows", Result.bTankShadows);
	}
	return Result;
}

bool BattleLightLayer::DrawsFlashes()
{
	return GameContext::Get<SpriteLight>().IsEnabled() && BattleLightSettings::Load().MaxLights > 0;
}

void BattleLightLayer::Attach(cocos2d::Node& InWorld)
{
	Settings = BattleLightSettings::Load();
	World = &InWorld;
	GameContext::Get<SpriteLight>().ClearFlashes();
	Pools.Clear();
	Trails.Clear();
	Lights = cocos2d::Node::create();
	InWorld.addChild(Lights, view::cocos::GetZOrder(model::RenderLayer::Debris));
	TrailDraw = cocos2d::DrawNode::create();
	TrailDraw->setBlendFunc(cocos2d::BlendFunc::ADDITIVE);
	InWorld.addChild(TrailDraw, view::cocos::GetZOrder(model::RenderLayer::Effects));
}

void BattleLightLayer::Update(const float InWorldTimeScale)
{
	if (!World)
	{
		return;
	}
	GameContext::Get<SpriteLight>().UpdateFlashes();
	TArray<FSource> Sources;
	UpdateTrails(InWorldTimeScale, Sources);
	UpdateLights(Sources);
}

void BattleLightLayer::UpdateTrails(const float InWorldTimeScale, TArray<FSource>& OutSources)
{
	for (FTrail& Entry : Trails)
	{
		Entry.bSeen = false;
	}
	GameContext::Get<ObjectsFactory>().ForEachObject(EObjectType::Bullet, [this](const FGameObjectHandle& InObject)
		{
		if (!InObject->GetVisual() || InObject->IsDestroying())
		{
			return;
		}
		FTrail* Found{ nullptr };
		for (FTrail& Entry : Trails)
		{
			if (Entry.Bullet == InObject.Get())
			{
				Found = &Entry;
				break;
			}
		}
		if (!Found)
		{
			Trails.PushBack({ InObject.Get(), model::BulletTrail(), false });
			Found = &Trails[Trails.Size() - 1];
		}
		Found->bSeen = true;
		Found->Trail.Add(InObject->GetPosition(), Settings.TrailTiles * TileSize, TileSize * 2.0f); });
	Trails.Erase(std::remove_if(Trails.begin(), Trails.end(), [](const FTrail& InEntry)
					 { return !InEntry.bSeen; }),
		Trails.end());

	TrailDraw->clear();
	const float Boost{ InWorldTimeScale < 1.0f ? Settings.TrailSlowBoost : 1.0f };
	GameContext::Get<ObjectsFactory>().ForEachObject(EObjectType::Bullet, [this, Boost, &OutSources](const FGameObjectHandle& InObject)
		{
		for (const FTrail& Entry : Trails)
		{
			const TArray<model::Vec2f>& Points{ Entry.Trail.GetPoints() };
			// A bullet that never moved is a mine: no trail and no light.
			if (Entry.Bullet != InObject.Get() || Points.Size() < 2)
			{
				continue;
			}
			const bool bPlayerSide{ InObject->GetTeam() == ETeam::Player };
			const model::Color Tint{ bPlayerSide ? Settings.PlayerTrail : Settings.EnemyTrail };
			for (size_t Index = 1; Index < Points.Size(); ++Index)
			{
				const float Fade{ 1.0f - static_cast<float>(Index - 1) / static_cast<float>(Points.Size() - 1) };
				const model::Vec2f From{ Points[Index - 1] };
				const model::Vec2f To{ Points[Index] };
				// Two halves, so a single long piece still tapers.
				const cocos2d::Vec2 Middle((From.X + To.X) * 0.5f, (From.Y + To.Y) * 0.5f);
				TrailDraw->drawSegment(cocos2d::Vec2(From.X, From.Y), Middle, Settings.TrailWidth * Boost * Fade, Paint(Tint, std::min(1.0f, 0.65f * Boost) * Fade));
				TrailDraw->drawSegment(Middle, cocos2d::Vec2(To.X, To.Y), Settings.TrailWidth * Boost * 0.6f * Fade, Paint(Tint, std::min(1.0f, 0.4f * Boost) * Fade));
			}
			OutSources.PushBack({ Points[0], Settings.BulletRadiusTiles * TileSize, Settings.BulletIntensity, Tint });
		} });
}

void BattleLightLayer::UpdateLights(TArray<FSource>& InOutSources)
{
	SpriteLight& Light{ GameContext::Get<SpriteLight>() };
	const bool bOn{ Light.IsEnabled() && Settings.MaxLights > 0 };
	Lights->setVisible(bOn);
	if (!bOn)
	{
		return;
	}
	// Flashes come first: they are the brightest and must not be pushed out by bullets.
	TArray<FSource> Sources;
	const model::PointLights& Flashes{ Light.GetFlashes() };
	for (int Index = 0; Index < Flashes.GetCount(); ++Index)
	{
		const model::PointLights::FLight& Flash{ Flashes.Get(Index) };
		const cocos2d::Vec2 Centre{ World->convertToNodeSpace(cocos2d::Vec2(Flash.Position.X, Flash.Position.Y)) };
		const cocos2d::Vec2 Edge{ World->convertToNodeSpace(cocos2d::Vec2(Flash.Position.X + Flash.RadiusPx, Flash.Position.Y)) };
		Sources.PushBack({ { Centre.x, Centre.y }, Centre.distance(Edge), Flashes.GetStrength(Index), Flash.Def.Tint });
	}
	Sources.Insert(Sources.end(), InOutSources.begin(), InOutSources.end());

	const size_t Count{ std::min(Sources.Size(), static_cast<size_t>(Settings.MaxLights)) };
	if (Count > 0)
	{
		CollectBlocks();
	}
	while (Pools.Size() < Count && AddPool())
	{
	}
	for (size_t Index = 0; Index < Pools.Size(); ++Index)
	{
		FPool& Pool{ Pools[Index] };
		const bool bUsed{ Index < Count };
		Pool.Clip->setVisible(bUsed);
		if (!bUsed)
		{
			continue;
		}
		const FSource& Source{ Sources[Index] };
		Pool.Light->setPosition(Source.Position.X, Source.Position.Y);
		Pool.Light->setScale(Source.Radius * 2.0f / Pool.Light->getContentSize().width);
		const auto Channel = [&Source](const std::uint8_t InValue)
		{
			return static_cast<GLubyte>(std::clamp(InValue * Source.Strength, 0.0f, 255.0f));
		};
		Pool.Light->setColor(cocos2d::Color3B(Channel(Source.Tint.R), Channel(Source.Tint.G), Channel(Source.Tint.B)));

		Quads.Clear();
		for (const model::RectF& Block : Blocks)
		{
			model::AppendShadowQuads(Source.Position, Source.Radius, Block, Quads);
		}
		Pool.Shadows->clear();
		for (const model::ShadowQuad& Quad : Quads)
		{
			cocos2d::Vec2 Corners[4];
			for (int Corner = 0; Corner < 4; ++Corner)
			{
				Corners[Corner] = cocos2d::Vec2(Quad.Points[Corner].X, Quad.Points[Corner].Y);
			}
			Pool.Shadows->drawSolidPoly(Corners, 4, cocos2d::Color4F::WHITE);
		}
	}
}

bool BattleLightLayer::AddPool()
{
	cocos2d::SpriteFrame* const Frame = view::cocos::FindFrame(PoolFrame);
	if (!Frame || Frame->getOriginalSize().width <= 0.0f)
	{
		return false;
	}
	FPool Pool;
	Pool.Shadows = cocos2d::DrawNode::create();
	Pool.Clip = cocos2d::ClippingNode::create(Pool.Shadows);
	Pool.Clip->setInverted(true);
	Pool.Light = cocos2d::Sprite::createWithSpriteFrame(Frame);
	// Source times destination plus destination: the light brightens what is under it by its own color.
	Pool.Light->setBlendFunc({ GL_DST_COLOR, GL_ONE });
	Pool.Clip->addChild(Pool.Light);
	Lights->addChild(Pool.Clip);
	Pools.PushBack(Pool);
	return true;
}

void BattleLightLayer::CollectBlocks()
{
	Blocks.Clear();
	const model::DepthLookSettings& Depth{ GameContext::Get<DepthLook>().GetSettings() };
	GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([this, &Depth](Wall& InWall)
		{
		// Water and forest are flat: light passes over them.
		if (InWall.IsDestroying() || (InWall.HasMergeMaterial() && Depth.GetHeights().GetWall(InWall.GetMergeMaterial()) <= 0.0f))
		{
			return;
		}
		const model::CellGrid& Mask{ InWall.GetMask() };
		const model::RectF Box{ InWall.GetCollisionRect() };
		const float Cell{ InWall.GetCellSize() };
		// A row of standing cells is one block.
		for (int Row = 0; Row < Mask.GetCellsPerSide(); ++Row)
		{
			int First{ -1 };
			for (int Column = 0; Column <= Mask.GetCellsPerSide(); ++Column)
			{
				const bool bSolid{ Column < Mask.GetCellsPerSide() && Mask.IsSolid(Column, Row) };
				if (bSolid && First < 0)
				{
					First = Column;
				}
				else if (!bSolid && First >= 0)
				{
					Blocks.PushBack(model::RectF(Box.Origin.X + First * Cell, Box.Origin.Y + Row * Cell, (Column - First) * Cell, Cell));
					First = -1;
				}
			}
		} });
	if (Settings.bTankShadows)
	{
		GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([this](Vehicle& InTank)
			{
			if (!InTank.IsDestroying())
			{
				Blocks.PushBack(InTank.GetCollisionRect());
			} });
	}
}
} // namespace game::view::cocos
