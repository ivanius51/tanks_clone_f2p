#pragma once

#include <memory>

#include "2d/CCSprite.h"
#include "game/PhysicsManager.h"
#include "game/objects/PhysicsObject.h"
#include "model/tilemerge/TileMergeSettings.h"
#include "model/physics/GridBody.h"
#include "templates/TContainers.h"
#include "model/base/MathTypes.h"
#include "model/base/Scheduler.h"
#include "view/cocos/WallView.h"

namespace game::view::cocos
{
class TileMergeView;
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
	void SetMergeView(view::cocos::TileMergeView* InView);
	/** The node the wall draws its cells on; the factory binds it right after attaching the visual. */
	void BindView(cocos2d::Node* InNode);
	cocos2d::Node* GetViewNode() const;

	bool Blocks(const cocos2d::Rect& InRect) const;
	bool Blocks(const model::RectF& InRect) const override;
    bool SweepHit(const cocos2d::Vec2& InFrom, const cocos2d::Vec2& InTo, const cocos2d::Vec2& InHalf, float& OutFraction) const;
	bool SweepHit(const model::Vec2f& InFrom, const model::Vec2f& InTo, const model::Vec2f& InHalf, float& OutFraction) const override;

	int Chip(const model::RectF& InArea, model::HitSide InSide, float InDepth, int InDamage, bool bInBreaksStone);

	const model::CellGrid& GetMask() const;
	bool IsBase() const;
	const std::string& GetContents() const;
	const std::string& GetDropTable() const;
	bool IsExplosive() const;
	float GetCellSize() const;

protected:
	void OnKilled() override;
	void OnVisualDetached() override;


private:
	Wall() = default;
	~Wall() override;

	void OnCarved(const model::CarveEvent& InEvent) override;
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
	view::cocos::TileMergeView* MergeView = nullptr;
	model::MergeMaterial MergeMaterial = model::MergeMaterial::Brick;
	bool bHasMergeMaterial = false;
	int MergeColumn = 0;
	int MergeRow = 0;
	bool bBase = false;
	std::string Contents;
	std::string DropTable;
	float BlastRadius = 0.0f;
	int BlastDamage = 0;
	TArray<model::CellCoord> BrokenCells;
	bool bBreakBlast = true;
	/** Effect of the wall falling apart; empty plays none. */
	std::string BreakEffect;
	model::Vec2f DebrisHeading;
	view::cocos::WallView View;
};
} // namespace game
