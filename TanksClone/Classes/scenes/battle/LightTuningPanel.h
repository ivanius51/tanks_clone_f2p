#pragma once

#include "cocos2d.h"

#include "model/editor/LightEditorSpawns.h"
#include "model/editor/LightFeatures.h"
#include "templates/TContainers.h"

namespace game::view::cocos
{
class LayoutWidget;
class LevelScenery;

/** The lighting sliders and class switches: the debug panels (F6) and the whole lighting editor. */
class LightTuningPanel
{
public:
	void Init(cocos2d::Node& InHost, LevelScenery& InScenery);
	/** The lighting editor: the panels are always shown, with the list of objects to put on the map. */
	void OpenEditor(const model::LightEditorSpawns& InSpawns, int InSpawnIndex);
	void Toggle();

private:
	void BuildLightPanels();
	void BuildLightSpawnerPanel();
	void RemoveLightPanels();
	void RefreshLightControls();
	void ApplyLightEdit();
	void SaveLightClasses(LayoutWidget* InButton);

	cocos2d::Node* Host{ nullptr };
	LevelScenery* Scenery{ nullptr };
	LayoutWidget* LightDebugPanel{ nullptr };
	LayoutWidget* LightClassPanel{ nullptr };
	LayoutWidget* LightSpawnPanel{ nullptr };
	TArray<LayoutWidget*> LightRowItems;
	TArray<LayoutWidget*> LightScaleItems;
	TArray<LayoutWidget*> LightClassItems;
	TArray<LayoutWidget*> LightFeatureItems;
	bool bLightEditor{ false };
	int LightSpawnIndex{ 0 };
	model::LightEditorSpawns LightSpawns;
	model::LitClass LightEditClass{ model::LitClass::Tank };
};
} // namespace game::view::cocos
