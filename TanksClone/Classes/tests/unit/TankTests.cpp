#include "tests/unit/HeadlessOnly.h"
#include "tests/unit/TankTests.h"
#include "tests/unit/UnitTestHelpers.h"

#include "ports/ILogSink.h"
#include <algorithm>
#include <fstream>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <thread>
#include "2d/CCFontAtlas.h"
#include "2d/CCFontAtlasCache.h"
#include "ui/CocosConvert.h"
#include "core/ConfigReader.h"
#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/JsonConfigNode.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "templates/TFunctionRef.h"
#include "templates/TManagerSet.h"
#include "templates/TObjectPool.h"
#include "templates/TRingBuffer.h"
#include "templates/TSlotMap.h"
#include "templates/TStoredString.h"
#include "templates/TUniquePtr.h"
#include "templates/TTemplateHelper.h"
#include "core/ObjectCast.h"
#include "core/ResourceIds.h"
#include "templates/TTypeList.h"
#include "game/GroundShadow.h"
#include "game/ShadowLayer.h"
#include "game/ai/AiQueries.h"
#include "game/ai/AiSettings.h"
#include "game/ai/AiSettingsLoader.h"
#include "game/components/Ability.h"
#include "game/components/Buff.h"
#include "game/components/Stats.h"
#include "game/components/StatsLoader.h"
#include "game/EnemyCatalog.h"
#include "game/EnemyCatalogLoader.h"
#include "game/EnemySpawner.h"
#include "game/LevelDataLoader.h"
#include "game/LevelLoader.h"
#include "game/objects/Bullet.h"
#include "game/objects/Tank.h"
#include "game/objects/TankLoader.h"
#include "game/objects/Wall.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/PlayerControls.h"
#include "game/TankTilt.h"
#include "model/InputBindings.h"
#include "model/CloakCycle.h"
#include "model/CampaignList.h"
#include "model/CustomLibrary.h"
#include "model/DamageState.h"
#include "model/DepthLookSettings.h"
#include "model/LightControlRules.h"
#include "model/LightEditorSpawns.h"
#include "model/LitClassesWriter.h"
#include "services/DepthLook.h"
#include "services/SpriteLight.h"
#include "model/PointLights.h"
#include "model/GraphicsQuality.h"
#include "model/GridPath.h"
#include "model/Animation.h"
#include "model/BarMeter.h"
#include "model/HoverBook.h"
#include "model/MapCamera.h"
#include "model/VisibilityMap.h"
#include "model/RichText.h"
#include "model/MusicDirector.h"
#include "model/ScriptCamera.h"
#include "model/ScriptPlayer.h"
#include "model/BulletClash.h"
#include "model/AiFeatureSet.h"
#include "model/AiTactic.h"
#include "model/CampWatch.h"
#include "model/AiTactics.h"
#include "model/ConfigCatalog.h"
#include "model/Cooldown.h"
#include "model/Countdown.h"
#include "model/GameEvents.h"
#include "model/GameObject.h"
#include "model/PhysicsObject.h"
#include "model/Scheduler.h"
#include "ports/IObjectVisual.h"
#include "viewmodel/GameObjectState.h"
#include "model/TimerManager.h"
#include "templates/TTimeBudget.h"
#include "model/SimulationClock.h"
#include "model/DropTimer.h"
#include "model/WeightedTable.h"
#include "model/PhaseTracker.h"
#include "model/LobFlight.h"
#include "model/RepairPicker.h"
#include "model/ShotSide.h"
#include "model/InputContextStack.h"
#include "platform/cocos/CocosKeyboardInput.h"
#include "platform/cocos/LegacyProfile.h"
#include "platform/SplashWindow.h"
#include "ports/IAudioOutput.h"
#include "ports/IStorage.h"
#include "services/ProfileSerializer.h"
#include "model/EditorLayout.h"
#include "model/EditorPalette.h"
#include "model/GroundMap.h"
#include "model/LevelLegend.h"
#include "services/ConfigRefs.h"
#include "services/LevelLegendManager.h"
#include "model/JsonValue.h"
#include "model/MathTypes.h"
#include "model/Random.h"
#include "model/NodeNavigator.h"
#include "model/TurnState.h"
#include "model/ArcTurn.h"
#include "model/ChargeState.h"
#include "model/UpgradeTree.h"
#include "model/AchievementBook.h"
#include "model/DeathPenalty.h"
#include "model/DifficultyBook.h"
#include "model/DropRoller.h"
#include "model/RefCounted.h"
#include "platform/AllocationCounter.h"
#include "model/ResourceStatus.h"
#include "model/ResourceTable.h"
#include "model/ScreenLayout.h"
#include "model/WidgetLayout.h"
#include "model/TextSize.h"
#include "model/CellGrid.h"
#include "model/WorkQueue.h"
#include "scenes/WidgetEditorScene.h"
#include "scenes/MenuScene.h"
#include "scenes/SettingsScene.h"
#include "services/ResourceHolder.h"
#include "services/ResourceLoadJob.h"
#include "services/AudioManager.h"
#include "services/DisplaySettings.h"
#include "services/ResourceManager.h"
#include "ui/LayoutWidget.h"
#include "ui/WidgetFactory.h"
#include "viewmodel/MenuEditSession.h"
#include "viewmodel/ViewDef.h"
#include "viewmodel/WidgetDef.h"
#include "viewmodel/WidgetEditSession.h"
#include "services/GlyphCoverage.h"
#include "services/ProfileManager.h"
#include "ui/RenderOrder.h"
#include "services/StringsManager.h"
#include "services/UiStyle.h"
#include "services/UpgradeManager.h"
#include "services/AchievementManager.h"
#include "tests/EditorHistoryTests.h"
#include "tests/CollisionTests.h"
#include "tests/TileMergeTests.h"
#include "tests/EditorLayoutTests.h"
#include "tests/EditorLibraryTests.h"
#include "tests/EditorToolsTests.h"
#include "tests/Showcase.h"
#include "tests/TestSelection.h"
#include "ui/Widgets.h"
#include <windows.h>
#include <unistd.h>

namespace game::tests
{
void AddTankTests(TestSuite& InSuite)
{
	InSuite.Add("Tank: armor reduces damage but a hit always hurts", [](TestContext& InContext)
		{
						Tank* Heavy = CreateTank(InContext, "configs/objects/movables/tanks/enemies/Heavy.json"); // armor 1
						if (!Heavy)
						{
							return;
						}
						const int Before = Heavy->GetHealth();
						Heavy->ApplyDamage(4, ETeam::Player);
						InContext.ExpectEqual(Heavy->GetHealth(), Before - 3, "4 damage - 1 armor");
						Heavy->ApplyDamage(1, ETeam::Player);
						InContext.ExpectEqual(Heavy->GetHealth(), Before - 4, "a weak hit still does 1"); });

	InSuite.Add("Tank: a destroyed tank leaves a wreck that blocks and breaks after two player hits", [](TestContext& InContext)
		{
						Tank* const Victim = CreateTank(InContext, "configs/objects/movables/tanks/enemies/Basic.json"); // health 6, armor 0
						if (!Victim)
						{
							return;
						}
						const cocos2d::Vec2 Spot = Victim->GetPositionVec2();
						auto& Factory = GameContext::Get<ObjectsFactory>();
						auto FindWreck = [&Factory, Spot]()
							{
								Wall* Found = nullptr;
								Factory.ForEachObject<Wall>([&Found, Spot](Wall& InWall)
									{
										if (!InWall.IsDestroying() && InWall.GetVisual() && InWall.GetPositionVec2().distance(Spot) < 1.0f)
										{
											Found = &InWall;
										}
									});
								return Found;
							};
						Victim->ApplyDamage(Victim->GetHealth(), ETeam::Player);
						Wall* const Wreck = FindWreck();
						InContext.Expect(Wreck != nullptr, "a wreck is left where the tank was");
						if (!Wreck)
						{
							return;
						}
						InContext.Expect(Wreck->Blocks(cocos2d::Rect(Spot.x - 1.0f, Spot.y - 1.0f, 2.0f, 2.0f)), "the wreck blocks");
						const cocos2d::Rect Box = Wreck->GetCollisionRect();
						Wreck->Chip(Box, model::HitSide::Bottom, 1, 2, false);
						InContext.Expect(FindWreck() != nullptr, "one hit is not enough");
						Wreck->Chip(Box, model::HitSide::Bottom, 1, 2, false);
						InContext.Expect(FindWreck() == nullptr, "the second hit breaks it"); });

	InSuite.Add("Tank tilt: the turret rises straight up on screen by the same height in every facing", [](TestContext& InContext)
		{
						const TankTilt Tilt{ TankTiltSettings() };
						model::DepthLookSettings Depth;
						Depth.GetCamera().SetPitchDeg(60.0f);
						Depth.GetHeights().SetCaster(model::DepthCaster::Turret, 0.2f);
						Depth.GetLight().SetAzimuthDeg(135.0f);
						Depth.GetLight().SetElevationDeg(45.0f);
						constexpr float TestTileSize = 32.0f;
						const float ExpectedLift = Depth.GetCamera().GetLift(0.2f) * TestTileSize;
						const cocos2d::Size HullSize(32.0f, 29.0f);
						for (const float Rotation : { 0.0f, 90.0f, 180.0f, 270.0f })
						{
							cocos2d::Sprite* const Hull = cocos2d::Sprite::create();
							Hull->setContentSize(HullSize);
							Hull->setPosition(200.0f, 200.0f);
							Hull->setRotation(Rotation);
							InContext.GetSandbox()->addChild(Hull);
							cocos2d::Sprite* const Turret = cocos2d::Sprite::create();
							Turret->setContentSize(cocos2d::Size(16.0f, 16.0f));
							Turret->setName("turret");
							Turret->setPosition(HullSize.width / 2, HullSize.height / 2);
							Hull->addChild(Turret, 10);
							Tilt.Update(*Hull, Depth, TestTileSize);
							const cocos2d::Vec2 Center = Hull->convertToWorldSpace(cocos2d::Vec2(HullSize.width / 2, HullSize.height / 2));
							const cocos2d::Vec2 TurretAt = Turret->convertToWorldSpace(cocos2d::Vec2(8.0f, 8.0f));
							const cocos2d::Vec2 Lift = TurretAt - Center;
							InContext.ExpectNear(Lift.x, 0.0f, 0.05f, "no sideways drift");
							InContext.ExpectNear(Lift.y, ExpectedLift, 0.05f, "the lift is the camera's lift of the turret height");
							const cocos2d::Node* const Shadow = Hull->getChildByName("tilt_turret_shadow");
							if (Shadow)
							{
								const cocos2d::Vec2 Fall = Shadow->convertToWorldSpace(cocos2d::Vec2(8.0f, 8.0f)) - Hull->convertToWorldSpace(Turret->getPosition() + cocos2d::Vec2(8.0f, 8.0f));
								const model::Vec2f Expected = Depth.GetScreenShadow(0.2f) * TestTileSize + model::Vec2f(0.0f, ExpectedLift);
								InContext.Expect(std::abs(Fall.x - Expected.X) < 0.05f && std::abs(Fall.y - Expected.Y) < 0.05f, "the turret shadow is the drawn turret moved away from the light, the same in every facing");
							}
							InContext.Expect(Shadow != nullptr, "the turret has a shadow");
							Hull->removeFromParent();
						} });

	InSuite.Add("Tank: a big overkill leaves a wreck with 1 health", [](TestContext& InContext)
		{
						Tank* const Victim = CreateTank(InContext, "configs/objects/movables/tanks/enemies/Basic.json");
						if (!Victim)
						{
							return;
						}
						const cocos2d::Vec2 Spot = Victim->GetPositionVec2();
						Victim->ApplyDamage(Victim->GetHealth() + Victim->GetMaxHealth(), ETeam::Player);
						InContext.ExpectEqual(Victim->GetLastOverkill(), Victim->GetMaxHealth(), "overkill is the damage past zero");
						Wall* Wreck = nullptr;
						GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&Wreck, Spot](Wall& InWall)
							{
								if (!InWall.IsDestroying() && InWall.GetVisual() && InWall.GetPositionVec2().distance(Spot) < 1.0f)
								{
									Wreck = &InWall;
								}
							});
						InContext.Expect(Wreck != nullptr, "a wreck is left");
						if (Wreck)
						{
							InContext.ExpectEqual(Wreck->GetMask().GetCellHealth(0, 0), 1, "only 1 health left");
						} });

	InSuite.Add("Tank: a shield absorbs everything", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateTank(InContext, PlayerTankPath());
						if (!CurrentTank)
						{
							return;
						}
						CurrentTank->GetBuffs().Add(*GameContext::Get<BuffCatalog>().Find("shield"));
						CurrentTank->RefreshStats();
						const int Before = CurrentTank->GetHealth();
						CurrentTank->ApplyDamage(100, ETeam::Enemy);
						InContext.ExpectEqual(CurrentTank->GetHealth(), Before, "no damage under the shield");
						InContext.Expect(!CurrentTank->IsDestroying(), "still alive"); });

	InSuite.Add("Tank: damage past the health destroys it and reports the kill", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateTank(InContext, "configs/objects/movables/tanks/enemies/Basic.json");
						if (!CurrentTank)
						{
							return;
						}
						bool bKilled = false;
						CurrentTank->SetOnKilledCallback([&bKilled](GameObject&) { bKilled = true; });
						CurrentTank->ApplyDamage(CurrentTank->GetMaxHealth() + 10, ETeam::Player);
						InContext.Expect(bKilled, "the kill callback fired");
						InContext.Expect(CurrentTank->IsDestroying(), "the tank is being removed");
						InContext.ExpectEqual(CurrentTank->GetHealth(), 0, "health is 0"); });

	InSuite.Add("Tank: firing uses ammo and needs a reload", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateTank(InContext, PlayerTankPath());
						if (!CurrentTank)
						{
							return;
						}
						const int CurrentAmmo = CurrentTank->GetAmmo();
						InContext.Expect(CurrentAmmo > 0, "starts with ammo");
						InContext.Expect(CurrentTank->Shoot(), "the first shot is fired");
						InContext.ExpectEqual(CurrentTank->GetAmmo(), CurrentAmmo - 1, "one shell used");
						InContext.Expect(!CurrentTank->Shoot(), "no second shot while reloading");
						InContext.Expect(CurrentTank->GetReloadProgress() < 1.0f, "reload in progress");

						auto CurrentBullet = GameContext::Get<ObjectsFactory>().FindObjectIf([](const FGameObjectHandle& InObject) { return InObject->GetType() == EObjectType::Bullet; });
						InContext.Expect(CurrentBullet != nullptr, "a bullet exists");
						InContext.Expect(CurrentBullet && CurrentBullet->GetTeam() == ETeam::Player, "the bullet belongs to the shooter's team"); });

	InSuite.Add("Tank: an enemy has unlimited ammo", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateTank(InContext, "configs/objects/movables/tanks/enemies/Basic.json");
						if (CurrentTank)
						{
							InContext.Expect(CurrentTank->HasUnlimitedAmmo(), "unlimited ammo");
						} });

	InSuite.Add("Tank: the shield skill works once, then recharges", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateTank(InContext, PlayerTankPath());
						if (!CurrentTank)
						{
							return;
						}
						InContext.Expect(CurrentTank->GetAbilityCount() >= 2, "the player has a second skill");
						InContext.Expect(CurrentTank->UseSecondaryAbility(), "the shield is used");
						InContext.Expect(CurrentTank->GetBuffs().IsInvulnerable(), "the shield is up");
						InContext.Expect(!CurrentTank->UseSecondaryAbility(), "it cannot be used again at once");
						const Ability* Shield = CurrentTank->GetAbility(1);
						InContext.Expect(Shield && Shield->GetReadiness() < 1.0f, "it is recharging");
						InContext.Expect(Shield && Shield->GetCooldownRemaining() > 0.0f, "with time left"); });

	InSuite.Add("Upgrades: bought levels change the tank's stats", [](TestContext& InContext)
		{
			auto& CurrentProfile = GameContext::Get<ProfileManager>().Get();
			const auto Saved = CurrentProfile.Upgrades;

			Tank* Plain = CreateTank(InContext, PlayerTankPath());
			const int CurrentAmmo = Plain ? Plain->GetMaxAmmo() : 0;
			const int CurrentDamage = Plain ? Plain->GetShotDamage(Plain->GetActiveWeapon()) : 0;
			const int Armor = Plain ? Plain->GetArmor() : 0;

			CurrentProfile.Upgrades["ammo_capacity"] = 2;
			CurrentProfile.Upgrades["cannon_damage"] = 1;
			CurrentProfile.Upgrades["armor"] = 3;
			Tank* Upgraded = CreateTank(InContext, PlayerTankPath());
			if (Upgraded)
			{
				GameContext::Get<UpgradeManager>().ApplyTo(*Upgraded);
				InContext.ExpectEqual(Upgraded->GetMaxAmmo(), CurrentAmmo + 10, "ammo capacity +5 x 2");
				InContext.ExpectEqual(Upgraded->GetShotDamage(Upgraded->GetActiveWeapon()), CurrentDamage + 1, "cannon damage +1");
				InContext.ExpectEqual(Upgraded->GetArmor(), Armor + 3, "armor +1 x 3");
				InContext.ExpectEqual(Upgraded->GetAmmo(), Upgraded->GetMaxAmmo(), "the tank is refilled");
			}
			CurrentProfile.Upgrades = Saved; // the profile is never saved in tests, but keep it clean
		});

	InSuite.Add("Upgrades: move speed and max health levels reach the tank", [](TestContext& InContext)
		{
						auto& CurrentProfile = GameContext::Get<ProfileManager>().Get();
						const auto Saved = CurrentProfile.Upgrades;

						Tank* Plain = CreateTank(InContext, PlayerTankPath());
						const float Speed = Plain ? Plain->GetStats().Get(StatType::Speed) : 0.0f;
						const int MaxHealth = Plain ? Plain->GetMaxHealth() : 0;

						CurrentProfile.Upgrades["move_speed"] = 2;
						CurrentProfile.Upgrades["max_hp"] = 3;
						Tank* Upgraded = CreateTank(InContext, PlayerTankPath());
						if (Upgraded)
						{
							GameContext::Get<UpgradeManager>().ApplyTo(*Upgraded);
							InContext.Expect(std::fabs(Upgraded->GetStats().Get(StatType::Speed) - Speed * 1.21f) < 0.01f, "move speed x1.1 x 2");
							InContext.ExpectEqual(Upgraded->GetMaxHealth(), MaxHealth + 6, "max health +2 x 3");
							InContext.ExpectEqual(Upgraded->GetHealth(), Upgraded->GetMaxHealth(), "the tank is healed to the new maximum");
						}
						CurrentProfile.Upgrades = Saved; });

	InSuite.Add("Drops: every miss raises the chance by the pity step, a drop resets it", [](TestContext& InContext)
		{
						model::DropRoller Roller;
						Roller.SetTables({ { "t", 0.0f, 0.25f,{ { "a", 1 } } } });
						model::Random Rng(7);
						InContext.ExpectNear(Roller.GetCurrentChance("t"), 0.0f, 0.001f, "starts at the base chance");
						InContext.Expect(!Roller.Roll("t", Rng).has_value(), "0% never drops");
						InContext.ExpectNear(Roller.GetCurrentChance("t"), 0.25f, 0.001f, "one miss: +25%");
						int Rolls = 1;
						while (!Roller.Roll("t", Rng).has_value() && Rolls < 10)
						{
							++Rolls;
						}
						InContext.Expect(Rolls <= 4, "by the fourth miss the chance is 100%");
						InContext.ExpectNear(Roller.GetCurrentChance("t"), 0.0f, 0.001f, "a drop resets the pity");
						InContext.Expect(!Roller.Roll("missing", Rng).has_value(), "an unknown table drops nothing");
						InContext.ExpectNear(Roller.GetCurrentChance("t", 0.0f), 0.0f, 0.001f, "the difficulty scale multiplies the chance"); });

	InSuite.Add("Drops: weights split the drops and a seed repeats them", [](TestContext& InContext)
		{
						model::DropRoller Roller;
						Roller.SetTables({ { "t", 1.0f, 0.0f,{ { "common", 3 },{ "rare", 1 } } } });
						model::Random Rng(12345);
						int Rare = 0;
						TArray<std::string> First;
						for (int Index = 0; Index < 4000; ++Index)
						{
							const std::string Pickup = Roller.Roll("t", Rng).value_or("");
							Rare += Pickup == "rare" ? 1 : 0;
							if (Index < 20)
							{
								First.PushBack(Pickup);
							}
						}
						InContext.Expect(Rare > 850 && Rare < 1150, "about a quarter are rare: " + std::to_string(Rare));
						model::Random Again(12345);
						bool bSame = true;
						for (const std::string& Pickup : First)
						{
							bSame = bSame && Roller.Roll("t", Again).value_or("") == Pickup;
						}
						InContext.Expect(bSame, "the same seed gives the same drops"); });

	InSuite.Add("Drops: tables and entries load from config", [](TestContext& InContext)
		{
						const auto Root = JsonConfigNode::Parse(R"({ "tables": [ { "id": "t", "chance": 0.5, "pity_step": 0.1, "entries": [ { "pickup": "p", "weight": 2 }, { "weight": 1 } ] } ] })", "test");
						model::DropRoller Roller;
						Roller.Load(*Root);
						InContext.ExpectNear(Roller.GetCurrentChance("t"), 0.5f, 0.001f, "the chance");
						model::Random Rng(1);
						for (int Index = 0; Index < 5; ++Index)
						{
							const auto Pickup = Roller.Roll("t", Rng);
							InContext.Expect(!Pickup || *Pickup == "p", "an entry without a pickup is skipped");
						} });

	InSuite.Add("Difficulty: modes are found by id, unknown ids fall back to the default, next wraps around", [](TestContext& InContext)
		{
						model::DifficultyBook Book;
						model::DifficultyDef Easy{ "easy", "E", 0.5f, 0.5f, 1.5f, 0.5f, 1.5f, false };
						model::DifficultyDef Normal{ "normal", "N" };
						model::DifficultyDef Hard{ "hard", "H", 2.0f, 1.5f, 0.5f, 2.0f, 0.8f, true };
						Book.SetModes({ Easy, Normal, Hard }, "normal");
						InContext.ExpectNear(Book.Find("hard").EnemyHealth, 2.0f, 0.001f, "hard doubles enemy health");
						InContext.Expect(!Book.Find("easy").bDeathPenalty, "easy has no death penalty");
						InContext.Expect(Book.Find("missing").Id == "normal", "an unknown id gives the default");
						InContext.Expect(Book.GetNextId("normal") == "hard", "normal -> hard");
						InContext.Expect(Book.GetNextId("hard") == "easy", "hard wraps to easy");
						model::DifficultyBook Empty;
						InContext.ExpectNear(Empty.Find("hard").Coins, 1.0f, 0.001f, "no modes: neutral multipliers"); });

	InSuite.Add("Difficulty: the chosen mode survives saving the profile", [](TestContext& InContext)
		{
						PlayerProfile Profile;
						Profile.Difficulty = "nightmare";
						const auto Root = JsonConfigNode::Parse(ProfileSerializer::ToJson(Profile), "test");
						InContext.Expect(ProfileSerializer::FromJson(*Root).Difficulty == "nightmare", "nightmare is kept"); });

	InSuite.Add("Death penalty: each death shrinks the start share down to the floor, repair cost grows", [](TestContext& InContext)
		{
						model::DeathPenalty Penalty;
						Penalty.SetValues(0.15f, 0.2f, 0.4f, 25);
						InContext.ExpectNear(Penalty.GetHealthShare(0), 1.0f, 0.001f, "no deaths, full health");
						InContext.ExpectNear(Penalty.GetHealthShare(2), 0.7f, 0.001f, "two deaths, 70% health");
						InContext.ExpectNear(Penalty.GetAmmoShare(2), 0.6f, 0.001f, "two deaths, 60% ammo");
						InContext.ExpectNear(Penalty.GetHealthShare(10), 0.4f, 0.001f, "never below the floor");
						InContext.ExpectEqual(Penalty.GetRepairCost(0), 0, "nothing to repair");
						InContext.ExpectEqual(Penalty.GetRepairCost(3), 75, "25 coins per death"); });

	InSuite.Add("Death penalty: deaths per level survive saving the profile", [](TestContext& InContext)
		{
						PlayerProfile Profile;
						Profile.LevelDeaths[2] = 3;
						const auto Root = JsonConfigNode::Parse(ProfileSerializer::ToJson(Profile), "test");
						const PlayerProfile Loaded = ProfileSerializer::FromJson(*Root);
						InContext.ExpectEqual(Loaded.LevelDeaths.Find(2) != nullptr ? *Loaded.LevelDeaths.Find(2) : 0, 3, "three deaths on level 3"); });

	InSuite.Add("Achievements: a counter reaching its target unlocks once", [](TestContext& InContext)
		{
						model::AchievementBook Book;
						Book.SetAchievements({ { "first", "A_FIRST", "kills", 1 },{ "many", "A_MANY", "kills", 10 },{ "rich", "A_RICH", "coins", 100 } });
						TMap<FPersistentString, int> Counters{ { "kills", 3 } };
						TSet<FPersistentString> Unlocked;
						const TArray<std::string> Reached = Book.FindReached(Counters, Unlocked);
						InContext.ExpectEqual(static_cast<int>(Reached.Size()), 1, "only the first is reached");
						InContext.Expect(!Reached.IsEmpty() && Reached[0] == "first", "it is the first-kill one");
						Unlocked.Insert("first");
						Counters["kills"] = 10;
						Counters["coins"] = 99;
						const TArray<std::string> Next = Book.FindReached(Counters, Unlocked);
						InContext.Expect(Next.Size() == 1 && Next[0] == "many", "an unlocked one is not reported again, 99 coins are not enough"); });

	InSuite.Add("Achievements: a hidden upgrade shows and sells only after its achievement", [](TestContext& InContext)
		{
						auto& CurrentProfile = GameContext::Get<ProfileManager>().Get();
						const PlayerProfile Saved = CurrentProfile;
						UpgradeManager& Shop = GameContext::Get<UpgradeManager>();
						CurrentProfile.Coins = 10000;
						CurrentProfile.Upgrades["ammo_capacity"] = 1;
						CurrentProfile.Achievements.Clear();
						CurrentProfile.Counters.Clear();
						InContext.Expect(Shop.IsHidden("ammo_belt"), "hidden before the achievement");
						InContext.Expect(!Shop.CanBuy("ammo_belt"), "and cannot be bought");
						const TArray<std::string> Reached = GameContext::Get<AchievementManager>().AddToCounter(counters::Kills, 50);
						InContext.Expect(std::find(Reached.begin(), Reached.end(), "veteran") != Reached.end(), "50 kills make a veteran");
						InContext.Expect(!Shop.IsHidden("ammo_belt"), "shown after it");
						InContext.Expect(Shop.CanBuy("ammo_belt"), "and can be bought");
						CurrentProfile = Saved; });

	InSuite.Add("Achievements: counters and achievements survive saving the profile", [](TestContext& InContext)
		{
						PlayerProfile Profile;
						Profile.Counters["kills"] = 7;
						Profile.Achievements.Insert("first_blood");
						const std::string Json = ProfileSerializer::ToJson(Profile);
						const auto Root = JsonConfigNode::Parse(Json, "test");
						const PlayerProfile Loaded = ProfileSerializer::FromJson(*Root);
						InContext.ExpectEqual(Loaded.Counters.Find("kills") != nullptr ? *Loaded.Counters.Find("kills") : 0, 7, "the kill counter");
						InContext.Expect(Loaded.Achievements.Contains("first_blood"), "the achievement"); });

	InSuite.Add("Upgrades: a branch opens step by step, weapon upgrades touch only their weapon", [](TestContext& InContext)
		{
						auto& CurrentProfile = GameContext::Get<ProfileManager>().Get();
						auto& Shop = GameContext::Get<UpgradeManager>();
						const auto Saved = CurrentProfile.Upgrades;
						const int SavedCoins = CurrentProfile.Coins;

						CurrentProfile.Upgrades.Clear();
						CurrentProfile.Coins = 100000;
						InContext.Expect(!Shop.CanBuy("weapon_shotgun"), "the shotgun waits for the cannon reload");
						InContext.Expect(!Shop.CanBuy("weapon_heavy_cannon"), "the heavy cannon waits for the cannon damage");
						CurrentProfile.Upgrades["cannon_reload"] = 1;
						InContext.Expect(Shop.CanBuy("weapon_shotgun"), "the shotgun opens after one cannon reload level");
						InContext.Expect(!Shop.CanBuy("shotgun_damage"), "shotgun damage waits for the shotgun reload");
						CurrentProfile.Upgrades["cannon_damage"] = 1;
						InContext.Expect(!Shop.CanBuy("weapon_heavy_cannon"), "the heavy cannon needs cannon damage level 2");
						CurrentProfile.Upgrades["cannon_damage"] = 2;
						InContext.Expect(Shop.CanBuy("weapon_heavy_cannon"), "the heavy cannon opens at cannon damage level 2");

						Tank* Plain = CreateTank(InContext, PlayerTankPath());
						CurrentProfile.Upgrades.Clear();
						CurrentProfile.Upgrades["weapon_shotgun"] = 1;
						CurrentProfile.Upgrades["shotgun_reload"] = 1;
						CurrentProfile.Upgrades["shotgun_damage"] = 2;
						Tank* Upgraded = CreateTank(InContext, PlayerTankPath());
						if (Plain && Upgraded)
						{
							Shop.ApplyTo(*Upgraded);
							InContext.ExpectEqual(Upgraded->GetShotDamage(Upgraded->GetActiveWeapon()), Plain->GetShotDamage(Plain->GetActiveWeapon()),
								"the cannon keeps its damage");
							InContext.Expect(Upgraded->SelectWeapon(Upgraded->GetWeaponCount() - 1), "the bought shotgun can be selected");
							InContext.ExpectEqual(Upgraded->GetActiveWeapon().Id, std::string("shotgun"), "the last weapon is the shotgun");
							InContext.ExpectEqual(Upgraded->GetActiveWeapon().DamageBonus, 2, "shotgun damage +1 x 2");
							InContext.Expect(std::fabs(Upgraded->GetActiveWeapon().ReloadScale - 0.85f) < 0.001f, "shotgun reload x0.85");
						}
						CurrentProfile.Upgrades = Saved;
						CurrentProfile.Coins = SavedCoins; });
}
} // namespace game::tests
