#pragma once

#include <string>

#include "cocos2d.h"

#include "templates/TContainers.h"

namespace game::model
{
struct JsonNumber;
}

namespace game::view::cocos
{
class LayoutWidget;

/**
 * The effects editor (debug builds): picks an effect of configs/looks/effects.json, replays it in the middle of the map
 * and moves its numbers with sliders. Save writes the file back into the source tree; the running game reads it again
 * only after a restart. It shows the numbers the effect already has; a new key is added in the file.
 */
class EffectsEditorPanel
{
public:
	void Open(cocos2d::Node& InHost, cocos2d::Node& InWorld, const cocos2d::Vec2& InSpot);
	/** Picks an effect by its id in the file; false when there is none. */
	bool Select(const std::string& InEffect);

private:
	void BuildList();
	void BuildNumbers();
	void Play();
	void SetNumber(int InIndex, float InFraction);
	void Save();
	float GetMax(const model::JsonNumber& InNumber) const;
	std::string GetSourcePath() const;

	cocos2d::Node* Host{ nullptr };
	cocos2d::Node* World{ nullptr };
	cocos2d::Vec2 Spot;
	LayoutWidget* List{ nullptr };
	LayoutWidget* Numbers{ nullptr };
	std::string Text;
	TArray<std::string> Effects;
	int Selected{ 0 };
	int Page{ 0 };
	std::string Section;
	/** The sliders' upper ends, fixed while an effect is open so a slider does not rescale under the mouse. */
	TArray<float> Maxima;
	TArray<LayoutWidget*> Rows;
	/** Which number of the effect each row moves. */
	TArray<int> RowNumbers;
};
} // namespace game::view::cocos
