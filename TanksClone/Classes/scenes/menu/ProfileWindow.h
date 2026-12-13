#pragma once

#include <cstddef>
#include <string>

#include "cocos2d.h"

#include "game/objects/Vehicle.h"
#include "model/input/InputBindings.h"
#include "templates/TFunction.h"
#include "ui/Widgets.h"

namespace game
{
struct PlayerProfile;
}

namespace game::view::cocos
{
class LayoutWidget;

/**
 * The profile of one seat over the menu: its name and tank colours, and for a guest seat which profile it is.
 * Every change is saved at once. It sits in an overlay of its own, which blocks the screen below.
 */
class ProfileWindow : public cocos2d::Node, public cocos2d::TextFieldDelegate
{
public:
	using CloseHandler = TFunction<void()>;

	/** The overlay holding the window; InOnClose runs when the player leaves it. */
	static widgets::Overlay* Create(std::size_t InSeat, const CloseHandler& InOnClose);

	void onEnter() override;
	void onExit() override;
	void update(float InDelta) override;
	bool onTextFieldInsertText(cocos2d::TextFieldTTF* InSender, const char* InText, size_t InLength) override;

private:
	bool init(std::size_t InSeat, const CloseHandler& InOnClose);
	PlayerProfile& GetProfile() const;
	widgets::Button* AddRow(const TFunction<void(), UiCallbackInlineSize>& InOnPress);
	void Refresh();
	void StepProfile(int InDirection);
	void CreateProfile();
	void StepColor(bool bInTurret, int InDirection);
	void ActivateName();
	void StartTyping();
	void FinishTyping(bool bInKeep);
	/** A new preview tank slides in from the side InDirection points to while the old one slides out. */
	void ReplaceTank(int InDirection);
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
	cocos2d::TextFieldTTF* Field{ nullptr };
	cocos2d::EventListenerTouchOneByOne* Pointer{ nullptr };
	model::InputDevice LastDevice{ model::InputDevice::Keyboard };
	bool bWantsTyping{ false };
	/** True from the start of typing until the frame after it ends, so the key that ends it does nothing else. */
	bool bTyping{ false };
	bool bClosed{ false };
};
} // namespace game::view::cocos
