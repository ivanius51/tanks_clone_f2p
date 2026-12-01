// #pragma once

// #include <algorithm>
// #include <string>
// #include <string_view>

// #include "cocos2d.h"
// #include "core/ConfigReader.h"
// #include "core/DataConverter.h"
// #include "core/GameConstants.h"
// #include "core/GameContext.h"
// #include "core/ResourceIds.h"
// #include "game/LevelLoader.h"
// #include "game/ObjectsFactory.h"
// #include "game/PhysicsManager.h"
// #include "game/ResourceManifest.h"
// #include "game/objects/Bullet.h"
// #include "game/objects/Tank.h"
// #include "game/objects/Wall.h"
// #include "services/ResourceManager.h"
// #include "tests/TestFramework.h"

// namespace game::tests
// {
// 	inline constexpr float FrameTime = 1.0f / 60.0f;

// 	inline std::string PathOf(const model::ResourceId& InId, const model::ResourceKind InKind)
// 	{
// 		return std::string(GameContext::Get<ResourceManager>().ResolvePath(InId, InKind).View());
// 	}

// 	inline std::string PlayerTankPath()
// 	{
// 		return PathOf(ids::configs::PlayerTank, model::ResourceKind::Config);
// 	}

// 	inline Tank* CreateTank(TestContext& InContext, const std::string& InConfig)
// 	{
// 		auto CurrentTank = GameContext::Get<ObjectsFactory>().CreateFromConfig<Tank>(InConfig, InContext.GetSandbox());
// 		InContext.Expect(CurrentTank != nullptr, "tank " + InConfig + " is created");
// 		return CurrentTank.Get();
// 	}

// 	inline Tank* CreateTankAt(TestContext& InContext, const std::string& InConfig, const cocos2d::Vec2& InPosition)
// 	{
// 		Tank* CurrentTank = CreateTank(InContext, InConfig);
// 		if (CurrentTank)
// 		{
// 			CurrentTank->SetPosition(model::Vec2f(InPosition.x, InPosition.y));
// 			CurrentTank->SetBounds(cocos2d::Rect(0, 0, GridColumns * TileSize, GridRows * TileSize));
// 		}
// 		return CurrentTank;
// 	}

// 	inline Wall* CreateWall(TestContext& InContext, const std::string& InConfig, const cocos2d::Vec2& InPosition)
// 	{
// 		const model::IConfigNode& ConfigData = GameContext::Get<ConfigReader>().GetConfig(InConfig);
// 		model::JsonValue::Object Overrides;
// 		Overrides.InsertOrAssign("position", model::JsonValue(model::Vec2f{ InPosition.x, InPosition.y }));
// 		Overrides.InsertOrAssign("texture_path", model::JsonValue(ResourceManifest::GetTilesetFrame("field", ConfigData.GetValueOr("texture_path", ""))));
// 		auto CurrentWall = GameContext::Get<ObjectsFactory>().CreateFromConfig<Wall>(InConfig, InContext.GetSandbox(), Overrides);
// 		InContext.Expect(CurrentWall != nullptr, "wall " + InConfig + " is created");
// 		return CurrentWall.Get();
// 	}

// 	inline void Advance(const float InSeconds)
// 	{
// 		auto Scheduler = cocos2d::Director::getInstance()->getScheduler();
// 		for (float Time = 0.0f; Time < InSeconds; Time += FrameTime)
// 		{
// 			GameContext::Get<PhysicsManager>().BeginFrame();
// 			Scheduler->update(FrameTime);
// 		}
// 	}

// 	inline int CountBullets()
// 	{
// 		int Count = 0;
// 		GameContext::Get<ObjectsFactory>().ForEachObject(EObjectType::Bullet, [&Count](const FGameObjectHandle& InObject)
// 			{ Count += InObject->IsDestroying() ? 0 : 1; });
// 		return Count;
// 	}

// 	inline Tank* CreateArmedPlayer(TestContext& InContext, const std::string_view InWeaponId)
// 	{
// 		Tank* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
// 		if (!CurrentTank)
// 		{
// 			return nullptr;
// 		}
// 		InContext.Expect(CurrentTank->UnlockWeapon(InWeaponId), std::string(InWeaponId) + " unlocks");
// 		CurrentTank->SelectWeapon(CurrentTank->GetWeaponCount() - 1);
// 		InContext.Expect(CurrentTank->GetActiveWeapon().Id == InWeaponId, std::string(InWeaponId) + " is active");
// 		return CurrentTank;
// 	}

// 	inline LevelData ValidLevel()
// 	{
// 		LevelData CurrentLevel = LevelLoader::CreateEmpty();
// 		CurrentLevel.Rows[GridRows - 1][2] = tiles::PlayerSpawn;
// 		CurrentLevel.Rows[0][0] = tiles::EnemySpawn;
// 		return CurrentLevel;
// 	}

// 	inline bool HasFrame(const std::string& InFrame)
// 	{
// 		return cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(InFrame) != nullptr;
// 	}

// 	inline bool Contains(const TArray<std::string>& InList, std::string_view InItem)
// 	{
// 		return std::find(InList.begin(), InList.end(), InItem) != InList.end();
// 	}

// 	inline TArray<std::string> FramesOf(const std::string& InConfigId)
// 	{
// 		const model::JsonValue::Object ConfigData = GameContext::Get<ObjectsFactory>().ReadValues(InConfigId);
// 		TArray<std::string> CurrentFrames;
// 		CurrentFrames.PushBack(DataConverter::GetString(ConfigData, "texture_path", ""));

// 		const model::JsonValue* const DamageFrames = ConfigData.Find("damage_frames");
// 		if (DamageFrames && DamageFrames->IsArray())
// 		{
// 			for (const model::JsonValue& CurrentFrame : DamageFrames->GetArray())
// 			{
// 				CurrentFrames.PushBack(CurrentFrame.AsString());
// 			}
// 		}

// 		const model::JsonValue* const Animation = ConfigData.Find("move_animation");
// 		if (Animation && Animation->IsObject())
// 		{
// 			const std::string Pattern = DataConverter::GetString(Animation->GetMembers(), "name", "");
// 			for (int Index = 1; Index <= DataConverter::GetInt(Animation->GetMembers(), "frames_count", 0); ++Index)
// 			{
// 				CurrentFrames.PushBack(cocos2d::StringUtils::format(Pattern.c_str(), Index));
// 			}
// 		}
// 		return CurrentFrames;
// 	}

// 	inline void ExpectFrames(TestContext& InContext, const TArray<std::string>& InFrames, const std::string& InWhere)
// 	{
// 		for (const auto& CurrentFrame : InFrames)
// 		{
// 			InContext.Expect(HasFrame(CurrentFrame), InWhere + ": frame '" + CurrentFrame + "' is in a loaded atlas");
// 		}
// 	}

// 	// CoreDataTests.cpp
// 	void AddMathTests(TestSuite& InSuite);
// 	void AddDataTests(TestSuite& InSuite);
// 	void AddResourceTests(TestSuite& InSuite);
// 	void AddResourceIdTests(TestSuite& InSuite);
// 	void AddPortTests(TestSuite& InSuite);
// 	void AddGameContextTests(TestSuite& InSuite);

// 	// CombatTests.cpp
// 	void AddStatsTests(TestSuite& InSuite);
// 	void AddBuffTests(TestSuite& InSuite);
// 	void AddTankTests(TestSuite& InSuite);
// 	void AddWallTests(TestSuite& InSuite);
// 	void AddWeaponTests(TestSuite& InSuite);
// 	void AddNewWeaponTests(TestSuite& InSuite);

// 	// MovementAiTests.cpp
// 	void AddMovementTests(TestSuite& InSuite);
// 	void AddTurnTests(TestSuite& InSuite);
// 	void AddUpgradeTreeTests(TestSuite& InSuite);
// 	void AddAiTests(TestSuite& InSuite);
// 	void AddObjectCastTests(TestSuite& InSuite);
// 	void AddInputActionTests(TestSuite& InSuite);

// 	// RenderUiTests.cpp
// 	void AddDepthLookTests(TestSuite& InSuite);
// 	void AddWidgetLayoutTests(TestSuite& InSuite);
// 	void AddUiStyleTests(TestSuite& InSuite);

// 	// EditorSuiteTests.cpp
// 	void AddEditorTests(TestSuite& InSuite);
// }
