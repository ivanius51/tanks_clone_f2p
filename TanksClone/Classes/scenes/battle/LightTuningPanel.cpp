#include "scenes/battle/LightTuningPanel.h"

#include <filesystem>
#include <fstream>
#include <optional>
#include <string_view>

#include "core/BuildInfo.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/editor/EditorLibrary.h"
#include "model/editor/LightControlRules.h"
#include "model/editor/LightFeatureTable.h"
#include "model/editor/LitClassesWriter.h"
#include "scenes/GameScene.h"
#include "scenes/MenuScene.h"
#include "scenes/SceneUtils.h"
#include "scenes/battle/BattleCommon.h"
#include "scenes/battle/LevelScenery.h"
#include "services/DevFiles.h"
#include "services/ConfigRefs.h"
#include "services/DepthLook.h"
#include "services/UiStyle.h"
#include "ui/LayoutWidget.h"
#include "ui/WidgetFactory.h"
#include "ui/Widgets.h"

namespace game::view::cocos
{
namespace
{
	constexpr float MaxChannel{ 255.0f };
	constexpr float MaxClassScale{ 2.0f };
	constexpr float PanelGap{ 8.0f };
	constexpr float PanelTop{ 0.97f };
	constexpr GLubyte ActiveOpacity{ 255 };
	constexpr GLubyte InactiveOpacity{ 110 };
	constexpr std::string_view DepthLookConfigId{ "cfg.depth_look" };

	struct LightRow
	{
		const char* Caption;
		float Min;
		float Max;
		float (*Get)(const model::DepthLookSettings&);
		void (*Set)(model::DepthLookSettings&, float);
		std::optional<model::LightControl> Control;
	};

	const LightRow LightRows[]{
		{ "camera pitch", 20.0f, 90.0f, [](const model::DepthLookSettings& S)
			{ return S.GetCamera().GetPitchDeg(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetCamera().SetPitchDeg(V); }, std::nullopt },
		{ "light azimuth", 0.0f, 360.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetAzimuthDeg(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetAzimuthDeg(V); }, std::nullopt },
		{ "light elevation", model::SceneLight::MinElevationDeg, model::SceneLight::MaxElevationDeg, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetElevationDeg(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetElevationDeg(V); }, std::nullopt },
		{ "ambient", 0.0f, 1.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetAmbient().G / MaxChannel; },
			[](model::DepthLookSettings& S, const float V)
			{
				const auto Level{ static_cast<std::uint8_t>(V * MaxChannel) };
				S.GetLight().SetAmbient({ Level, Level, Level });
			},
			std::nullopt },
		{ "highlight", 0.0f, 1.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetHighlightStrength(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetHighlightStrength(V); }, model::LightControl::Highlight },
		{ "rim px", 0.0f, 8.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetRimPx(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetRimPx(V); }, model::LightControl::RimPx },
		{ "edge dark", 0.0f, 1.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetEdgeDark(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetEdgeDark(V); }, model::LightControl::DarkEdge },
		{ "bump", 0.0f, 8.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetBumpStrength(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetBumpStrength(V); }, model::LightControl::Bump },
		{ "shadow opacity", 0.0f, 1.0f, [](const model::DepthLookSettings& S)
			{ return S.GetLight().GetShadowOpacity(); }, [](model::DepthLookSettings& S, const float V)
			{ S.GetLight().SetShadowOpacity(V); }, std::nullopt },
	};

	struct ScaleRow
	{
		const char* Caption;
		float model::LightFeatures::*Member;
		model::LightControl Control;
	};

	const ScaleRow ScaleRows[]{
		{ "highlight x", &model::LightFeatures::HighlightScale, model::LightControl::Highlight },
		{ "dark edge x", &model::LightFeatures::DarkEdgeScale, model::LightControl::DarkEdge },
		{ "bump x", &model::LightFeatures::BumpScale, model::LightControl::Bump },
	};

	constexpr model::LightControl FeatureControls[]{
		model::LightControl::Highlight, model::LightControl::DarkEdge, model::LightControl::Bump,
		model::LightControl::NormalMap, model::LightControl::Flashes, model::LightControl::TileNormals
	};
	static_assert(std::size(FeatureControls) == model::LightFeatureRows.size(), "one control per feature row");
}

void LightTuningPanel::Init(cocos2d::Node& InHost, LevelScenery& InScenery)
{
	Host = &InHost;
	Scenery = &InScenery;
}

void LightTuningPanel::OpenEditor(const model::LightEditorSpawns& InSpawns, const int InSpawnIndex)
{
	bLightEditor = true;
	LightSpawns = InSpawns;
	LightSpawnIndex = InSpawnIndex;
	BuildLightPanels();
}

void LightTuningPanel::Toggle()
{
	if (bLightEditor)
	{
		return;
	}
	if (LightDebugPanel)
	{
		RemoveLightPanels();
		return;
	}
	BuildLightPanels();
}

void LightTuningPanel::RemoveLightPanels()
{
	for (LayoutWidget** const Panel : { &LightDebugPanel, &LightClassPanel, &LightSpawnPanel })
	{
		if (*Panel)
		{
			(*Panel)->removeFromParent();
			*Panel = nullptr;
		}
	}
	LightRowItems.Clear();
	LightScaleItems.Clear();
	LightClassItems.Clear();
	LightFeatureItems.Clear();
}

void LightTuningPanel::ApplyLightEdit()
{
	GameContext::Get<DepthLook>().GetSettings().ApplyToWalls(Scenery->EditSettings());
	Scenery->ApplyTuning();
	RefreshLightControls();
}

void LightTuningPanel::BuildLightPanels()
{
	LightDebugPanel = WidgetFactory::Create(ids::widgets::LightDebug);
	LightDebugPanel->SetText("title", bLightEditor ? "Light editor" : "Lighting (F6 closes)");
	LightDebugPanel->SetText("scales_title", "Class scale");
	LightRowItems = LightDebugPanel->SetListCount("rows", std::size(LightRows));
	for (std::size_t Index = 0; Index < LightRowItems.Size(); ++Index)
	{
		const LightRow& Current{ LightRows[Index] };
		LayoutWidget* const Item = LightRowItems[Index];
		Item->SetText("caption", Current.Caption);
		Item->FindWidget("slider")->SetSliderHandler([this, &Current](const float InFraction)
			{
					Current.Set(GameContext::Get<DepthLook>().EditSettings(), Current.Min + InFraction * (Current.Max - Current.Min));
					ApplyLightEdit(); });
	}
	LightScaleItems = LightDebugPanel->SetListCount("scales", std::size(ScaleRows));
	for (std::size_t Index = 0; Index < LightScaleItems.Size(); ++Index)
	{
		const ScaleRow& Current{ ScaleRows[Index] };
		LightScaleItems[Index]->SetText("caption", Current.Caption);
		LightScaleItems[Index]->FindWidget("slider")->SetSliderHandler([this, &Current](const float InFraction)
			{
					GameContext::Get<DepthLook>().EditSettings().EditClassFeatures(LightEditClass).*Current.Member = InFraction * MaxClassScale;
					ApplyLightEdit(); });
	}

	LightClassPanel = WidgetFactory::Create(ids::widgets::LightClasses);
	LightClassPanel->SetText("classes_title", "Object class");
	LightClassPanel->SetText("features_title", "Light terms");
	LightClassItems = LightClassPanel->SetListCount("classes", model::LitClassCount);
	for (int ClassIndex = 0; ClassIndex < model::LitClassCount; ++ClassIndex)
	{
		LightClassItems[ClassIndex]->SetClickHandler([this, ClassIndex]()
			{
					LightEditClass = static_cast<model::LitClass>(ClassIndex);
					RefreshLightControls(); });
	}
	LightFeatureItems = LightClassPanel->SetListCount("features", model::LightFeatureRows.size());
	for (std::size_t FeatureIndex = 0; FeatureIndex < model::LightFeatureRows.size(); ++FeatureIndex)
	{
		LightFeatureItems[FeatureIndex]->SetClickHandler([this, FeatureIndex]()
			{
					model::LightFeatures& Features{ GameContext::Get<DepthLook>().EditSettings().EditClassFeatures(LightEditClass) };
					const model::LightFeatureRow& Row{ model::LightFeatureRows[FeatureIndex] };
					model::SetLightFeature(Features, Row, !model::GetLightFeature(Features, Row));
					ApplyLightEdit(); });
	}
	RefreshLightControls();

	const cocos2d::Vec2 Origin{ cocos2d::Director::getInstance()->getVisibleOrigin() };
	const cocos2d::Size Visible{ cocos2d::Director::getInstance()->getVisibleSize() };
	const float Top{ Origin.y + Visible.height * (bLightEditor ? PanelTop : DebugPanelY) };
	float Left{ Origin.x + Visible.width * DebugPanelX };
	if (bLightEditor)
	{
		BuildLightSpawnerPanel();
		LightSpawnPanel->setPosition(Left + LightSpawnPanel->getContentSize().width / 2, Top - LightSpawnPanel->getContentSize().height / 2);
		Host->addChild(LightSpawnPanel, ZHud + 2);
		Left += LightSpawnPanel->getContentSize().width + PanelGap;
	}
	LightDebugPanel->setPosition(Left + LightDebugPanel->getContentSize().width / 2, Top - LightDebugPanel->getContentSize().height / 2);
	Host->addChild(LightDebugPanel, ZHud + 2);
	Left += LightDebugPanel->getContentSize().width + PanelGap;
	LightClassPanel->setPosition(Left + LightClassPanel->getContentSize().width / 2, Top - LightClassPanel->getContentSize().height / 2);
	Host->addChild(LightClassPanel, ZHud + 2);
}

void LightTuningPanel::BuildLightSpawnerPanel()
{
	LightSpawnPanel = WidgetFactory::Create(ids::widgets::LightSpawner);
	LightSpawnPanel->SetText("title", "Spawn in the middle");
	const TArray<LayoutWidget*> Buttons{ LightSpawnPanel->SetListCount("spawns", static_cast<std::size_t>(LightSpawns.GetCount())) };
	for (int Index = 0; Index < LightSpawns.GetCount(); ++Index)
	{
		const bool bSelected{ Index == LightSpawnIndex };
		Buttons[static_cast<std::size_t>(Index)]->SetText("text", std::string(bSelected ? "> " : "  ") + LightSpawns.Get(Index).Caption);
		Buttons[static_cast<std::size_t>(Index)]->SetClickHandler([Index]()
			{
					GameContext::Get<DepthLook>().PinTuning();
					SwitchScene(GameScene::CreateLightEditorScene(Index)); });
	}
	const TArray<LayoutWidget*> Actions{ LightSpawnPanel->SetListCount("actions", 2) };
	Actions[0]->SetText("text", "Save to config");
	Actions[0]->SetClickHandler([this, Button = Actions[0]]()
		{ SaveLightClasses(Button); });
	Actions[1]->SetText("text", "Back");
	Actions[1]->SetClickHandler([]()
		{
				GameContext::Get<DepthLook>().ClearPinnedTuning();
				SwitchScene(MenuScene::CreateScene()); });
}

void LightTuningPanel::SaveLightClasses(LayoutWidget* const InButton)
{
	const std::string Root{ GameContext::Get<UiStyle>().GetEditor().DevResourcesRoot };
	std::string Path;
	for (const config_refs::GroupEntry& Entry : config_refs::ListGroupEntries(DepthLookConfigId))
	{
		if (Entry.Id == DepthLookConfigId)
		{
			Path = Entry.Path;
		}
	}
	bool bSaved{ false };
	if (bHasDebugTools && !Root.empty() && !Path.empty() && std::filesystem::is_directory(Root))
	{
		const std::string File{ model::JoinSourcePath(Root, Path) };
		std::ifstream In(File, std::ios::binary);
		std::string Text((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		In.close();
		std::array<model::LightFeatures, model::LitClassCount> Classes;
		for (int ClassIndex = 0; ClassIndex < model::LitClassCount; ++ClassIndex)
		{
			Classes[static_cast<std::size_t>(ClassIndex)] = GameContext::Get<DepthLook>().GetSettings().GetClassFeatures(static_cast<model::LitClass>(ClassIndex));
		}
		if (model::LitClassesWriter::Replace(Text, model::LitClassesWriter::Format(Classes)))
		{
			bSaved = dev_files::Write(Root, Path, Text);
		}
	}
	InButton->SetText("text", bSaved ? "Saved" : "Not saved (no source folder)");
}

void LightTuningPanel::RefreshLightControls()
{
	for (int ClassIndex = 0; ClassIndex < model::LitClassCount; ++ClassIndex)
	{
		const bool bSelected{ ClassIndex == static_cast<int>(LightEditClass) };
		LightClassItems[ClassIndex]->SetText("text", std::string(bSelected ? "> " : "  ") + model::GetLitClassCaption(static_cast<model::LitClass>(ClassIndex)));
	}
	const model::DepthLookSettings& Settings{ GameContext::Get<DepthLook>().GetSettings() };
	const model::LightFeatures& Features{ Settings.GetClassFeatures(LightEditClass) };
	const model::LightFeatures Allowed{ Settings.GetFeatures(LightEditClass) };
	for (std::size_t FeatureIndex = 0; FeatureIndex < model::LightFeatureRows.size(); ++FeatureIndex)
	{
		const model::LightFeatureRow& Row{ model::LightFeatureRows[FeatureIndex] };
		LightFeatureItems[FeatureIndex]->SetText("text", std::string(Row.Caption) + ": " + (model::GetLightFeature(Features, Row) ? "on" : "off"));
		LightFeatureItems[FeatureIndex]->setCascadeOpacityEnabled(true);
		LightFeatureItems[FeatureIndex]->setOpacity(model::IsLightControlActive(Allowed, LightEditClass, FeatureControls[FeatureIndex]) ? ActiveOpacity : InactiveOpacity);
	}
	for (std::size_t Index = 0; Index < LightRowItems.Size(); ++Index)
	{
		const LightRow& Current{ LightRows[Index] };
		const float Value{ Current.Get(Settings) };
		LightRowItems[Index]->SetText("value", FormatTuneValue(Value));
		LightRowItems[Index]->FindWidget("slider")->SetSliderValue((Value - Current.Min) / (Current.Max - Current.Min));
		LightRowItems[Index]->SetEnabled(!Current.Control || model::IsLightControlActive(Allowed, LightEditClass, *Current.Control));
	}
	for (std::size_t Index = 0; Index < LightScaleItems.Size(); ++Index)
	{
		const ScaleRow& Current{ ScaleRows[Index] };
		LightScaleItems[Index]->SetText("value", FormatTuneValue(Features.*Current.Member));
		LightScaleItems[Index]->FindWidget("slider")->SetSliderValue(Features.*Current.Member / MaxClassScale);
		LightScaleItems[Index]->SetEnabled(model::IsLightControlActive(Allowed, LightEditClass, Current.Control));
	}
}
} // namespace game::view::cocos
