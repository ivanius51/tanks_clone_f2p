#pragma once

#include <cstddef>
#include <string>

#include "cocos2d.h"

#include "game/objects/Vehicle.h"
#include "model/input/InputBindings.h"
#include "scenes/menu/TankPreview.h"
#include "templates/TFunction.h"
#include "ui/Widgets.h"

namespace game
{
struct PlayerProfile;
}

namespace game::view::cocos
{
class LayoutWidget;
namespace widgets
{
class TextInput;
}

/**
 * The profile of one seat over the menu: its name and tank colours, and for a guest seat which profile it is.
 * Every change is saved at once. It sits in an overlay of its own, which blocks the screen below.
 */
class ProfileWindow : public cocos2d::Node
{
public:
	using CloseHandler = TFunction<void()>;

	/** The overlay holding the window; InOnClose runs when the player leaves it. */
	static widgets::Overlay* Create(std::size_t InSeat, const CloseHandler& InOnClose);

	void onEnter() override;
	void onExit() override;
	void update(float InDelta) override;

private:
	bool init(std::size_t InSeat, const CloseHandler& InOnClose);
	PlayerProfile& GetProfile() const;
	widgets::Button* AddRow(const TFunction<void(), UiCallbackInlineSize>& InOnPress);
	void Refresh();
	void StepProfile(int InDirection);
	void CreateProfile();
	void StepColor(bool bInTurret, int InDirection);
	void ActivateName();
	/** A new preview tank slides in from the side InDirection points to while the old one slides out; with a part, only that part of the tank swaps. */
	void ReplaceTank(int InDirection, TankPreviewPart InPart = TankPreviewPart::Whole);
	void UpdatePreview();
	void Close();

	std::size_t Seat{ 0 };
	CloseHandler OnClose;
	LayoutWidget* Panel{ nullptr };
	widgets::ButtonList* List{ nullptr };
	widgets::Button* ProfileRow{ nullptr };
	widgets::Button* NewRow{ nullptr };
	widgets::Button* NameRow{ nullptr };
	widgets::Button* TurretRow{ nullptr };
	widgets::Button* HullRow{ nullptr };
	cocos2d::Node* Stage{ nullptr };
	cocos2d::Node* OldStage{ nullptr };
	FVehicleHandle Tank;
	FVehicleHandle OldTank;
	float Slide{ 1.0f };
	int SlideDirection{ 1 };
	TankPreviewPart SlidePart{ TankPreviewPart::Whole };
	widgets::TextInput* Typing{ nullptr };
	cocos2d::EventListenerTouchOneByOne* Pointer{ nullptr };
	model::InputDevice LastDevice{ model::InputDevice::Keyboard };
	/** True from the start of typing until the frame after it ends, so the key that ends it does nothing else. */
	bool bTyping{ false };
	bool bClosed{ false };
};
} // namespace game::view::cocos
