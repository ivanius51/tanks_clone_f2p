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
#include "services/TankCondition.h"
#include "game/level/LevelLoader.h"
#include "templates/TTypeList.h"
#include "game/ai/AiQueries.h"
#include "game/ai/AiSettings.h"
#include "game/ai/AiSettingsLoader.h"
#include "game/components/Buff.h"
#include "game/components/Stats.h"
#include "game/components/StatsLoader.h"
#include "game/level/EnemyCatalog.h"
#include "game/level/EnemyCatalogLoader.h"
#include "game/level/LevelDataLoader.h"
#include "game/ResourceManifest.h"
#include "model/input/InputBindings.h"
#include "model/ai/CloakCycle.h"
#include "model/progression/CampaignList.h"
#include "model/editor/CustomLibrary.h"
#include "model/render/DepthLookSettings.h"
#include "model/editor/LightControlRules.h"
#include "model/editor/LightEditorSpawns.h"
#include "model/editor/LitClassesWriter.h"
#include "services/DepthLook.h"
#include "model/render/PointLights.h"
#include "model/render/GraphicsQuality.h"
#include "model/physics/GridPath.h"
#include "model/render/Animation.h"
#include "model/render/BarMeter.h"
#include "model/progression/HoverBook.h"
#include "model/render/MapCamera.h"
#include "model/render/VisibilityMap.h"
#include "model/render/RichText.h"
#include "model/render/MusicDirector.h"
#include "model/render/ScriptCamera.h"
#include "model/base/ScriptPlayer.h"
#include "model/combat/BulletClash.h"
#include "model/ai/AiFeatureSet.h"
#include "model/ai/AiTactic.h"
#include "model/ai/CampWatch.h"
#include "model/ai/AiTactics.h"
#include "model/base/ConfigCatalog.h"
#include "model/combat/Cooldown.h"
#include "model/combat/Countdown.h"
#include "model/combat/GameEvents.h"
#include "model/combat/GameObject.h"
#include "model/physics/PhysicsObject.h"
#include "model/base/Scheduler.h"
#include "ports/IObjectVisual.h"
#include "viewmodel/GameObjectState.h"
#include "model/base/TimerManager.h"
#include "templates/TTimeBudget.h"
#include "model/base/SimulationClock.h"
#include "model/combat/DropTimer.h"
#include "model/base/WeightedTable.h"
#include "model/combat/PhaseTracker.h"
#include "model/combat/LobFlight.h"
#include "model/ai/RepairPicker.h"
#include "model/combat/ShotSide.h"
#include "model/input/InputContextStack.h"
#include "platform/cocos/LegacyProfile.h"
#include "platform/SplashWindow.h"
#include "ports/IAudioOutput.h"
#include "ports/IStorage.h"
#include "services/ProfileSerializer.h"
#include "model/editor/EditorLayout.h"
#include "model/editor/EditorPalette.h"
#include "model/tilemerge/GroundMap.h"
#include "model/editor/LevelLegend.h"
#include "services/ConfigRefs.h"
#include "services/LevelLegendManager.h"
#include "model/base/JsonValue.h"
#include "model/base/MathTypes.h"
#include "model/base/Random.h"
#include "model/base/NodeNavigator.h"
#include "model/combat/TurnState.h"
#include "model/combat/ArcTurn.h"
#include "model/combat/ChargeState.h"
#include "model/progression/UpgradeTree.h"
#include "model/progression/AchievementBook.h"
#include "model/combat/DeathPenalty.h"
#include "model/progression/DifficultyBook.h"
#include "model/combat/DropRoller.h"
#include "model/base/RefCounted.h"
#include "platform/AllocationCounter.h"
#include "model/base/ResourceStatus.h"
#include "model/base/ResourceTable.h"
#include "model/render/ScreenLayout.h"
#include "model/render/WidgetLayout.h"
#include "model/render/TextSize.h"
#include "model/physics/CellGrid.h"
#include "model/base/WorkQueue.h"
#include "platform/DisplaySettings.h"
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
						int Rolls{ 1 };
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
						int Rare{ 0 };
						TArray<std::string> First;
						for (int Index = 0; Index < 4000; ++Index)
						{
							const std::string Pickup{ Roller.Roll("t", Rng).value_or("") };
							Rare += Pickup == "rare" ? 1 : 0;
							if (Index < 20)
							{
								First.PushBack(Pickup);
							}
						}
						InContext.Expect(Rare > 850 && Rare < 1150, "about a quarter are rare: " + std::to_string(Rare));
						model::Random Again(12345);
						bool bSame{ true };
						for (const std::string& Pickup : First)
						{
							bSame = bSame && Roller.Roll("t", Again).value_or("") == Pickup;
						}
						InContext.Expect(bSame, "the same seed gives the same drops"); });

	InSuite.Add("Drops: tables and entries load from config", [](TestContext& InContext)
		{
						const auto Root{ JsonConfigNode::Parse(R"({ "tables": [ { "id": "t", "chance": 0.5, "pity_step": 0.1, "entries": [ { "pickup": "p", "weight": 2 }, { "weight": 1 } ] } ] })", "test") };
						model::DropRoller Roller;
						Roller.Load(*Root);
						InContext.ExpectNear(Roller.GetCurrentChance("t"), 0.5f, 0.001f, "the chance");
						model::Random Rng(1);
						for (int Index = 0; Index < 5; ++Index)
						{
							const auto Pickup{ Roller.Roll("t", Rng) };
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
						const auto Root{ JsonConfigNode::Parse(ProfileSerializer::ToJson(Profile), "test") };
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

	InSuite.Add("Profiles: an old profile.json splits into settings and the owner, once", [](TestContext& InContext)
		{
			FakeStorage Storage;
			Storage.Files["profile.json"] = "{\"coins\": 42, \"sound\": false, \"upgrades\": {\"armor\": 2}, \"levels_completed\": 2, \"level_deaths\": {\"0\": 5, \"2\": 3}}";
			const std::string Old{ Storage.Files["profile.json"] };
			ProfileManager Manager(&Storage);
			Manager.Load();
			const PlayerProfile& Owner{ Manager.GetOwner() };
			InContext.Expect(Owner.Coins == 42 && Owner.LevelsCompleted == 2 && !Owner.Id.IsEmpty(), "the owner has the progress");
			InContext.Expect(Owner.Upgrades.Find("armor") != nullptr && *Owner.Upgrades.Find("armor") == 2, "and the upgrades");
			InContext.ExpectEqual(Owner.DamageSteps, 3, "the deaths of the next level become the damage");
			InContext.Expect(!Manager.GetSettings().bSoundEnabled, "the settings moved");
			InContext.Expect(Storage.Files["profile.json"] == Old, "the old file stays as a backup");

			const FPersistentString Id{ Owner.Id };
			Storage.Files["profile.json"] = "{\"coins\": 1}";
			ProfileManager Again(&Storage);
			Again.Load();
			InContext.Expect(Again.GetOwner().Id == Id && Again.GetOwner().Coins == 42 && Again.GetOwner().DamageSteps == 3, "the new files win over the old one");
			InContext.Expect(!Again.GetSettings().bSoundEnabled, "settings survive"); });

	InSuite.Add("Profiles: guests, seats, colours and links survive a round trip", [](TestContext& InContext)
		{
			FakeStorage Storage;
			ProfileManager Manager(&Storage);
			Manager.Load();
			PlayerProfile& Guest{ Manager.Create() };
			Guest.Upgrades["armor"] = 1;
			Guest.DamageSteps = 2;
			Guest.Links.PushBack({ EProfileProvider::Steam, "123" });
			const FPersistentString Id{ Guest.Id };
			InContext.Expect(Manager.AssignSeat(1, Id.View()), "the guest takes seat 1");
			InContext.Expect(!Manager.AssignSeat(2, Id.View()), "one profile cannot sit twice");
			InContext.Expect(!Manager.Find(""), "a free seat matches nobody");

			ProfileManager Again(&Storage);
			Again.Load();
			const PlayerProfile* const Read = Again.Find(Id.View());
			InContext.Expect(Read && Read->DamageSteps == 2 && Read->Links.Size() == 1 && Read->Colors.bHull, "the guest is read back");
			InContext.Expect(Again.GetSeatProfileId(1) == Id.View(), "and keeps the seat");
			Again.ResetProgress();
			InContext.Expect(!Again.HasProgress() && Again.Find(Id.View()) != nullptr, "a new game clears every profile and keeps who they are"); });

	InSuite.Add("Profiles: an unreadable file is kept aside", [](TestContext& InContext)
		{
			FakeStorage Storage;
			Storage.Files["profiles.json"] = "{ broken";
			ProfileManager Manager(&Storage);
			Manager.Load();
			InContext.Expect(Storage.Files.Find("profiles.unreadable.json") != nullptr && Storage.Files["profiles.unreadable.json"] == "{ broken", "the bytes are kept"); });

	InSuite.Add("Profiles: a finished campaign keeps the damage of its last level, and a lost file does not bring old progress back", [](TestContext& InContext)
		{
			const int Count{ LevelLoader::GetBuiltinCount() };
			FakeStorage Storage;
			Storage.Files["profile.json"] = "{\"coins\": 42, \"levels_completed\": " + std::to_string(Count) + ", \"level_deaths\": {\"" + std::to_string(Count - 1) + "\": 2}}";
			ProfileManager Manager(&Storage);
			Manager.Load();
			InContext.ExpectEqual(Manager.GetOwner().DamageSteps, 2, "the damage of the level still played");

			Storage.Files["profiles.json"] = "{ broken";
			ProfileManager Again(&Storage);
			Again.Load();
			InContext.ExpectEqual(Again.GetOwner().Coins, 0, "the old backup is not imported again"); });

	InSuite.Add("Profiles: a seat cycles through free guests and makes a new one only after a used one", [](TestContext& InContext)
		{
			FakeStorage Storage;
			ProfileManager Manager(&Storage);
			Manager.Load();
			const FPersistentString First{ Manager.EnsureSeatProfile(1).Id };
			InContext.Expect(Manager.CycleSeatProfile(1).Id == First && Manager.GetProfileCount() == 2, "an unused guest is not multiplied");
			Manager.Find(First.View())->Coins = 5;
			const FPersistentString Second{ Manager.CycleSeatProfile(1).Id };
			InContext.Expect(Second != First && Manager.GetProfileCount() == 3, "a new one after a used one");
			InContext.Expect(Manager.CycleSeatProfile(1).Id == First, "and round to the first again");
			InContext.Expect(Manager.GetOwner().Id != Manager.GetForSeat(1).Id, "never the owner"); });

	InSuite.Add("Profiles: a seat steps both ways over guests and makes one only after a touched one", [](TestContext& InContext)
		{
			FakeStorage Storage;
			ProfileManager Manager(&Storage);
			Manager.Load();
			const FPersistentString First{ Manager.EnsureSeatProfile(1).Id };
			InContext.Expect(!Manager.StepSeatProfile(1, 1) && !Manager.CanCreateSeatProfile(1) && !Manager.CreateSeatProfile(1), "one untouched guest: nothing to step to or make");
			InContext.Expect(Manager.Rename(First.View(), "Ace") && Manager.CreateSeatProfile(1), "a renamed guest counts as touched");
			const FPersistentString Second{ Manager.GetForSeat(1).Id };
			const FPersistentString Third{ Manager.Create().Id };
			InContext.Expect(Manager.StepSeatProfile(1, 1) && Manager.GetForSeat(1).Id == Third, "forward");
			InContext.Expect(Manager.StepSeatProfile(1, 1) && Manager.GetForSeat(1).Id == First, "wraps past the owner");
			InContext.Expect(Manager.StepSeatProfile(1, -1) && Manager.GetForSeat(1).Id == Third, "and back");
			InContext.Expect(Manager.AssignSeat(2, Second.View()), "another seat takes one");
			InContext.Expect(Manager.StepSeatProfile(1, -1) && Manager.GetForSeat(1).Id == First, "a taken profile is skipped");
			InContext.Expect(!Manager.StepSeatProfile(0, 1) && !Manager.CreateSeatProfile(0), "the owner's seat never changes");

			Manager.Find(Third.View())->Coins = 1;
			InContext.Expect(Manager.CreateSeatProfile(1), "no blank guest is free");
			const FPersistentString Blank{ Manager.GetForSeat(1).Id };
			InContext.Expect(Manager.AssignSeat(1, First.View()) && !Manager.CreateSeatProfile(1), "a free blank one is used before another is made");
			model::TankSlotColors Paint;
			Paint.bHull = true;
			Paint.Hull = model::Color(1, 2, 3);
			InContext.Expect(Manager.SetColors(Blank.View(), Paint) && Manager.CanCreateSeatProfile(1), "a painted guest is touched");
			InContext.Expect(!Manager.SetColors("nobody", Paint), "an unknown profile is refused"); });

	InSuite.Add("Profiles: names are cleaned, and names and colours are saved", [](TestContext& InContext)
		{
			InContext.Expect(ProfileManager::CleanName("  Ace {icon}\t ") == "Ace icon", "trimmed, without braces and control characters");
			InContext.Expect(ProfileManager::CleanName("A\xD0\x91" "B \xF0\x9F\x98\x80\xFF") == "AB", "no Cyrillic, wide or broken characters");
			InContext.Expect(ProfileManager::CleanName("A\xC1\x81\xE0\x81\x81\xED\xA0\x80" "B\xC3") == "AB", "no overlong, surrogate or cut sequences");
			InContext.Expect(ProfileManager::CleanName("\xE2\x80\x8B\xC2\xA0\xE3\x80\x80").empty(), "nothing invisible");
			InContext.Expect(ProfileManager::CleanName("abcdefghijklmno pq") == "abcdefghijklmno", "no space left at the cut");
			InContext.Expect(ProfileManager::CleanName("Zo\xC3\xAB \xC5\x81") == "Zo\xC3\xAB \xC5\x81", "accented Latin letters stay");
			std::string Long;
			for (int Index = 0; Index < 20; ++Index)
			{
				Long += "\xC3\xAB";
			}
			InContext.ExpectEqual(static_cast<int>(ProfileManager::CleanName(Long).size()), 32, "cut at 16 characters, not bytes");

			FakeStorage Storage;
			ProfileManager Manager(&Storage);
			Manager.Load();
			const FPersistentString Guest{ Manager.EnsureSeatProfile(1).Id };
			InContext.Expect(!Manager.Rename(Guest.View(), "   ") && !Manager.Rename("nobody", "Ace"), "an empty name or unknown profile is refused");
			model::TankSlotColors Colors;
			Colors.bHull = true;
			Colors.Hull = model::Color(10, 20, 30);
			InContext.Expect(Manager.Rename(Guest.View(), "Ace") && Manager.SetColors(Guest.View(), Colors), "both are accepted");

			ProfileManager Again(&Storage);
			Again.Load();
			const PlayerProfile* const Read{ Again.Find(Guest.View()) };
			InContext.Expect(Read && Read->Name == "Ace" && Read->Colors.bHull && !Read->Colors.bTurret && Read->Colors.Hull.G == 20, "and read back"); });

	InSuite.Add("Tank colours: a part steps through the presets and back to the original", [](TestContext& InContext)
		{
			const auto Root{ JsonConfigNode::Parse(R"([[1, 2, 3], [4, 5, 6]])", "test") };
			const model::TankColorPresets Presets{ model::TankColorPresets::FromNode(*Root) };
			InContext.ExpectEqual(Presets.GetChoiceCount(), 3, "two presets and the original");
			bool bSet{ false };
			model::Color Current;
			Presets.Step(bSet, Current, -1);
			InContext.Expect(bSet && Presets.Find(bSet, Current) == 2 && Current.B == 6, "backwards from the original to the last");
			Presets.Step(bSet, Current, 1);
			InContext.Expect(!bSet && Presets.Find(bSet, Current) == 0, "and wraps to the original");
			InContext.ExpectEqual(Presets.Find(true, model::Color(9, 9, 9)), 0, "an unknown colour shows as the original"); });

	InSuite.Add("Death penalty: deaths add damage down to the floor, and an override is never saved", [](TestContext& InContext)
		{
			FakeStorage Storage;
			ProfileManager Manager(&Storage);
			Manager.Load();
			for (int Death = 0; Death < 20; ++Death)
			{
				Manager.RecordDeath(Manager.GetOwner().Id.View());
			}
			const int Floor{ Manager.GetOwner().DamageSteps };
			InContext.Expect(Floor > 0 && Floor < 20, "steps stop at the floor");

			Manager.BeginOverride("normal", {}, 0);
			Manager.GetOwner().Coins = 999;
			Manager.Save();
			Manager.EndOverride();
			ProfileManager Again(&Storage);
			Again.Load();
			InContext.Expect(Again.GetOwner().DamageSteps == Floor && Again.GetOwner().Coins == 0, "the player's own data is what was written"); });

	InSuite.Add("Profiles: every player of a level keeps the team score as their best", [](TestContext& InContext)
		{
			FakeStorage Storage;
			ProfileManager Manager(&Storage);
			Manager.Load();
			const FPersistentString Guest{ Manager.EnsureSeatProfile(1).Id };
			Manager.RecordScore(Manager.GetOwner().Id.View(), "normal", 500);
			Manager.RecordScore(Guest.View(), "normal", 300);
			Manager.RecordScore(Guest.View(), "normal", 100);
			Manager.RecordScore("", "normal", 900);
			Manager.Save();

			ProfileManager Again(&Storage);
			Again.Load();
			const PlayerProfile* const Read{ Again.Find(Guest.View()) };
			InContext.ExpectEqual(Again.GetOwner().BestScore, 500, "the owner's best");
			InContext.Expect(Read && Read->BestScore == 300 && Read->BestScores.Find(FPersistentString("normal")) && *Read->BestScores.Find(FPersistentString("normal")) == 300, "the guest's best is kept, a lower score does not replace it"); });

	InSuite.Add("Payout: guests keep their own coins and share the completion bonus, the owner gets the rest", [](TestContext& InContext)
		{
			model::GameSession Session;
			Session.Seats[1].Coins = 40;
			Session.Seats[2].Coins = 30;
			// 40 and 30 of the guests, 25 of the owner and the ally, 100 for the win
			Session.Coins = 195;
			const bool Seated[model::MaxPlayerSlots]{ false, true, false, false };
			const model::RunPayout Payout{ model::RunPayout::Split(Session, 100, Seated) };
			InContext.ExpectEqual(Payout.Coins[1], 90, "own coins and half the bonus");
			InContext.ExpectEqual(Payout.Coins[2], 30, "a player who left keeps what they earned, with no bonus");
			InContext.ExpectEqual(Payout.Coins[0], 75, "the rest");

			const bool Nobody[model::MaxPlayerSlots]{};
			InContext.ExpectEqual(model::RunPayout::Split(Session, 100, Nobody).Coins[0], 125, "alone at the end, the owner has the whole bonus");
			const bool Everybody[model::MaxPlayerSlots]{ false, true, true, true };
			const model::RunPayout Shared{ model::RunPayout::Split(Session, 101, Everybody) };
			InContext.ExpectEqual(Shared.Coins[3], 25, "a fourth of the bonus, rounded down");
			InContext.ExpectEqual(Shared.Coins[0] + Shared.Coins[1] + Shared.Coins[2] + Shared.Coins[3], 195, "no coin is lost to rounding");

			FakeStorage Storage;
			ProfileManager Manager(&Storage);
			Manager.Load();
			FPersistentString Ids[model::MaxPlayerSlots];
			Ids[1] = Manager.EnsureSeatProfile(1).Id;
			Manager.PayRun(Ids, Payout);
			InContext.ExpectEqual(Manager.Find(Ids[1].View())->Coins, 90, "the guest's wallet");
			InContext.ExpectEqual(Manager.GetOwner().Coins, 105, "with no profile for a seat its coins go to the owner"); });

	InSuite.Add("Death penalty: a guest pays for their own repair", [](TestContext& InContext)
		{
			ProfileManager& Profiles{ GameContext::Get<ProfileManager>() };
			Profiles.BeginOverride("normal", {}, 0);
			PlayerProfile& Guest{ Profiles.Create() };
			Guest.DamageSteps = 2;
			const FPersistentString Id{ Guest.Id };
			Profiles.GetOwner().Coins = 1000;
			InContext.Expect(!TankCondition::ForProfile(Id.View()).CanAffordRepair(), "the owner's coins do not pay for a guest");
			Guest.Coins = 1000;
			TankCondition Condition{ TankCondition::ForProfile(Id.View()) };
			const int Cost{ Condition.GetRepairCost() };
			InContext.Expect(Cost > 0 && Condition.Repair(), "the damaged guest is repaired");
			InContext.ExpectEqual(Profiles.Find(Id.View())->Coins, 1000 - Cost, "from the guest's wallet");
			InContext.ExpectEqual(Profiles.GetOwner().Coins, 1000, "the owner's is untouched");
			InContext.ExpectEqual(Profiles.Find(Id.View())->DamageSteps, 0, "no damage left");
			Profiles.EndOverride();
			InContext.Expect(Profiles.Find(Id.View()) == nullptr, "the override leaves no trace"); });

	InSuite.Add("Upgrades: a guest's level goes to the guest, who pays for it", [](TestContext& InContext)
		{
			ProfileManager& Profiles{ GameContext::Get<ProfileManager>() };
			UpgradeManager& Shop{ GameContext::Get<UpgradeManager>() };
			Profiles.BeginOverride("normal", {}, 0);
			PlayerProfile& Guest{ Profiles.Create() };
			Profiles.GetOwner().Coins = 1000;
			const UpgradeDef& First{ Shop.GetUpgrades().Front() };
			InContext.Expect(!Shop.Buy(Guest, First.Id.View()), "the owner's coins buy nothing for a guest");
			Guest.Coins = 1000;
			InContext.Expect(Shop.Buy(Guest, First.Id.View()), "bought for the guest");
			InContext.ExpectEqual(Shop.GetLevel(Guest, First.Id.View()), 1, "the guest's level");
			InContext.ExpectEqual(Shop.GetLevel(Profiles.GetOwner(), First.Id.View()), 0, "the owner's level");
			InContext.ExpectEqual(Guest.Coins, 1000 - First.BaseCost, "from the guest's wallet");
			InContext.ExpectEqual(Profiles.GetOwner().Coins, 1000, "the owner's is untouched");
			Profiles.EndOverride(); });

	InSuite.Add("Achievements: a counter reaching its target unlocks once", [](TestContext& InContext)
		{
						model::AchievementBook Book;
						Book.SetAchievements({ { "first", "A_FIRST", "kills", 1 },{ "many", "A_MANY", "kills", 10 },{ "rich", "A_RICH", "coins", 100 } });
						TMap<FPersistentString, int> Counters{ { "kills", 3 } };
						TSet<FPersistentString> Unlocked;
						const TArray<std::string> Reached{ Book.FindReached(Counters, Unlocked) };
						InContext.ExpectEqual(static_cast<int>(Reached.Size()), 1, "only the first is reached");
						InContext.Expect(!Reached.IsEmpty() && Reached[0] == "first", "it is the first-kill one");
						Unlocked.Insert("first");
						Counters["kills"] = 10;
						Counters["coins"] = 99;
						const TArray<std::string> Next{ Book.FindReached(Counters, Unlocked) };
						InContext.Expect(Next.Size() == 1 && Next[0] == "many", "an unlocked one is not reported again, 99 coins are not enough"); });

	InSuite.Add("Achievements: a hidden upgrade shows and sells only after its achievement", [](TestContext& InContext)
		{
						auto& CurrentProfile{ GameContext::Get<ProfileManager>().GetOwner() };
						const PlayerProfile Saved{ CurrentProfile };
						UpgradeManager& Shop{ GameContext::Get<UpgradeManager>() };
						CurrentProfile.Coins = 10000;
						CurrentProfile.Upgrades["ammo_capacity"] = 1;
						CurrentProfile.Achievements.Clear();
						CurrentProfile.Counters.Clear();
						InContext.Expect(Shop.IsHidden("ammo_belt"), "hidden before the achievement");
						InContext.Expect(!Shop.CanBuy(CurrentProfile, "ammo_belt"), "and cannot be bought");
						const TArray<std::string> Reached{ GameContext::Get<AchievementManager>().AddToCounter(counters::Kills, 50) };
						InContext.Expect(std::find(Reached.begin(), Reached.end(), "veteran") != Reached.end(), "50 kills make a veteran");
						InContext.Expect(!Shop.IsHidden("ammo_belt"), "shown after it");
						InContext.Expect(Shop.CanBuy(CurrentProfile, "ammo_belt"), "and can be bought");
						CurrentProfile = Saved; });

	InSuite.Add("Achievements: counters and achievements survive saving the profile", [](TestContext& InContext)
		{
						PlayerProfile Profile;
						Profile.Counters["kills"] = 7;
						Profile.Achievements.Insert("first_blood");
						const std::string Json{ ProfileSerializer::ToJson(Profile) };
						const auto Root{ JsonConfigNode::Parse(Json, "test") };
						const PlayerProfile Loaded{ ProfileSerializer::FromJson(*Root) };
						InContext.ExpectEqual(Loaded.Counters.Find("kills") != nullptr ? *Loaded.Counters.Find("kills") : 0, 7, "the kill counter");
						InContext.Expect(Loaded.Achievements.Contains("first_blood"), "the achievement"); });
}
} // namespace game::tests
