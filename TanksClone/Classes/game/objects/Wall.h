#pragma once

#include <memory>

#include "game/PhysicsManager.h"
#include "game/objects/PhysicsObject.h"
#include "model/tilemerge/TileMergeSettings.h"
#include "model/physics/GridBody.h"
#include "templates/TContainers.h"
#include "model/base/MathTypes.h"
#include "model/base/Scheduler.h"

namespace game::ports
{
class IMergedWalls;
}

namespace game
{
class Wall;
using FWallHandle = THandle<Wall>;
/**
 * A block of the map made of sub-cells (CellGrid). Bullets chip cells away from the side they hit;
 * tanks and bullets collide only with the cells that still stand, so a chipped wall can be driven through.
 */
class Wall : public PhysicsObject, private IBodyListener
{
public:
	void Redraw();
	/** Builds the wall without a view; the factory attaches one. */
	static FWallHandle Create();

	void Configure(const model::JsonValue::Object& InData) override;

	bool HasMergeMaterial() const { return bHasMergeMaterial; }
	model::MergeMaterial GetMergeMaterial() const { return MergeMaterial; }
	void SetMergeView(ports::IMergedWalls* InView);

	bool Blocks(const model::RectF& InRect) const override;
	bool BlocksCircle(const model::Vec2f& InCenter, float InRadius) const override;
	bool SweepHit(const model::Vec2f& InFrom, const model::Vec2f& InTo, const model::Vec2f& InHalf, float& OutFraction) const override;

	/** InBulletDamage is what the shot would do to a tank; a building wears down by that (or the cell damage, if more). */
	int Chip(const model::RectF& InArea, model::HitSide InSide, float InDepth, int InDamage, bool bInBreaksStone, int InBulletDamage = 0);
	/** Buildings: damage points left, and the full amount (0 = not a building). */
	int GetHealth() const { return Health; }
	int GetMaxHealth() const { return MaxHealth; }
	bool IsBuilding() const { return MaxHealth > 0; }

	const model::CellGrid& GetMask() const;
	bool IsBase() const;
	const std::string& GetContents() const;
	const std::string& GetDropTable() const;
	bool IsExplosive() const;
	float GetCellSize() const;

protected:
	void OnKilled() override;

private:
	Wall() = default;
	~Wall() override;

	void OnCarved(const model::CarveEvent& InEvent) override;
	/** One beat of the warning before the lifetime ends: smoke, and the end after the last one. */
	void Warn();
	/** The configured lifetime ran out. */
	void Expire();
	bool EnsureBody() const;
	void SyncBody() const override;
	void OnDestroying() override;

	model::FScheduleHandle LifetimeHandle;

	bool Build() override;

	void UpdateMergeView();
	/** The wall InRows blocks up (negative: down), or nullptr. */
	Wall* FindNeighbour(float InRows) const;
	std::uint32_t FindOpenBelow() const;
	void RedrawAbove();

	model::GridBody Body{ 4, 1 };
	mutable model::BodyId PhysicsBody;
	ports::IMergedWalls* MergeView = nullptr;
	model::MergeMaterial MergeMaterial = model::MergeMaterial::Brick;
	bool bHasMergeMaterial = false;
	int MergeColumn = 0;
	int MergeRow = 0;
	bool bBase = false;
	/** A building is a ring of wall cells around an empty inside, worn down as a whole and falling at once at zero. */
	int MaxHealth = 0;
	int Health = 0;
	int WallCells = 0;
	int DoorCells = 0;
	int CollapseDamage = 0;
	/** The building falls: the whole ring goes at once and whatever stands inside is hurt. */
	void Collapse();
	std::string Contents;
	std::string DropTable;
	float BlastRadius = 0.0f;
	int BlastDamage = 0;
	float ExpiryBlastRadius = 0.0f;
	int ExpiryBlastDamage = 0;
	float WarningSeconds = 0.0f;
	float WarningInterval = 0.25f;
	int WarningBeats = 0;
	/** Effect repeated while the wall is about to blow up. */
	std::string WarningEffect;
	TArray<model::CellCoord> BrokenCells;
	bool bBreakBlast = true;
	/** Effect of the wall falling apart; empty plays none. */
	std::string BreakEffect;
	model::Vec2f DebrisHeading;
	/** Effect of a few cells falling off, with dust; empty plays none. */
	std::string PartEffect;
	/** A wall with this many cells or fewer left crumbles whole when a shot lands within CrumbleMargin of it (0 = never). */
	int CrumbleCells = 0;
	float CrumbleMargin = 0.0f;
	/** Some cell fell before; the final break is then no longer the whole block going at once. */
	bool bChipped = false;
	/** Where the last cells fell, for the effect of a wall finished off piece by piece. */
	model::Vec2f LastPartSpot;
	/** The centre of the cells just broken, in world units. */
	model::Vec2f GetCellsCenter(const TArray<model::CellCoord>& InCells) const;
};
} // namespace game
