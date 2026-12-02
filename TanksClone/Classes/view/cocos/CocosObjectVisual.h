#pragma once

#include "model/base/Scheduler.h"
#include "ports/IObjectVisual.h"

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

	void SetPosition(const model::Vec2f& InPosition) override;
	model::Vec2f GetPosition() const override;
	void SetRotation(float InRotation) override;
	float GetRotation() const override;
	void SetVisible(bool bInVisible) override;
	model::Vec2f GetSize() const override;
	model::Vec2f GetScale() const override;
	bool IsRunning() const override;
	void RemoveFromParentLater() override;
	void ScheduleUpdate(const TFunction<void(float)>& InUpdate) override;
	void UnscheduleUpdate() override;
	void SetOnDetached(const TFunction<void()>& InOnDetached) override;
	void Release() override;

private:
	cocos2d::Node* Node = nullptr;
	TFunction<void()> OnDetached;
};
} // namespace game::view::cocos
