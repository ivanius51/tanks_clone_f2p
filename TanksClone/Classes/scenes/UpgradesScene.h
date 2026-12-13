#pragma once

#include <string>

#include "cocos2d.h"

#include "model/progression/UpgradeTree.h"
#include "scenes/TypedScene.h"
#include "viewmodel/MenuLayout.h"
#include "templates/TContainers.h"

namespace game::model
{
struct Vec2f;
}

namespace game
{
struct UpgradeDef;
struct PlayerProfile;
}

namespace game::view::cocos
{
namespace widgets
{
	class Button;
}

class LayoutWidget;

/**
 * The shop as a blueprint of the player's tank, seen from the top and from the side. Vehicle upgrades are round nodes
 * linked to the part they improve; the weapons are a row of tabs above the turret, and the picked weapon's upgrades
 * show in a box. Arrows or a tap move the focus, the side panel tells what the focused upgrade does and buys it.
 * With several local profiles the panel also picks whose tank is being improved; that profile pays.
 */
class UpgradesScene : public TypedScene<SceneKind::Upgrades>
{
public:
	static cocos2d::Scene* CreateScene();

	bool init() override;
	void update(float InDelta) override;

	/**
	 * Debug builds, opened from the widget editor: the same screen with the nodes and the squares where branches start
	 * dragged by the mouse. A branch's first node moves the whole line, a later one sets its spacing. Save writes
	 * configs/ui/screen_layout.json; Back returns to the widget editor.
	 */
	static cocos2d::Scene* CreateLayoutEditor();

	CREATE_FUNC(UpgradesScene);

	void onExit() override;

private:
	struct NodeView
	{
		LayoutWidget* Root{ nullptr };
		cocos2d::DrawNode* Frame{ nullptr };
	};

	void BuildBlueprint();
	void BuildTree();
	void BuildWeaponTabs();
	void BuildTabs();
	void SetWeaponsOpen(bool bInOpen);
	cocos2d::Vec2 GetTabTarget(int InTab) const;
	void BuildPanel();
	void AddInput();
	NodeView CreateNodeView(const std::string& InIcon, const std::string& InNameKey, const cocos2d::Vec2& InPosition);
	/** A tap on a node or a weapon: focuses it, and confirms what is already focused. */
	void Click(int InIndex);
	void Refresh();
	void RefreshNode(int InIndex);
	void RefreshTab(int InTab);
	void DrawTabLinks();
	void RefreshPanel();
	std::string DescribeEffect(const UpgradeDef& InUpgrade) const;
	void SetFocus(int InIndex);
	void Move(const model::Vec2f& InDirection);
	void Confirm();
	PlayerProfile& Buyer() const;
	/** The next (or with -1 the previous) local profile. */
	void CycleProfile(int InStep);
	bool IsShown(int InIndex) const;
	bool IsTab(int InIndex) const;
	bool IsWeaponBranch(const std::string& InBranch) const;
	bool IsWeaponUnlocked(const std::string& InBranch) const;
	int GetFocusCount() const;
	cocos2d::Vec2 GetFocusPosition(int InIndex) const;
	int FindNodeAt(const cocos2d::Vec2& InPoint) const;
	/** What a drag moves: a branch's origin, or its node on step Step (0 is the anchor). */
	struct Handle
	{
		int Branch{ -1 };
		int Step{ -1 };
	};

	void OpenLayoutEditor();
	/** To the menu, or from the layout editor back to the widget editor. */
	void Leave();
	Handle FindHandle(const cocos2d::Vec2& InPoint) const;
	void DragHandle(const cocos2d::Vec2& InPoint);
	void ApplyBranches();
	void DrawHandles();
	void SaveLayout();
	bool HasUnsavedEdits() const;
	/** The layout editor's grid of icons for the focused upgrade; a pick or a press beside it closes it. */
	void OpenIconPicker();
	void PickIcon(const cocos2d::Vec2& InPoint);
	std::string GetRequirementText(const UpgradeDef& InUpgrade) const;

	model::UpgradeTree Tree;
	TArray<const UpgradeDef*> Upgrades;
	TArray<NodeView> Views;
	TArray<NodeView> Tabs;
	std::string SelectedWeapon;
	TArray<viewmodel::UpgradeWeaponTab> WeaponTabs;
	TArray<cocos2d::Vec2> TabHomes;
	bool bWeaponsOpen{ false };
	cocos2d::DrawNode* Links{ nullptr };
	cocos2d::DrawNode* TabLinks{ nullptr };
	float WeaponsMoveLeft{ 0.0f };
	cocos2d::DrawNode* FocusRing{ nullptr };
	LayoutWidget* BoxTitle{ nullptr };
	LayoutWidget* Texts{ nullptr };
	widgets::Button* Buy{ nullptr };
	widgets::Button* ProfilePick{ nullptr };
	std::size_t BuyerIndex{ 0 };
	int Focused{ 0 };
	TArray<model::UpgradeTreeNode> Placed;
	TArray<model::UpgradeBranch> Branches;
	/** The branches as the file has them, to write only what moved. */
	TArray<model::UpgradeBranch> SavedBranches;
	bool bEditingLayout{ false };
	/** Back was pressed with unsaved moves: the next one leaves. */
	bool bDiscardAsked{ false };
	LayoutWidget* PanelButtons{ nullptr };
	Handle Dragged;
	int Pressed{ -1 };
	cocos2d::Vec2 PressPoint;
	bool bDragging{ false };
	cocos2d::Node* IconPicker{ nullptr };
	TArray<std::pair<std::string, cocos2d::Vec2>> PickerIcons;
	/** Node index and its new icon, not saved yet. */
	TArray<std::pair<int, std::string>> NewIcons;
	cocos2d::DrawNode* Handles{ nullptr };
	widgets::Button* Save{ nullptr };
	cocos2d::Label* EditMessage{ nullptr };
};
} // namespace game::view::cocos
