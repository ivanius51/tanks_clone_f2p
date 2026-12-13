#include "scenes/battle/TileTuningPanel.h"

#include "core/ResourceIds.h"
#include "scenes/battle/BattleCommon.h"
#include "scenes/battle/LevelScenery.h"
#include "ui/LayoutWidget.h"
#include "ui/WidgetFactory.h"
#include "ui/Widgets.h"

namespace game::view::cocos
{
void TileTuningPanel::Toggle(cocos2d::Node& InHost, LevelScenery& InScenery)
{
	if (Panel)
	{
		Panel->removeFromParent();
		Panel = nullptr;
		return;
	}
	if (!InScenery.GetWallMerge())
	{
		return;
	}
	struct Row
	{
		const char* Caption;
		float Min;
		float Max;
		float (*Get)(const model::TileMergeSettings&);
		void (*Set)(model::TileMergeSettings&, float);
	};
	static const Row Rows[]{
		{ "size", 0.6f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetSize(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetSize(V); } },
		{ "hard border", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetHardBorder(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetHardBorder(V); } },
		{ "plaster", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetPlaster(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetPlaster(V); } },
		{ "cracks", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetCracks(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetCracks(V); } },
		{ "brick top rows", 1.0f, 6.0f, [](const model::TileMergeSettings& S)
			{ return S.GetBrickTopRows(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetBrickTopRows(V); } },
		{ "wall corners", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetMaterial(model::EMergeMaterial::Brick).CornerSharpness; }, [](model::TileMergeSettings& S, const float V)
			{
S.SetCornerSharpness(model::EMergeMaterial::Brick, V); S.SetCornerSharpness(model::EMergeMaterial::Stone, V); S.SetCornerSharpness(model::EMergeMaterial::Wood, V); S.SetCornerSharpness(model::EMergeMaterial::Road, V); } },
		{ "roundness", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetRoundness(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetRoundness(V); } },
		{ "floor hard border", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetFloorHardBorder(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetFloorHardBorder(V); } },
		{ "shadow opacity", 0.0f, 1.0f, [](const model::TileMergeSettings& S)
			{ return S.GetShadowOpacity(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetShadowOpacity(V); } },
		{ "overlay", 0.0f, 0.6f, [](const model::TileMergeSettings& S)
			{ return S.GetOverlayAmount(); }, [](model::TileMergeSettings& S, const float V)
			{ S.SetOverlayAmount(V); } },
	};
	const model::TileMergeSettings& Shown{ InScenery.EditSettings() };
	Panel = WidgetFactory::Create(ids::widgets::TileMergeDebug);
	Panel->SetText("title", "Tile merge (F5 closes)");
	const TArray<LayoutWidget*> Items{ Panel->SetListCount("rows", std::size(Rows)) };
	for (std::size_t Index = 0; Index < Items.Size(); ++Index)
	{
		const Row& Current{ Rows[Index] };
		LayoutWidget* const Item = Items[Index];
		Item->SetText("caption", Current.Caption);
		LayoutWidget* const Slider = Item->FindWidget("slider");
		const auto ShowValue = [Item](const float InValue)
		{
			Item->SetText("value", FormatTuneValue(InValue));
		};
		const float Start{ Current.Get(Shown) };
		ShowValue(Start);
		Slider->SetSliderValue((Start - Current.Min) / (Current.Max - Current.Min));
		Slider->SetSliderHandler([&InScenery, Item, &Current](const float InFraction)
			{
					const float Value{ Current.Min + InFraction * (Current.Max - Current.Min) };
					model::TileMergeSettings& Settings{ InScenery.EditSettings() };
					Current.Set(Settings, Value);
					Item->SetText("value", FormatTuneValue(Current.Get(Settings)));
					InScenery.ApplyTuning(); });
	}
	const cocos2d::Vec2 Origin{ cocos2d::Director::getInstance()->getVisibleOrigin() };
	const cocos2d::Size Visible{ cocos2d::Director::getInstance()->getVisibleSize() };
	Panel->setPosition(Origin + cocos2d::Vec2(Visible.width * DebugPanelX + Panel->getContentSize().width / 2, Visible.height * DebugPanelY - Panel->getContentSize().height / 2));
	InHost.addChild(Panel, ZHud + 2);
}
} // namespace game::view::cocos
