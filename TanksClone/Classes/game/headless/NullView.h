#pragma once

#include <array>

#include "ports/IObjectVisual.h"
#include "ports/IViewFactory.h"
#include "templates/TTemplateHelper.h"

namespace game::headless
{
/**
 * A visual that draws nothing and only keeps what the model reads back: position, rotation, size and scale. With no atlases
 * loaded the size is one tile; the configured size in tiles then scales it, so a square body has its real size.
 */
class NullObjectVisual final : public ports::IObjectVisual
{
public:
	explicit NullObjectVisual(const model::Vec2f& InSize);
	~NullObjectVisual() override;

	/**
	 * The engine takes a node off its parent at the start of the next frame, and only then does the object finish dying. A run with
	 * no engine does the same: removals wait here, and the loop calls this once at the start of each frame.
	 */
	static void RunPendingDetaches();
	/** Runs the removals until none is left: the end of a run, when no more frames come to do it. */
	static void FlushPendingDetaches();

	void SetPosition(const model::Vec2f& InPosition) override { Position = InPosition; }
	model::Vec2f GetPosition() const override { return Position; }
	void SetRotation(const float InRotation) override { Rotation = InRotation; }
	float GetRotation() const override { return Rotation; }
	void SetVisible(const bool bInVisible) override { bVisible = bInVisible; }
	model::Vec2f GetSize() const override { return Size; }
	model::Vec2f GetScale() const override { return Scale; }
	model::Vec2f GetScreenPoint(const model::Vec2f& InPoint) const override { return InPoint; }
	void SetScale(const float InScale) override { Scale = model::Vec2f(InScale, InScale); }
	void SetScaleXY(const model::Vec2f& InScale) override { Scale = InScale; }
	void SetAnimationSpeed(std::string_view, float) override {}
	void SetOpacity(float) override {}
	bool IsRunning() const override { return !bDetached; }
	bool HasParent() const override { return true; }
	void ApplyAttachment(const model::Attachment&, model::AttachmentSet::EChange) override {}
	/** Draws nothing, but counts what it was told to show, so a run can check what the game reported. */
	void Present(const ports::PresentationEvent& InEvent) override { ++Presented[static_cast<std::size_t>(InEvent.Kind)]; }
	int GetPresentedCount(const ports::PresentationEvent::EKind InKind) const { return Presented[static_cast<std::size_t>(InKind)]; }
	void RemoveFromParentLater() override;
	void ScheduleUpdate(const TFunction<void(float)>&) override {}
	void UnscheduleUpdate() override {}
	void SetOnDetached(const TFunction<void()>& InOnDetached) override { OnDetached = InOnDetached; }
	void Release() override {}

private:
	static constexpr std::size_t PresentedKinds = 7;
	static_assert(static_cast<std::size_t>(ports::PresentationEvent::EKind::TankDestroyed) + 1 == PresentedKinds, "one counter per kind of presentation event");
	std::array<int, PresentedKinds> Presented{};
	model::Vec2f Position;
	float Rotation{ 0.0f };
	model::Vec2f Size;
	model::Vec2f Scale{ 1.0f, 1.0f };
	bool bVisible{ true };
	void Detach();

	bool bDetached{ false };
	bool bQueued{ false };
	TFunction<void()> OnDetached;
};

/** Gives every object a NullObjectVisual: a level runs with no window, no atlases and no engine at all. */
class NullViewFactory final : public ports::IViewFactory, public FNonCopyableNonMovable
{
public:
	/** Reads the sprite sizes of configs/platform/frame_sizes.json (made by tools/gen_frame_sizes.py) once. */
	explicit NullViewFactory(float InTileSize);

	bool Attach(GameObjectState& InObject, EObjectType InType, const model::JsonValue::Object& InData, ports::FViewLayer InLayer) override;
	void Release(const GameObjectState&, bool) override {}
	ports::FViewLayer FindLayerOf(const GameObjectState&) const override { return GetLayer(); }
	void PlaySpawnFlash(ports::FViewLayer, const model::Vec2f&) override {}
	void ClearPool() override {}

	/** The one layer there is; the factory only needs a layer that is not empty. */
	ports::FViewLayer GetLayer() const { return ports::FViewLayer(const_cast<char*>(&LayerToken)); }

private:
	model::Vec2f FindSpriteSize(const model::JsonValue::Object& InData) const;

	float TileSize;
	TMap<FPersistentString, model::Vec2f> FrameSizes;
	char LayerToken{ 0 };
};
} // namespace game::headless
