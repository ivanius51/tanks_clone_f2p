#pragma once

#include <type_traits>

#include "cocos2d.h"

#include "model/base/Log.h"

#include "ui/CocosConvert.h"
#include "ui/ScreenFit.h"

namespace game::view::cocos
{
enum class SceneKind
{
	Loading = 1,
	Menu,
	Game,
	Upgrades,
	Editor,
	Settings,
	WidgetEditor
};

constexpr const char* SceneKindName(const SceneKind InKind)
{
	switch (InKind)
	{
	case SceneKind::Loading:
		return "Loading";
	case SceneKind::Menu:
		return "Menu";
	case SceneKind::Game:
		return "Game";
	case SceneKind::Upgrades:
		return "Upgrades";
	case SceneKind::Editor:
		return "Editor";
	case SceneKind::Settings:
		return "Settings";
	case SceneKind::WidgetEditor:
		return "WidgetEditor";
	}
	return "?";
}

template <SceneKind TKind>
class TypedScene : public cocos2d::Scene
{
public:
	static constexpr SceneKind Kind = TKind;

	void onEnterTransitionDidFinish() override
	{
		cocos2d::Scene::onEnterTransitionDidFinish();
		PlaceScene(this, ToCocos(GetScreenLayout().GetDesignOffset()));
	}

protected:
	TypedScene()
	{
		setTag(SceneTag(TKind));
		CenterOnScreen(this);
		model::Log::Info("life + scene %s", SceneKindName(TKind));
	}

	~TypedScene() override
	{
		model::Log::Info("life - scene %s", SceneKindName(TKind));
	}

public:
	static constexpr int SceneTag(const SceneKind InKind) { return SceneTagBase + static_cast<int>(InKind); }

private:
	static constexpr int SceneTagBase = 0x5C000;
};

template <typename TScene>
TScene* SceneCast(cocos2d::Scene* const InScene)
{
	static_assert(std::is_base_of<TypedScene<TScene::Kind>, TScene>::value, "TScene must derive from TypedScene");
	if (InScene && InScene->getTag() == TypedScene<TScene::Kind>::SceneTag(TScene::Kind))
	{
		return static_cast<TScene*>(InScene);
	}
	return nullptr;
}
} // namespace game::view::cocos
