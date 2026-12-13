#pragma once

#include <utility>

#include "cocos2d.h"

#include "model/editor/EditorPalette.h"
#include "model/editor/EditorTools.h"
#include "model/base/MathTypes.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "ui/LayoutWidget.h"

namespace game::view::cocos
{
/** The right-click menu of the editor's map. */
class EditorContextMenu
{
public:
	using ActionHandler = TFunction<void(model::EditorMenuAction), 64>;

	void Attach(cocos2d::Node* InParent);
	void Open(const model::Vec2f& InPoint, const model::EditorMenuContext& InContext, const ActionHandler& InOnAction);
	void Close();
	bool IsOpen() const { return Layer != nullptr && Layer->getChildrenCount() > 0; }
	LayoutWidget* GetLine(model::EditorMenuAction InAction) const;

private:
	cocos2d::Node* Layer{ nullptr };
	TArray<std::pair<model::EditorMenuAction, LayoutWidget*>> Lines;
};
} // namespace game::view::cocos
