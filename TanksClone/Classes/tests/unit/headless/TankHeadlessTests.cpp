#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/TankHeadlessTests.h"
#include "tests/unit/headless/HeadlessHelpers.h"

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
#include "core/ConfigReader.h"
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
#include "game/ai/AiQueries.h"
#include "game/ai/AiSettings.h"
#include "game/ai/AiSettingsLoader.h"
#include "game/components/Buff.h"
#include "game/components/Stats.h"
#include "game/components/StatsLoader.h"
#include "game/EnemyCatalog.h"
#include "game/EnemyCatalogLoader.h"
#include "game/LevelDataLoader.h"
#include "game/ResourceManifest.h"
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
#include "services/DisplaySettings.h"
#include "viewmodel/MenuEditSession.h"
#include "viewmodel/ViewDef.h"
#include "viewmodel/WidgetDef.h"
#include "viewmodel/WidgetEditSession.h"
#include "services/GlyphCoverage.h"
#include "services/ProfileManager.h"
#include "services/StringsManager.h"
#include "services/UiStyle.h"
#include "services/UpgradeManager.h"
#include "services/AchievementManager.h"
#include "tests/editor/EditorHistoryTests.h"
#include "tests/world/CollisionTests.h"
#include "tests/world/TileMergeTests.h"
#include "tests/editor/EditorLayoutTests.h"
#include "tests/editor/EditorLibraryTests.h"
#include "tests/editor/EditorToolsTests.h"
#include "tests/Showcase.h"

namespace game::tests
{
void AddTankHeadlessTests(TestSuite& InSuite)
{
	

	

	

	

	

	

	

	

	

	

	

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

	
}
} // namespace game::tests
