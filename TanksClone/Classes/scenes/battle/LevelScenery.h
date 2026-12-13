#pragma once

#include <cstdint>
#include <string>

#include "cocos2d.h"

#include "model/tilemerge/TileMergeSettings.h"
#include "templates/TContainers.h"

namespace game
{
struct LevelData;
}

namespace game::view::cocos
{
class DecorLayer;

class TileMergeView;

/** The painted map under and over the objects: ground, merged floor and walls, forest and leaves, and their look settings. */
class LevelScenery
{
public:
	/** The ground layers, added to the play area under the world. */
	void BuildGround(const LevelData& InLevel, const std::string& InTileset, unsigned InSeed, cocos2d::Node& InPlayArea);
	/** Leaves, merged walls and their shadows, added to the world. */
	void BuildStanding(cocos2d::Node& InWorld);

	/** Null when walls are drawn tile by tile. */
	TileMergeView* GetWallMerge() const { return WallMerge; }
	/** The merge settings of the profile's graphics quality and art style. */
	model::TileMergeSettings LoadSettings() const;
	/** The settings the tuning panels change; ApplyTuning shows them. */
	model::TileMergeSettings& EditSettings();
	void ApplyTuning();
	/** Rebuilds the merged walls and floor when the graphics quality changed in the options during play. */
	void RefreshGraphicsQuality();
	int CountPendingBake() const;
	/** Bakes the dirty map chunks: all now on this thread, or a step of the workers; returns how many are left. */
	int BakeStep(bool bInAllNow);

	/** Bends the bushes away from the tanks over them. */
	void UpdatePlants(float InDelta);

private:
	TileMergeView* CreateFloorMerge(const model::TileMergeSettings& InSettings, unsigned InSeed) const;
	/** Stands tree clumps along the edge of the forest floor, above the tanks. */
	void AddForestSprites(const model::TileMergeSettings& InSettings, cocos2d::Node* InParent, unsigned InSeed) const;
	/** Decor of the tileset (stones, tufts, big objects): on the ground and at the foot of walls. */
	void AddDecor(cocos2d::Node& InWorld) const;
	TArray<std::uint8_t> BuildWallMask() const;
	TArray<std::uint8_t> BuildGroundMask(model::EMergeMaterial InMaterial) const;

	const LevelData* Level{ nullptr };
	std::string Tileset;
	unsigned Seed{ 0 };
	bool bMerge{ false };
	bool bForestTiles{ false };
	TArray<std::uint8_t> ForestMask;
	model::TileMergeSettings MergeSettings;
	model::TileMergeSettings TuneSettings;
	bool bTuneReady{ false };
	int AppliedQuality{ -1 };
	TileMergeView* WallMerge{ nullptr };
	mutable view::cocos::DecorLayer* PlantDecor = nullptr;
	TArray<cocos2d::Vec2> PlantPressers; // reused each frame
	mutable view::cocos::DecorLayer* BigDecor = nullptr; // its live shadows follow the sun when the light is tuned
	TileMergeView* FloorMerge{ nullptr };
};
} // namespace game::view::cocos
