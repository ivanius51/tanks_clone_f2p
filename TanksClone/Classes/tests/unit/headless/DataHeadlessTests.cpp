#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/DataHeadlessTests.h"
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
void AddDataHeadlessTests(TestSuite& InSuite)
{
	InSuite.Add("Enums: names and unknown names are parsed", [](TestContext& InContext)
		{
						EEnemyType Kind = EEnemyType::Light;
						InContext.Expect(EnumFromName("Heavy", Kind) && Kind == EEnemyType::Heavy, "Heavy is a known class");
						InContext.Expect(!EnumFromName("Nonsense", Kind) && Kind == EEnemyType::Heavy, "an unknown class is reported and changes nothing");
						EAiType Ai = EAiType::None;
						InContext.Expect(EnumFromName("Hunter", Ai) && Ai == EAiType::Hunter, "ai type");
						InContext.Expect(!EnumFromName("None", Ai), "None is not a configurable ai");
						InContext.Expect(ParseTeam(model::JsonValue("Enemy")) == ETeam::Enemy, "team");
						InContext.Expect(ParseObjectType(model::JsonValue("Wall")) == EObjectType::Wall, "object type");
						InContext.Expect(ParseBonusType(model::JsonValue("Buff")) == EBonusType::Buff, "bonus type"); });

	InSuite.Add("Enemies: an enemy def is read from its config", [](TestContext& InContext)
		{
						const auto Full = JsonConfigNode::Parse(R"({"name":"enemy_sniper","atlas":"textures/enemies/Sniper.plist","enemy_type":"Heavy","health":3})", "test");
						const EnemyDef Sniper = EnemyCatalogLoader::ReadEnemy(*Full, "configs/objects/movables/tanks/enemies/Sniper.json");
						InContext.ExpectEqual(Sniper.Id, FPersistentString("Sniper"), "id is the file name");
						InContext.ExpectEqual(Sniper.ConfigId, FPersistentString("configs/objects/movables/tanks/enemies/Sniper.json"), "config id kept");
						InContext.ExpectEqual(Sniper.NameKey, FPersistentString("enemy_sniper"), "name read");
						InContext.ExpectEqual(Sniper.Atlas, FPersistentString("textures/enemies/Sniper.plist"), "atlas read");
						InContext.Expect(Sniper.Kind == EEnemyType::Heavy, "class read by name");

						const auto Bare = JsonConfigNode::Parse(R"({"enemy_type":"Nonsense"})", "test");
						const EnemyDef Plain = EnemyCatalogLoader::ReadEnemy(*Bare, "configs/objects/movables/tanks/enemies/Plain.json");
						InContext.ExpectEqual(Plain.NameKey, FPersistentString("Plain"), "name defaults to the id");
						InContext.Expect(Plain.Atlas.IsEmpty(), "no atlas");
						InContext.Expect(Plain.Kind == EEnemyType::Medium, "unknown class keeps the default"); });

	

	

	

	InSuite.Add("Enemies: every enemy config gives a catalog entry", [](TestContext& InContext)
		{
						const auto& All = GameContext::Get<EnemyCatalog>().GetAll();
						InContext.Expect(!All.IsEmpty(), "the catalog is not empty");
						for (const EnemyDef& Def : All)
						{
							InContext.Expect(!Def.Id.IsEmpty() && Def.ConfigId.View().find(Def.Id.View()) != std::string_view::npos, "id comes from the file name: " + std::string(Def.ConfigId.View()));
						} });

	

	

	InSuite.Add("Path: goes around stone, through a wall only when that is much shorter", [](TestContext& InContext)
		{
						model::GridPath Grid(5, 3);
						for (int Y = 0; Y < 2; ++Y)
						{
							Grid.Set({ 2, Y }, model::CellPass::Breakable);
						}
						const TArray<model::GridCell> Around = Grid.Find({ 0, 0 }, { 4, 0 }, 8);
						InContext.Expect(!Around.IsEmpty() && Around.Back() == model::GridCell{ 4, 0 }, "reaches the goal");
						InContext.Expect(std::none_of(Around.begin(), Around.end(), [&Grid](const model::GridCell& InCell) { return Grid.Get(InCell) != model::CellPass::Open; }),
							"an expensive wall is driven around");
						const TArray<model::GridCell> Through = Grid.Find({ 0, 0 }, { 4, 0 }, 1);
						InContext.ExpectEqual(static_cast<int>(Through.Size()), 4, "a cheap wall is driven through");
						Grid.Set({ 2, 2 }, model::CellPass::Blocked);
						for (int Y = 0; Y < 2; ++Y)
						{
							Grid.Set({ 2, Y }, model::CellPass::Blocked);
						}
						InContext.Expect(!Grid.IsReachable({ 0, 0 }, { 4, 0 }), "a stone line shuts the way"); });

	

	

	

	

	

	

	InSuite.Add("Data: upgrades are complete and affordable in order", [](TestContext& InContext)
		{
						InContext.Expect(!GameContext::Get<UpgradeManager>().GetUpgrades().IsEmpty(), "there are upgrades");
						for (const auto& Upgrade : GameContext::Get<UpgradeManager>().GetUpgrades())
						{
							InContext.Expect(!Upgrade.Modifiers.IsEmpty() || !Upgrade.AutoFireWeapon.IsEmpty() || !Upgrade.UnlockWeapon.IsEmpty() || !Upgrade.Weapon.IsEmpty(),
								std::string(Upgrade.Id.View()) + ": has an effect");
							InContext.Expect(Upgrade.Requires.IsEmpty() || GameContext::Get<UpgradeManager>().GetRequirement(Upgrade.Id.View()),
								std::string(Upgrade.Id.View()) + ": its requirement exists");
							InContext.Expect(Upgrade.MaxLevel > 0, std::string(Upgrade.Id.View()) + ": has levels");
							InContext.Expect(Upgrade.BaseCost > 0, std::string(Upgrade.Id.View()) + ": costs something");
							InContext.ExpectEqual(GameContext::Get<UpgradeManager>().GetNextCost(Upgrade.Id.View()), Upgrade.BaseCost, std::string(Upgrade.Id.View()) + ": first level costs the base price");
						} });

	InSuite.Add("FStoredString: cross-pool equality, Find without interning, and ToPool conversion", [](TestContext& InContext)
		{
						FStoredString::ClearTransientStrings();
						const std::size_t PersistentBefore = FPersistentString::GetStringCount();

						const FPersistentString PersistentKey("refactor.guard.key");
						const FTransientString TransientSame("refactor.guard.key");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 1, "persistent pool grew by 1");
						InContext.ExpectEqual(FTransientString::GetStringCount(), std::size_t(1), "transient pool grew by 1");
						InContext.Expect(PersistentKey == TransientSame, "persistent and transient handles with same text compare equal");
						InContext.Expect(PersistentKey == "refactor.guard.key", "handle compares equal to literal");

						const FStoredString UnknownPersistent = FPersistentString::Find("refactor.guard.never_interned");
						const FTransientString UnknownTransient = FTransientString::Find("refactor.guard.never_interned");
						InContext.Expect(!UnknownPersistent.IsValid() && !UnknownTransient.IsValid(), "Find returns empty for unknown text");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 1, "Find never grows persistent pool");
						InContext.ExpectEqual(FTransientString::GetStringCount(), std::size_t(1), "Find never grows transient pool");

						const FTransientString Converted = PersistentKey.ToPool(false);
						InContext.Expect(!Converted.IsPersistent() && Converted == PersistentKey, "ToPool(false) produces equal transient handle");

						FStoredString::ClearTransientStrings();
						InContext.ExpectEqual(FTransientString::GetStringCount(), std::size_t(0), "clearing transient pool empties only transient");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 1, "clearing transient pool keeps persistent");
						InContext.Expect(PersistentKey == "refactor.guard.key", "persistent handle remains readable after transient flush"); });

	InSuite.Add("TMap: TKeyLike Find mutates non-const entries without interning new keys", [](TestContext& InContext)
		{
						FStoredString::ClearTransientStrings();
						const std::size_t PersistentBefore = FPersistentString::GetStringCount();

						TMap<FPersistentString, int> Map;
						Map.InsertOrAssign("alpha", 10);
						Map.InsertOrAssign(std::string("beta"), 20);
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 2, "InsertOrAssign interns inserted keys");

						// Lookup with unknown string_view / literal must not intern into the pool
						InContext.Expect(Map.Find("missing_key") == nullptr, "missing literal lookup returns nullptr");
						InContext.Expect(Map.Find(std::string_view("missing_view")) == nullptr, "missing string_view lookup returns nullptr");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 2, "failed TKeyLike lookups never grow pool");

						// Non-const Find must return mutable pointer
						int* FoundAlpha = Map.Find(std::string("alpha"));
						InContext.Expect(FoundAlpha != nullptr && *FoundAlpha == 10, "non-const Find locates existing entry");
						if (FoundAlpha)
						{
							*FoundAlpha = 99;
						}
						InContext.ExpectEqual(*Map.Find("alpha"), 99, "mutation through non-const Find persists");

						const TMap<FPersistentString, int>& ConstMap = Map;
						const int* ConstBeta = ConstMap.Find("beta");
						InContext.Expect(ConstBeta != nullptr && *ConstBeta == 20, "const Find locates existing entry"); });
	InSuite.Add("JsonValue: FPersistentString round-trips through JSON text and compares equal to String", [](TestContext& InContext)
		{
						model::JsonValue::Object Members;
						Members.InsertOrAssign("key_fstr", model::JsonValue(FPersistentString("value_one")));
						Members.InsertOrAssign("key_str", model::JsonValue(std::string("value_one")));

						const model::JsonValue Original(std::move(Members));
						InContext.Expect(*Original.GetMembers().Find("key_fstr") == *Original.GetMembers().Find("key_str"),
							"JsonValue from FPersistentString equals JsonValue from std::string");

						bool bParsedOk = false;
						const model::JsonValue Parsed = model::JsonValue::Parse(Original.ToString(), &bParsedOk);
						InContext.Expect(bParsedOk && Parsed.IsObject(), "serialized JsonValue parses back");
						InContext.Expect(Parsed == Original, "parsed JsonValue equals original with FPersistentString members"); });

	InSuite.Add("TFunction & TFunctionRef: small, large, and move-only callables behave reliably", [](TestContext& InContext)
		{
						// Inline small capture
						int Factor = 3;
						TFunction<int(int)> SmallFn = [Factor](int InValue) { return InValue * Factor; };
						InContext.Expect(static_cast<bool>(SmallFn), "small TFunction is valid");
						InContext.ExpectEqual(SmallFn(4), 12, "small TFunction invokes correctly");

						// Capture near the 64-byte ~48 inline storage limit
						std::array<int, 12> Payload{};
						Payload[0] = 7;
						Payload[11] = 5;
						TFunction<int()> LargeFn = [Payload]() { return Payload[0] + Payload[11]; };
						InContext.ExpectEqual(LargeFn(), 12, "inline-max TFunction invokes captured callable");

						TFunction<int()> MovedLargeFn = std::move(LargeFn);
						InContext.Expect(!LargeFn && static_cast<bool>(MovedLargeFn), "moving TFunction transfers ownership and clears source");
						InContext.ExpectEqual(MovedLargeFn(), 12, "moved large TFunction remains callable");

						// Move-only capture
						TUniquePtr<int> Ptr = MakeUnique<int>(42);
						TFunction<int()> MoveOnlyFn = [Held = std::move(Ptr)]() { return *Held; };
						InContext.ExpectEqual(MoveOnlyFn(), 42, "TFunction supports move-only captures");

						// TFunctionRef non-owning invocation
						int Accumulator = 0;
						auto AddToAcc = [&Accumulator](int InDelta) { Accumulator += InDelta; };
						TFunctionRef<void(int)> Ref(AddToAcc);
						Ref(15);
						Ref(27);
						InContext.ExpectEqual(Accumulator, 42, "TFunctionRef forwards mutations to caller state"); });
}
} // namespace game::tests
