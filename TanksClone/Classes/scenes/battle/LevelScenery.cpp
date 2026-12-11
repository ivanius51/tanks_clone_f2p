#include "scenes/battle/LevelScenery.h"

#include <algorithm>
#include <cmath>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "view/cocos/fx/HeightShadowLayer.h"
#include "model/base/ConfigNode.h"
#include "model/render/DecorMood.h"
#include "model/render/DecorPlacement.h"
#include "model/render/SceneLight.h"
#include "scenes/battle/BattleCommon.h"
#include "services/ArtStyle.h"
#include "services/ConfigRefs.h"
#include "services/DepthLook.h"
#include "services/LevelLegendManager.h"
#include "services/ProfileManager.h"
#include "ui/Background.h"
#include "ui/DecorLayer.h"
#include "ui/ForestSpriteLayer.h"
#include "ui/ForestTileLayer.h"
#include "ui/GraphicsBenchmark.h"
#include "ui/RenderOrder.h"
#include "ui/TileMergeView.h"
#include "view/cocos/HeadlessVisuals.h"
#include "model/base/ResourceId.h"
#include "game/level/LevelLoader.h"
#include "model/editor/LevelLegend.h"
#include "model/tilemerge/TileMergeSettings.h"

namespace game::view::cocos
{
namespace
{
	constexpr unsigned FloorSeedShift = 101;
	constexpr unsigned ForestSpriteSeedShift = 211;
	constexpr unsigned DecorSeedShift = 307;

	// Turns a copy of a drawing into its own shadow.
	void TintAsShadow(cocos2d::Node& InNode, const float InOpacity)
	{
		if (cocos2d::Sprite* const Sprite = dynamic_cast<cocos2d::Sprite*>(&InNode))
		{
			Sprite->setColor(cocos2d::Color3B::BLACK);
			Sprite->setOpacity(static_cast<GLubyte>(Sprite->getOpacity() * InOpacity));
		}
		for (cocos2d::Node* const Child : InNode.getChildren())
		{
			TintAsShadow(*Child, InOpacity);
		}
	}
}

void LevelScenery::BuildGround(const LevelData& InLevel, const std::string& InTileset, const unsigned InSeed, cocos2d::Node& InPlayArea)
{
	Level = &InLevel;
	Tileset = InTileset;
	Seed = InSeed;
	MergeSettings = LoadSettings();
	// Headless visuals draw nothing but rectangles: no baked floor or wall merging either.
	bMerge = MergeSettings.IsEnabled() && !view::cocos::AreVisualsHeadless();
	bForestTiles = !MergeSettings.IsEnabled() && !view::cocos::AreVisualsHeadless() && !MergeSettings.GetTexturePath().empty();
	AppliedQuality = GameContext::Get<ProfileManager>().Get().GraphicsQualityLevel;
	InPlayArea.addChild(CreateBackground(Seed, Tileset, Level->GetColumnCount(), Level->GetRowCount(), Level->Ground, GameContext::Get<LevelLegendManager>().Get(), bMerge, !bForestTiles ? "" : (MergeSettings.HasGroundArt() ? "forest water dirt road" : "forest"), &MergeSettings.GetSplat()), view::cocos::GetZOrder(model::RenderLayer::Floor));
	ForestMask = BuildGroundMask(model::MergeMaterial::Forest);
	if (bForestTiles)
	{
		for (const model::MergeMaterial Material : { model::MergeMaterial::Water, model::MergeMaterial::Dirt, model::MergeMaterial::Road })
		{
			if (!MergeSettings.HasGroundArt())
			{
				break;
			}
			if (cocos2d::Node* const Cells = view::cocos::ForestTileLayer::CreatePictured(MergeSettings, Material, Level->GetColumnCount(), Level->GetRowCount(), BuildGroundMask(Material)))
			{
				InPlayArea.addChild(Cells, view::cocos::GetZOrder(model::RenderLayer::Floor));
			}
		}
		if (cocos2d::Node* const Trees = view::cocos::ForestTileLayer::CreateGround(MergeSettings, Level->GetColumnCount(), Level->GetRowCount(), ForestMask))
		{
			InPlayArea.addChild(Trees, view::cocos::GetZOrder(model::RenderLayer::Floor));
		}
	}

	if (bMerge)
	{
		FloorMerge = CreateFloorMerge(MergeSettings, Seed);
		InPlayArea.addChild(FloorMerge, view::cocos::GetZOrder(model::RenderLayer::Floor));
	}
}

void LevelScenery::BuildStanding(cocos2d::Node& InWorld)
{
	// Leaves stand about a tile above the ground; their shadow is what the same light throws from there.
	constexpr float CanopyHeightTiles = 1.0f;
	DepthLook& Look = GameContext::Get<DepthLook>();
	const model::Vec2f LeafFall = Look.GetSettings().GetScreenShadow(CanopyHeightTiles) * TileSize;
	const cocos2d::Vec2 CanopyFall(LeafFall.X, LeafFall.Y);
	const float CanopyShade = Look.IsShadowEnabled() ? Look.GetSettings().GetLight().GetShadowOpacity() * 0.8f : 0.0f;
	if (FloorMerge)
	{
		cocos2d::Node* const CanopyLayer = cocos2d::Node::create();
		InWorld.addChild(CanopyLayer, view::cocos::GetZOrder(model::RenderLayer::Canopy));
		FloorMerge->SetCanopyShadow(CanopyFall, CanopyShade);
		FloorMerge->SetCanopyParent(CanopyLayer);
		FloorMerge->SetCanopyWalls(BuildWallMask());
		AddForestSprites(MergeSettings, CanopyLayer, Seed);
	}
	if (bForestTiles)
	{
		// the square cells have no ragged rim to lap onto a wall: wall cells get no leaves at all
		TArray<std::uint8_t> Open = ForestMask;
		const TArray<std::uint8_t> Walls = BuildWallMask();
		for (std::size_t Cell = 0; Cell < Open.Size() && Cell < Walls.Size(); ++Cell)
		{
			Open[Cell] = Walls[Cell] ? 0 : Open[Cell];
		}
		if (cocos2d::Node* const Leaves = view::cocos::ForestTileLayer::CreateCanopy(MergeSettings, Level->GetColumnCount(), Level->GetRowCount(), Open))
		{
			InWorld.addChild(Leaves, view::cocos::GetZOrder(model::RenderLayer::Canopy));
		}
		if (cocos2d::Node* const Shade = view::cocos::ForestTileLayer::CreateCanopy(MergeSettings, Level->GetColumnCount(), Level->GetRowCount(), Open); Shade && CanopyShade > 0.0f)
		{
			TintAsShadow(*Shade, CanopyShade);
			Shade->setPosition(Shade->getPosition() + CanopyFall);
			InWorld.addChild(Shade, view::cocos::GetZOrder(model::RenderLayer::Canopy, -1));
		}
	}
	if (bMerge)
	{
		WallMerge = TileMergeView::Create(MergeSettings, Level->GetColumnCount(), Level->GetRowCount(), Seed, MergeSettings.GetSubdivision());
		cocos2d::Node* const ShadowNode = cocos2d::Node::create();
		InWorld.addChild(ShadowNode, view::cocos::GetZOrder(model::RenderLayer::WallShadows));
		WallMerge->SetShadowParent(ShadowNode);
		cocos2d::Node* const Overhang = cocos2d::Node::create();
		InWorld.addChild(Overhang, view::cocos::GetZOrder(model::RenderLayer::Canopy, -2));
		WallMerge->SetOverhangParent(Overhang);
		InWorld.addChild(WallMerge, view::cocos::GetZOrder(model::RenderLayer::Walls));
		if (view::cocos::HeightShadowLayer* const Heights = view::cocos::HeightShadowLayer::Create(*WallMerge, *ShadowNode))
		{
			InWorld.addChild(Heights, view::cocos::GetZOrder(model::RenderLayer::WallShadows));
		}
	}
	AddDecor(InWorld);
}

model::TileMergeSettings LevelScenery::LoadSettings() const
{
	model::TileMergeSettings Settings;
	if (const model::IConfigNode* const Node = config_refs::FindChild(ids::configs::TileMerge, "tile_merge"))
	{
		Settings.Load(*Node, Tileset);
		PlayerProfile& Profile = GameContext::Get<ProfileManager>().Get();
		if (Profile.GraphicsQualityLevel < 0)
		{
			Profile.GraphicsQualityLevel = static_cast<int>(model::PickGraphicsQuality(MeasureGraphics(Settings), Settings.GetPickBudgetMs()));
			GameContext::Get<ProfileManager>().Save();
		}
		Settings.ApplyQuality(*Node, static_cast<model::GraphicsQuality>(std::clamp(Profile.GraphicsQualityLevel, 0, model::GraphicsQualityCount - 1)));
	}
	GameContext::Get<DepthLook>().GetSettings().ApplyToWalls(Settings);
	const ArtStyleDef& Style = GetActiveArtStyle();
	if (!Style.bWallMerge)
	{
		Settings.SetEnabled(false);
	}
	if (const model::IConfigNode* const Node = config_refs::FindChild(ids::configs::TileMerge, "tile_merge"); Node && !Style.bSmooth)
	{
		Settings.ApplyPixelArt(*Node);
	}
	if (!Style.bShadows)
	{
		Settings.SetShadowOpacity(0.0f);
	}
	Settings.SetWallView(Style.WallView);
	return Settings;
}

model::TileMergeSettings& LevelScenery::EditSettings()
{
	if (!bTuneReady)
	{
		TuneSettings = LoadSettings();
		bTuneReady = true;
	}
	return TuneSettings;
}

void LevelScenery::ApplyTuning()
{
	if (FloorMerge)
	{
		FloorMerge->ApplySettings(TuneSettings.ForFloor());
	}
	if (WallMerge)
	{
		WallMerge->ApplySettings(TuneSettings);
	}
	if (BigDecor)
	{
		// the decor shadows are projected from the sun: a moved sun projects them anew
		const model::Vec2f UnitFall = GameContext::Get<DepthLook>().GetSettings().GetScreenShadow(1.0f);
		BigDecor->SetSunFall(cocos2d::Vec2(UnitFall.X, UnitFall.Y));
	}
}

void LevelScenery::RefreshGraphicsQuality()
{
	const int Wanted = GameContext::Get<ProfileManager>().Get().GraphicsQualityLevel;
	if (Wanted == AppliedQuality || !WallMerge)
	{
		return;
	}
	AppliedQuality = Wanted;
	const model::TileMergeSettings Settings = LoadSettings();
	if (!Settings.IsEnabled())
	{
		return;
	}
	TuneSettings = Settings;
	for (TileMergeView* const View : { FloorMerge, WallMerge })
	{
		if (View)
		{
			View->Reconfigure(Settings);
		}
	}
}

TArray<std::uint8_t> LevelScenery::BuildGroundMask(const model::MergeMaterial InMaterial) const
{
	const int Columns = Level->GetColumnCount();
	const int Rows = Level->GetRowCount();
	const model::LevelLegend& Legend = GameContext::Get<LevelLegendManager>().Get();
	TArray<std::uint8_t> Forest;
	Forest.Resize(static_cast<std::size_t>(Columns) * static_cast<std::size_t>(Rows), 0);
	for (int Row = 0; Row < Rows && Row < static_cast<int>(Level->Ground.Size()); ++Row)
	{
		for (int Column = 0; Column < Columns && Column < static_cast<int>(Level->Ground[Row].size()); ++Column)
		{
			const model::GroundEntry* const Entry = Legend.FindGround(Level->Ground[Row][Column]);
			model::MergeMaterial Material = model::MergeMaterial::Water;
			if (Entry && model::TileMergeSettings::FindMaterial(Entry->Merge, Material) && Material == InMaterial)
			{
				Forest[static_cast<std::size_t>(Row) * static_cast<std::size_t>(Columns) + static_cast<std::size_t>(Column)] = 1;
			}
		}
	}
	return Forest;
}

void LevelScenery::AddForestSprites(const model::TileMergeSettings& InSettings, cocos2d::Node* const InParent, const unsigned InSeed) const
{
	const int Columns = Level->GetColumnCount();
	const int Rows = Level->GetRowCount();
	const TArray<std::uint8_t> Forest = BuildGroundMask(model::MergeMaterial::Forest);
	TArray<std::uint8_t> Blocked;
	Blocked.Resize(Forest.Size(), 0);
	for (int Row = 0; Row < Rows && Row < static_cast<int>(Level->Rows.Size()); ++Row)
	{
		for (int Column = 0; Column < Columns && Column < static_cast<int>(Level->Rows[Row].size()); ++Column)
		{
			Blocked[static_cast<std::size_t>(Row) * static_cast<std::size_t>(Columns) + static_cast<std::size_t>(Column)] = Level->Rows[Row][Column] != '.' ? 1 : 0;
		}
	}
	if (cocos2d::Node* const Trees = ForestSpriteLayer::Create(InSettings, Columns, Rows, Forest, Blocked, InSeed + ForestSpriteSeedShift))
	{
		InParent->addChild(Trees);
	}
}

void LevelScenery::AddDecor(cocos2d::Node& InWorld) const
{
	const model::IConfigNode* const Config = config_refs::FindChild(ids::configs::Background, "decor");
	model::DecorSettings Settings;
	if (view::cocos::AreVisualsHeadless() || !Config || !Settings.Load(*Config, Tileset))
	{
		return;
	}
	const int Columns = Level->GetColumnCount();
	const int Rows = Level->GetRowCount();
	TArray<std::uint8_t> Blocked;
	Blocked.Resize(static_cast<std::size_t>(Columns) * static_cast<std::size_t>(Rows), 0);
	for (int Row = 0; Row < Rows && Row < static_cast<int>(Level->Rows.Size()); ++Row)
	{
		for (int Column = 0; Column < Columns && Column < static_cast<int>(Level->Rows[Row].size()); ++Column)
		{
			Blocked[static_cast<std::size_t>(Row) * static_cast<std::size_t>(Columns) + static_cast<std::size_t>(Column)] = Level->Rows[Row][Column] != '.' ? 1 : 0;
		}
	}
	// Any floor material (water, mud, road, forest) keeps the decor off: it belongs to the plain ground.
	TArray<std::uint8_t> Floor;
	Floor.Resize(Blocked.Size(), 0);
	for (const model::MergeMaterial Material : { model::MergeMaterial::Water, model::MergeMaterial::Dirt, model::MergeMaterial::Road, model::MergeMaterial::Forest })
	{
		const TArray<std::uint8_t> Mask = BuildGroundMask(Material);
		for (std::size_t Cell = 0; Cell < Floor.Size() && Cell < Mask.Size(); ++Cell)
		{
			Floor[Cell] = Floor[Cell] || Mask[Cell] ? 1 : 0;
		}
	}
	const TArray<model::DecorSprite> Placed = model::DecorPlacement::Place(Columns, Rows, Blocked, BuildWallMask(), Floor, Seed + DecorSeedShift, Settings);
	if (Settings.GetMoodAmount() > 0.0f)
	{
		// Soft light and dark drifts multiplied over the floor: the ground tiles no longer repeat when seen from far away.
		constexpr int SamplesPerTile = 2;
		const int Width = Columns * SamplesPerTile;
		const int Height = Rows * SamplesPerTile;
		TArray<std::uint8_t> Pixels = model::DecorMood::Generate(Width, Height, Seed + DecorSeedShift, Settings.GetMoodAmount(), 5.0f * SamplesPerTile, Settings.GetTint());
		cocos2d::Texture2D* const Texture = new cocos2d::Texture2D();
		if (Texture->initWithData(Pixels.GetData(), static_cast<ssize_t>(Pixels.Size()), cocos2d::Texture2D::PixelFormat::RGBA8888, Width, Height, cocos2d::Size(static_cast<float>(Width), static_cast<float>(Height))))
		{
			if (cocos2d::Sprite* const Mood = cocos2d::Sprite::createWithTexture(Texture))
			{
				Mood->setAnchorPoint(cocos2d::Vec2::ZERO);
				Mood->setPosition(cocos2d::Vec2::ZERO);
				Mood->setScale(static_cast<float>(Columns) * TileSize / static_cast<float>(Width), static_cast<float>(Rows) * TileSize / static_cast<float>(Height));
				Mood->setBlendFunc({ GL_DST_COLOR, GL_SRC_COLOR });
				InWorld.addChild(Mood, view::cocos::GetZOrder(model::RenderLayer::Floor, 1));
			}
		}
		Texture->release();
	}
	DepthLook& Look = GameContext::Get<DepthLook>();
	const model::Vec2f UnitFall = Look.GetSettings().GetScreenShadow(1.0f) * TileSize;
	const cocos2d::Vec2 ShadowFall(UnitFall.X, UnitFall.Y);
	const float ShadowOpacity = Look.IsShadowEnabled() ? std::min(1.0f, Look.GetSettings().GetLight().GetShadowOpacity() * 1.2f) : 0.0f;
	// the baked decor shadows follow the sun by turning and stretching: compared to the default light that they were baked for
	const model::Vec2f BakedScreen = Look.GetSettings().GetCamera().ProjectGround(model::SceneLight().GetShadowOffset(1.0f));
	const cocos2d::Vec2 BakedFall(BakedScreen.X, BakedScreen.Y);
	const cocos2d::Vec2 SunFall(UnitFall.X / TileSize, UnitFall.Y / TileSize);
	// One layer below the ground shadows: the wall shadow then darkens the tufts at a wall foot completely.
	if (cocos2d::Node* const Layer = view::cocos::DecorLayer::Create(Settings, Placed, Rows, ShadowFall, ShadowOpacity, BakedFall, SunFall, view::cocos::DecorPass::Small))
	{
		InWorld.addChild(Layer, view::cocos::GetZOrder(model::RenderLayer::Ground, 1));
	}
	// The big objects stand over the tanks: a tank drives under a boulder or a bush like under a canopy.
	if (view::cocos::DecorLayer* const Layer = view::cocos::DecorLayer::Create(Settings, Placed, Rows, ShadowFall, ShadowOpacity, BakedFall, SunFall, view::cocos::DecorPass::Big))
	{
		InWorld.addChild(Layer, view::cocos::GetZOrder(model::RenderLayer::Tanks, 1));
		BigDecor = Layer;
	}
}

TArray<std::uint8_t> LevelScenery::BuildWallMask() const
{
	const int Columns = Level->GetColumnCount();
	const int Rows = Level->GetRowCount();
	const model::LevelLegend& Legend = GameContext::Get<LevelLegendManager>().Get();
	TArray<std::uint8_t> Walls;
	Walls.Resize(static_cast<std::size_t>(Columns) * static_cast<std::size_t>(Rows), 0);
	for (int Row = 0; Row < Rows && Row < static_cast<int>(Level->Rows.Size()); ++Row)
	{
		for (int Column = 0; Column < Columns && Column < static_cast<int>(Level->Rows[Row].size()); ++Column)
		{
			const model::LegendEntry* const Entry = Legend.Find(Level->Rows[Row][Column]);
			Walls[static_cast<std::size_t>(Row) * static_cast<std::size_t>(Columns) + static_cast<std::size_t>(Column)] = Entry && Entry->Role == model::TileRole::Wall ? 1 : 0;
		}
	}
	return Walls;
}

TileMergeView* LevelScenery::CreateFloorMerge(const model::TileMergeSettings& InSettings, const unsigned InSeed) const
{
	TileMergeView* const View = TileMergeView::Create(InSettings.ForFloor(), Level->GetColumnCount(), Level->GetRowCount(), InSeed + FloorSeedShift, 1);
	const model::LevelLegend& Legend = GameContext::Get<LevelLegendManager>().Get();
	for (int Row = 0; Row < Level->GetRowCount() && Row < static_cast<int>(Level->Ground.Size()); ++Row)
	{
		for (int Column = 0; Column < Level->GetColumnCount() && Column < static_cast<int>(Level->Ground[Row].size()); ++Column)
		{
			const model::GroundEntry* const Entry = Legend.FindGround(Level->Ground[Row][Column]);
			model::MergeMaterial Material = model::MergeMaterial::Water;
			if (Entry && model::TileMergeSettings::FindMaterial(Entry->Merge, Material))
			{
				View->SetCell(Column, Row, Material, 1.0f);
			}
		}
	}
	return View;
}

int LevelScenery::CountPendingBake() const
{
	return (FloorMerge ? FloorMerge->CountPending() : 0) + (WallMerge ? WallMerge->CountPending() : 0);
}

int LevelScenery::BakeStep(const bool bInAllNow)
{
	for (TileMergeView* const View : { FloorMerge, WallMerge })
	{
		if (!View)
		{
			continue;
		}
		if (bInAllNow)
		{
			View->Flush();
		}
		else
		{
			View->Advance();
		}
	}
	return CountPendingBake();
}
} // namespace game::view::cocos
