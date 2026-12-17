#pragma once

#include "cocos2d.h"

#include "game/objects/Vehicle.h"
#include "model/input/DeviceRegistry.h"
#include "scenes/TypedScene.h"
#include "templates/TContainers.h"
#include "ui/Widgets.h"

namespace game
{
class TankCondition;
}

namespace game::view::cocos
{
namespace widgets
{
	class Overlay;
}

class LayoutWidget;

class MenuScene : public TypedScene<SceneKind::Menu>
{
public:
	static cocos2d::Scene* CreateScene();

	bool init() override;
	void onEnterTransitionDidFinish() override;
	void onExit() override;
	void update(float InDelta) override;

	CREATE_FUNC(MenuScene);

	void ShowCredits();
	bool IsPreviewLayoutReady() const { return bPreviewTransitionReady && bPreviewLayoutReady; }

private:
	void StartNewGame();
	void ContinueGame();
	void AskNewGame();
	void ShowDebugMenu();
	void ShowProfileEditor();
	/** Writes the current numbers into the open profile editor. */
	void RefreshProfileEditor();
	void ShowGalleries();
	void ShowStatus();
	void ShowGarageTank(LayoutWidget& InGarage, const TankCondition& InCondition);
	void ShowSeatTank(LayoutWidget& InSeat);
	void RefreshSeat();
	void RefreshPreviewLayout();
	void ToggleSeat();
	void ShowProfileWindow(std::size_t InSeat);
	void AskJoin(model::DeviceId InDevice);
	void WaitForJoin();
	void ClosePopup();
	void ShowCustomMenu(const TArray<widgets::Overlay::ButtonSpec>& InCampaignButtons);

	LayoutWidget* Group{ nullptr };
	cocos2d::Node* GarageStage{ nullptr };
	widgets::Overlay* ProfileOverlay{ nullptr };
	FVehicleHandle GarageTank;
	FVehicleHandle SeatTank;
	cocos2d::Node* SeatStage{ nullptr };
	/** 1 while the seat tank's hatch is open (nobody drives it), 0 once closed, -1 before it was set. */
	int SeatHatchOpen{ -1 };
	cocos2d::Node* JoinPopup{ nullptr };
	widgets::Button* SeatButton{ nullptr };
	/** What the seat card shows now (empty: not drawn yet), and whether the popup is waiting for any device. */
	std::string SeatShown;
	widgets::Button* SeatProfileButton{ nullptr };
	widgets::Button* SeatRepairButton{ nullptr };
	widgets::ButtonList* MenuButtons{ nullptr };
	bool bWaitingJoin{ false };
	bool bPreviewTransitionReady{ false };
	bool bPreviewLayoutReady{ false };
};
} // namespace game::view::cocos
