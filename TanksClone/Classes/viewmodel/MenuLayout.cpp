#include "viewmodel/MenuLayout.h"

#include "model/base/ConfigFields.h"
#include "templates/TContainers.h"

namespace game::viewmodel
{

namespace
{
	void ReadMain(const model::ConfigFields& InFields, MainMenuLayout& OutLayout)
	{
		InFields.Read("screen_margin", OutLayout.ScreenMargin);
		InFields.Read("min_fit_factor", OutLayout.MinFitFactor);
		InFields.Read("button_width", OutLayout.ButtonWidth);
		InFields.Read("button_height", OutLayout.ButtonHeight);
		InFields.Read("button_spacing", OutLayout.ButtonSpacing);
		InFields.Read("list_offset_y", OutLayout.ListOffsetY);
	}

	void ReadSettings(const model::ConfigFields& InFields, SettingsLayout& OutLayout)
	{
		InFields.Read("button_width", OutLayout.ButtonWidth);
		InFields.Read("button_height", OutLayout.ButtonHeight);
		InFields.Read("button_spacing", OutLayout.ButtonSpacing);
		InFields.Read("list_center_offset", OutLayout.ListCenterOffset);
		InFields.Read("screen_margin", OutLayout.ScreenMargin);
		InFields.Read("min_fit_factor", OutLayout.MinFitFactor);
		InFields.Read("device_name_chars", OutLayout.DeviceNameChars);
	}

	void ReadUpgrades(const model::ConfigFields& InFields, UpgradesLayout& OutLayout)
	{
		InFields.Read("panel_x", OutLayout.PanelX);
		InFields.Read("panel_width", OutLayout.PanelWidth);
		InFields.Read("button_width", OutLayout.ButtonWidth);
		InFields.Read("button_height", OutLayout.ButtonHeight);
		InFields.Read("node_size", OutLayout.NodeSize);
		InFields.Read("name_gap", OutLayout.NameGap);
		InFields.Read("ring_width", OutLayout.RingWidth);
		InFields.Read("ring_gap", OutLayout.RingGap);
		InFields.Read("ring_segment_gap", OutLayout.RingSegmentGap);
		InFields.Read("link_width", OutLayout.LinkWidth);
		InFields.Read("focus_width", OutLayout.FocusWidth);
		InFields.Read("focus_gap", OutLayout.FocusGap);
		InFields.Read("node_fill", OutLayout.NodeFill);
		InFields.Read("node_ready", OutLayout.NodeReady);
		InFields.Read("node_done", OutLayout.NodeDone);
		InFields.Read("node_locked", OutLayout.NodeLocked);
		InFields.Read("link_on", OutLayout.LinkOn);
		InFields.Read("link_off", OutLayout.LinkOff);
		InFields.Read("ring_empty", OutLayout.RingEmpty);
		InFields.Read("ring_full", OutLayout.RingFull);
		InFields.Read("focus_color", OutLayout.FocusColor);
		InFields.Read("turret_point", OutLayout.TurretPoint);
		InFields.Read("weapons_open_seconds", OutLayout.WeaponsOpenSeconds);
		InFields.Read("weapons_stagger_seconds", OutLayout.WeaponsStaggerSeconds);
		const model::IConfigNode* const Root = InFields.GetNode();
		const model::IConfigNode* const Branches = Root ? Root->FindChild("branches") : nullptr;
		if (!Branches)
		{
			TArray<std::string> ReportMissing;
			InFields.Read("branches", ReportMissing);
			return;
		}
		OutLayout.Branches.Clear();
		for (std::size_t Index = 0; Index < Branches->GetItemCount(); ++Index)
		{
			model::UpgradeBranch Branch;
			if (model::UpgradeTree::ReadBranch(*Branches->GetItem(Index), Branch))
			{
				OutLayout.Branches.PushBack(Branch);
			}
		}
	}

	void ReadLoading(const model::ConfigFields& InFields, LoadingLayout& OutLayout)
	{
		InFields.Read("min_show_time", OutLayout.MinShowTime);
		InFields.Read("start_delay", OutLayout.StartDelay);
	}
}

MenuLayout MenuLayout::FromConfig(const model::IConfigNode* const InNode, TArray<std::string>& OutMissing)
{
	MenuLayout Result;
	const model::ConfigFields Root(InNode, OutMissing);
	ReadMain(Root.Child("main"), Result.Main);
	ReadSettings(Root.Child("settings"), Result.Settings);
	ReadUpgrades(Root.Child("upgrades"), Result.Upgrades);
	ReadLoading(Root.Child("loading"), Result.Loading);
	return Result;
}

} // namespace game::viewmodel
