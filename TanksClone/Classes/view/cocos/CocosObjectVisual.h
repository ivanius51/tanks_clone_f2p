#pragma once

#include "model/base/Scheduler.h"
#include "ports/IObjectVisual.h"
#include "templates/TUniquePtr.h"
#include "view/cocos/VehicleView.h"
#include "view/cocos/WallView.h"
#include "view/cocos/fx/TankLook.h"

namespace cocos2d
{
class Node;
}

namespace game::view::cocos
{
/** Cocos adapter for an object visual; the model and state do not own a Node. */
class CocosObjectVisual final : public ports::IObjectVisual
{
public:
	CocosObjectVisual() = default;
	~CocosObjectVisual() override;
	CocosObjectVisual(const CocosObjectVisual&) = delete;
	CocosObjectVisual& operator=(const CocosObjectVisual&) = delete;

	void Attach(cocos2d::Node* InNode);
	cocos2d::Node* GetNode() const;
	/** Draws InTank's look on the node; the tank must outlive the visual. */
	void BindTank(game::Vehicle& InTank);
	void BindWall(const WallLook& InLook);

	void RefreshTankLook() override;
	void DrawWall(const model::CellGrid& InMask, bool bInMerged, const TArray<model::CellCoord>& InBroken, const model::Vec2f& InHeading, std::uint32_t InOpenBelow) override;
	void ThrowWallDebris() override;
	void PlayHeating(float InSeconds) override;
	bool ShowsOpenSides() const override;
	void DrawBuilding(float InHealthShare, int InSeed) override;

	void SetPosition(const model::Vec2f& InPosition) override;
	model::Vec2f GetPosition() const override;
	void SetRotation(float InRotation) override;
	float GetRotation() const override;
	void SetVisible(bool bInVisible) override;
	void SetCulled(bool bInCulled) override;
	void ScheduleRepeating(std::string_view InKey, float InInterval, const TFunction<void()>& InAction) override;
	model::Vec2f GetSize() const override;
	model::Vec2f GetScale() const override;
	model::Vec2f GetScreenPoint(const model::Vec2f& InPoint) const override;
	void SetScale(float InScale) override;
	void SetScaleXY(const model::Vec2f& InScale) override;
	void SetAnimationSpeed(std::string_view InLayer, float InSpeed) override;
	void SetOpacity(float InOpacity) override;
	bool IsRunning() const override;
	bool HasParent() const override;
	void Present(const ports::PresentationEvent& InEvent) override;
	void ApplyAttachment(const model::Attachment& InAttachment, model::AttachmentSet::EChange InChange) override;
	void RemoveFromParentLater() override;
	void ScheduleUpdate(const TFunction<void(float)>& InUpdate) override;
	void UnscheduleUpdate() override;
	void SetOnDetached(const TFunction<void()>& InOnDetached) override;
	void Release() override;

private:
	void PlayTankHit(const model::Vec2f& InShotDirection);
	void PlayTankShot(const model::Vec2f& InMuzzle, const model::Vec2f& InDirection, const model::EffectStyle& InFlash);
	void PlayTankDestroyed(ports::IObjectVisual* InWreck);
	void PlayEffect(std::string_view InEffectId, const model::Vec2f& InPosition, const model::Vec2f& InShotDirection, const model::EffectStyle& InStyle);
	void PlayExplosion(const model::Vec2f& InPosition, bool bInBig);
	void PlayRepairPulse(const model::Vec2f& InPosition);
	void PlayRecoil(const model::Vec2f& InShotDirection);

	cocos2d::Node* Node{ nullptr };
	/** A size-only node (headless visuals): nothing to draw, animate or attach. */
	bool bPlainNode{ false };
	bool bWantedVisible{ true };
	bool bCulled{ false };
	VehicleView Vehicle;
	game::Vehicle* Tank{ nullptr };
	TUniquePtr<TankLook> Look;
	TUniquePtr<WallView> Wall;
	TFunction<void()> OnDetached;
};
} // namespace game::view::cocos
