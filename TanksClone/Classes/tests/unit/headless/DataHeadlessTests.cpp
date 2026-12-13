#include "tests/unit/headless/HeadlessOnly.h"
#include "core/DataConverter.h"
#include "game/components/Ability.h"
#include "game/level/EnemySpawner.h"
#include "game/level/LevelLoader.h"
#include "game/objects/Bullet.h"
#include "game/objects/Vehicle.h"
#include "game/objects/TankLoader.h"
#include "game/objects/Wall.h"
#include "game/ObjectsFactory.h"
#include "game/control/PlayerControls.h"
#include "game/control/PlayerInputController.h"
#include "model/player/PlayerSlots.h"
#include "services/ResourceLoadJob.h"
#include "services/ResourceManager.h"
#include "tests/unit/headless/HeadlessWorld.h"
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
void AddDataHeadlessTests(TestSuite& InSuite)
{
	InSuite.Add("Enums: names and unknown names are parsed", [](TestContext& InContext)
		{
						EEnemyType Kind{ EEnemyType::Light };
						InContext.Expect(EnumFromName("Heavy", Kind) && Kind == EEnemyType::Heavy, "Heavy is a known class");
						InContext.Expect(!EnumFromName("Nonsense", Kind) && Kind == EEnemyType::Heavy, "an unknown class is reported and changes nothing");
						EAiType Ai{ EAiType::None };
						InContext.Expect(EnumFromName("Hunter", Ai) && Ai == EAiType::Hunter, "ai type");
						InContext.Expect(!EnumFromName("None", Ai), "None is not a configurable ai");
						InContext.Expect(ParseTeam(model::JsonValue("Enemy")) == ETeam::Enemy, "team");
						InContext.Expect(ParseObjectType(model::JsonValue("Wall")) == EObjectType::Wall, "object type");
						InContext.Expect(ParseBonusType(model::JsonValue("Buff")) == EBonusType::Buff, "bonus type");
						InContext.Expect(ParseBonusType(model::JsonValue("Ally")) == EBonusType::Ally, "the ally bonus type"); });

	InSuite.Add("Player slots: slot 0 keeps the name PLAYER, the others count up, and a name maps back to its slot", [](TestContext& InContext)
		{
						InContext.ExpectEqual(model::PlayerNameFor(0), std::string_view("PLAYER"), "slot 0 keeps the old name");
						InContext.ExpectEqual(model::PlayerNameFor(1), std::string_view("PLAYER2"), "slot 1");
						InContext.ExpectEqual(model::PlayerNameFor(3), std::string_view("PLAYER4"), "slot 3");
						InContext.Expect(model::PlayerNameFor(model::MaxPlayerSlots).empty(), "no slot past the last");
						InContext.ExpectEqual(model::SlotOfPlayerName("PLAYER3"), std::size_t(2), "name to slot");
						InContext.ExpectEqual(model::SlotOfPlayerName("PLAYER"), std::size_t(0), "the main player is slot 0");
						InContext.ExpectEqual(model::SlotOfPlayerName("PLAYER1"), model::MaxPlayerSlots, "PLAYER1 is not a name");
						InContext.ExpectEqual(model::SlotOfPlayerName(""), model::MaxPlayerSlots, "an empty name is no slot");
						InContext.ExpectEqual(model::SlotOfPlayerName("ALLY"), model::MaxPlayerSlots, "an ally is no player slot");
						InContext.ExpectEqual(game::GameContext::GetPlayers().Size(), std::size_t(0), "no tanks, no players"); });

	InSuite.Add("Player input: a controller knows its slot, and the context's is the main player's", [](TestContext& InContext)
		{
						InContext.ExpectEqual(GameContext::Get<PlayerInputController>().GetSlot(), std::size_t(0), "the context's controller is the main player's");
						const PlayerInputController Second(1);
						InContext.ExpectEqual(Second.GetSlot(), std::size_t(1), "a second controller has its own slot"); });

	InSuite.Add("Enemies: an enemy def is read from its config", [](TestContext& InContext)
		{
						const auto Full{ JsonConfigNode::Parse(R"({"name":"enemy_sniper","atlas":"textures/enemies/Sniper.plist","enemy_type":"Heavy","health":3})", "test") };
						const EnemyDef Sniper{ EnemyCatalogLoader::ReadEnemy(*Full, "configs/objects/movables/tanks/enemies/Sniper.json") };
						InContext.ExpectEqual(Sniper.Id, FPersistentString("Sniper"), "id is the file name");
						InContext.ExpectEqual(Sniper.ConfigId, FPersistentString("configs/objects/movables/tanks/enemies/Sniper.json"), "config id kept");
						InContext.ExpectEqual(Sniper.NameKey, FPersistentString("enemy_sniper"), "name read");
						InContext.ExpectEqual(Sniper.Atlas, FPersistentString("textures/enemies/Sniper.plist"), "atlas read");
						InContext.Expect(Sniper.Kind == EEnemyType::Heavy, "class read by name");

						const auto Bare{ JsonConfigNode::Parse(R"({"enemy_type":"Nonsense"})", "test") };
						const EnemyDef Plain{ EnemyCatalogLoader::ReadEnemy(*Bare, "configs/objects/movables/tanks/enemies/Plain.json") };
						InContext.ExpectEqual(Plain.NameKey, FPersistentString("Plain"), "name defaults to the id");
						InContext.Expect(Plain.Atlas.IsEmpty(), "no atlas");
						InContext.Expect(Plain.Kind == EEnemyType::Medium, "unknown class keeps the default"); });


	InSuite.Add("Enemies: every enemy config gives a catalog entry", [](TestContext& InContext)
		{
						const auto& All{ GameContext::Get<EnemyCatalog>().GetAll() };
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
						const TArray<model::GridCell> Around{ Grid.Find({ 0, 0 }, { 4, 0 }, 8) };
						InContext.Expect(!Around.IsEmpty() && Around.Back() == model::GridCell{ 4, 0 }, "reaches the goal");
						InContext.Expect(std::none_of(Around.begin(), Around.end(), [&Grid](const model::GridCell& InCell) { return Grid.Get(InCell) != model::CellPass::Open; }),
							"an expensive wall is driven around");
						const TArray<model::GridCell> Through{ Grid.Find({ 0, 0 }, { 4, 0 }, 1) };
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
							InContext.Expect(!Upgrade.Modifiers.IsEmpty() || !Upgrade.AutoFireWeapon.IsEmpty() || !Upgrade.UnlockWeapon.IsEmpty() || !Upgrade.Weapon.IsEmpty() || !Upgrade.UnlockAbility.IsEmpty() || !Upgrade.Ability.IsEmpty(),
								std::string(Upgrade.Id.View()) + ": has an effect");
							InContext.Expect(Upgrade.Requires.IsEmpty() || GameContext::Get<UpgradeManager>().GetRequirement(Upgrade.Id.View()),
								std::string(Upgrade.Id.View()) + ": its requirement exists");
							InContext.Expect(Upgrade.MaxLevel > 0, std::string(Upgrade.Id.View()) + ": has levels");
							InContext.Expect(Upgrade.BaseCost > 0, std::string(Upgrade.Id.View()) + ": costs something");
							InContext.ExpectEqual(GameContext::Get<UpgradeManager>().GetNextCost(PlayerProfile(), Upgrade.Id.View()), Upgrade.BaseCost, std::string(Upgrade.Id.View()) + ": first level costs the base price");
						} });

	InSuite.Add("FStoredString: cross-pool equality, Find without interning, and ToPool conversion", [](TestContext& InContext)
		{
						FStoredString::ClearTransientStrings();
						const std::size_t PersistentBefore{ FPersistentString::GetStringCount() };

						const FPersistentString PersistentKey("refactor.guard.key");
						const FTransientString TransientSame("refactor.guard.key");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 1, "persistent pool grew by 1");
						InContext.ExpectEqual(FTransientString::GetStringCount(), std::size_t(1), "transient pool grew by 1");
						InContext.Expect(PersistentKey == TransientSame, "persistent and transient handles with same text compare equal");
						InContext.Expect(PersistentKey == "refactor.guard.key", "handle compares equal to literal");

						const FStoredString UnknownPersistent{ FPersistentString::Find("refactor.guard.never_interned") };
						const FTransientString UnknownTransient{ FTransientString::Find("refactor.guard.never_interned") };
						InContext.Expect(!UnknownPersistent.IsValid() && !UnknownTransient.IsValid(), "Find returns empty for unknown text");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 1, "Find never grows persistent pool");
						InContext.ExpectEqual(FTransientString::GetStringCount(), std::size_t(1), "Find never grows transient pool");

						const FTransientString Converted{ PersistentKey.ToPool(false) };
						InContext.Expect(!Converted.IsPersistent() && Converted == PersistentKey, "ToPool(false) produces equal transient handle");

						FStoredString::ClearTransientStrings();
						InContext.ExpectEqual(FTransientString::GetStringCount(), std::size_t(0), "clearing transient pool empties only transient");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 1, "clearing transient pool keeps persistent");
						InContext.Expect(PersistentKey == "refactor.guard.key", "persistent handle remains readable after transient flush"); });

	InSuite.Add("TMap: TKeyLike Find mutates non-const entries without interning new keys", [](TestContext& InContext)
		{
						FStoredString::ClearTransientStrings();
						const std::size_t PersistentBefore{ FPersistentString::GetStringCount() };

						TMap<FPersistentString, int> Map;
						Map.InsertOrAssign("alpha", 10);
						Map.InsertOrAssign(std::string("beta"), 20);
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 2, "InsertOrAssign interns inserted keys");

						// Lookup with unknown string_view / literal must not intern into the pool
						InContext.Expect(Map.Find("missing_key") == nullptr, "missing literal lookup returns nullptr");
						InContext.Expect(Map.Find(std::string_view("missing_view")) == nullptr, "missing string_view lookup returns nullptr");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 2, "failed TKeyLike lookups never grow pool");

						// Non-const Find must return mutable pointer
						int* FoundAlpha{ Map.Find(std::string("alpha")) };
						InContext.Expect(FoundAlpha != nullptr && *FoundAlpha == 10, "non-const Find locates existing entry");
						if (FoundAlpha)
						{
							*FoundAlpha = 99;
						}
						InContext.ExpectEqual(*Map.Find("alpha"), 99, "mutation through non-const Find persists");

						const TMap<FPersistentString, int>& ConstMap{ Map };
						const int* ConstBeta{ ConstMap.Find("beta") };
						InContext.Expect(ConstBeta != nullptr && *ConstBeta == 20, "const Find locates existing entry"); });
	InSuite.Add("JsonValue: FPersistentString round-trips through JSON text and compares equal to String", [](TestContext& InContext)
		{
						model::JsonValue::Object Members;
						Members.InsertOrAssign("key_fstr", model::JsonValue(FPersistentString("value_one")));
						Members.InsertOrAssign("key_str", model::JsonValue(std::string("value_one")));

						const model::JsonValue Original(std::move(Members));
						InContext.Expect(*Original.GetMembers().Find("key_fstr") == *Original.GetMembers().Find("key_str"),
							"JsonValue from FPersistentString equals JsonValue from std::string");

						bool bParsedOk{ false };
						const model::JsonValue Parsed{ model::JsonValue::Parse(Original.ToString(), &bParsedOk) };
						InContext.Expect(bParsedOk && Parsed.IsObject(), "serialized JsonValue parses back");
						InContext.Expect(Parsed == Original, "parsed JsonValue equals original with FPersistentString members"); });

	InSuite.Add("TFunction & TFunctionRef: small, large, and move-only callables behave reliably", [](TestContext& InContext)
		{
						// Inline small capture
						int Factor{ 3 };
						TFunction<int(int)> SmallFn = [Factor](int InValue) { return InValue * Factor; };
						InContext.Expect(static_cast<bool>(SmallFn), "small TFunction is valid");
						InContext.ExpectEqual(SmallFn(4), 12, "small TFunction invokes correctly");

						// Capture near the 64-byte ~48 inline storage limit
						std::array<int, 12> Payload{};
						Payload[0] = 7;
						Payload[11] = 5;
						TFunction<int()> LargeFn = [Payload]() { return Payload[0] + Payload[11]; };
						InContext.ExpectEqual(LargeFn(), 12, "inline-max TFunction invokes captured callable");

						TFunction<int()> MovedLargeFn{ std::move(LargeFn) };
						InContext.Expect(!LargeFn && static_cast<bool>(MovedLargeFn), "moving TFunction transfers ownership and clears source");
						InContext.ExpectEqual(MovedLargeFn(), 12, "moved large TFunction remains callable");

						// Move-only capture
						TUniquePtr<int> Ptr{ MakeUnique<int>(42) };
						TFunction<int()> MoveOnlyFn = [Held = std::move(Ptr)]() { return *Held; };
						InContext.ExpectEqual(MoveOnlyFn(), 42, "TFunction supports move-only captures");

						// TFunctionRef non-owning invocation
						int Accumulator{ 0 };
						auto AddToAcc = [&Accumulator](int InDelta) { Accumulator += InDelta; };
						TFunctionRef<void(int)> Ref(AddToAcc);
						Ref(15);
						Ref(27);
						InContext.ExpectEqual(Accumulator, 42, "TFunctionRef forwards mutations to caller state"); });

	InSuite.Add("Levels: the validator accepts a good level and rejects bad ones", [](TestContext& InContext)
		{
						InContext.Expect(LevelLoader::Validate(ValidLevel()).empty(), "a level with P and E is valid");

						LevelData NoPlayer{ ValidLevel() };
						NoPlayer.Rows[GridRows - 1][2] = tiles::Empty;
						InContext.ExpectEqual(LevelLoader::Validate(NoPlayer), std::string("LEVEL_ERROR_PLAYER"), "no player");

						LevelData NoEnemies{ ValidLevel() };
						NoEnemies.Rows[0][0] = tiles::Empty;
						InContext.ExpectEqual(LevelLoader::Validate(NoEnemies), std::string("LEVEL_ERROR_ENEMY"), "no spawner");

						LevelData BadTile{ ValidLevel() };
						BadTile.Rows[3][3] = 'x';
						InContext.ExpectEqual(LevelLoader::Validate(BadTile), std::string("LEVEL_ERROR_TILE"), "unknown tile");

						LevelData BadSize{ ValidLevel() };
						BadSize.Rows[2] = "...";
						InContext.ExpectEqual(LevelLoader::Validate(BadSize), std::string("LEVEL_ERROR_SIZE"), "wrong row width");

						LevelData Wide{ ValidLevel() };
						for (std::string& Row : Wide.Rows)
						{
							Row += Row;
						}
						Wide.Rows.PushBack(Wide.Rows.Front());
						for (std::string& Row : Wide.Rows)
						{
							std::replace(Row.begin() + static_cast<std::ptrdiff_t>(Row.size() / 2), Row.end(), tiles::PlayerSpawn, tiles::Empty);
						}
						InContext.ExpectEqual(LevelLoader::Validate(Wide), std::string(), "a bigger map than 16x11 is valid");
						InContext.ExpectEqual(Wide.GetColumnCount(), GridColumns * 2, "columns come from the row length");
						InContext.ExpectEqual(Wide.GetRowCount(), GridRows + 1, "rows come from the row count");

						LevelData Tiny{ ValidLevel() };
						Tiny.Rows.Resize(2);
						InContext.ExpectEqual(LevelLoader::Validate(Tiny), std::string("LEVEL_ERROR_SIZE"), "too small a map");

						LevelData TwoPlayers{ ValidLevel() };
						TwoPlayers.Rows[5][5] = tiles::PlayerSpawn;
						InContext.ExpectEqual(LevelLoader::Validate(TwoPlayers), std::string("LEVEL_ERROR_PLAYER"), "two players");

						LevelData Walled{ ValidLevel() };
						Walled.Rows[0][1] = tiles::Stone;
						Walled.Rows[1][0] = tiles::Brick;
						InContext.Expect(LevelLoader::Validate(Walled).empty(), "brick can be shot through");
						Walled.Rows[1][0] = tiles::Stone;
						InContext.ExpectEqual(LevelLoader::Validate(Walled), std::string("LEVEL_ERROR_BLOCKED"), "a spawner shut in by stone"); });

	InSuite.Add("Levels: a wave may only use spawners that are on the map", [](TestContext& InContext)
		{
						LevelData CurrentLevel{ ValidLevel() };
						Wave CurrentWave;
						CurrentWave.Entries.PushBack({ '3', 2 });
						CurrentLevel.Waves.PushBack(CurrentWave);
						InContext.ExpectEqual(LevelLoader::Validate(CurrentLevel), std::string("LEVEL_ERROR_ENEMY"), "spawner 3 is not on the map");

						CurrentLevel.Rows[1][1] = '3';
						InContext.Expect(LevelLoader::Validate(CurrentLevel).empty(), "valid once the spawner 3 is placed");
						InContext.ExpectEqual(LevelLoader::GetTotalEnemies(CurrentLevel), 2, "total enemies of the waves"); });

	InSuite.Add("Levels: spawner pools follow classes, names and restrictions", [](TestContext& InContext)
		{
						const auto& Catalog{ GameContext::Get<EnemyCatalog>() };
						InContext.Expect(Catalog.GetAll().Size() >= 3, "the catalog has enemies");

						SpawnRule Anyone;
						InContext.ExpectEqual(LevelLoader::ResolvePool(Anyone).Size(), Catalog.GetAll().Size(), "an empty rule allows everyone");

						SpawnRule LightOnly;
						LightOnly.Types = { EEnemyType::Light };
						const auto Light{ LevelLoader::ResolvePool(LightOnly) };
						InContext.ExpectEqual(Light.Size(), Catalog.GetByType(EEnemyType::Light).Size(), "only the Light class");
						for (const auto& CurrentId : Light)
						{
							InContext.Expect(Catalog.Find(CurrentId) && Catalog.Find(CurrentId)->Kind == EEnemyType::Light, CurrentId + " is Light");
						}

						SpawnRule BossOnly;
						BossOnly.Enemies = { FPersistentString{ "Boss" } };
						const auto Boss{ LevelLoader::ResolvePool(BossOnly) };
						InContext.Expect(Boss.Size() == 1 && Boss[0] == "Boss", "a particular enemy");

						SpawnRule Restricted;
						Restricted.Types = { EEnemyType::Light, EEnemyType::Medium };
						Restricted.ExcludeEnemies = { FPersistentString{ "Basic" } };
						const auto Pool{ LevelLoader::ResolvePool(Restricted) };
						InContext.Expect(std::find(Pool.begin(), Pool.end(), "Basic") == Pool.end(), "an excluded enemy is not sent");
						InContext.Expect(std::find(Pool.begin(), Pool.end(), "Fast") != Pool.end(), "other enemies of the class stay");

						SpawnRule NoHeavy;
						NoHeavy.ExcludeTypes = { EEnemyType::Heavy, EEnemyType::Boss };
						for (const auto& CurrentId : LevelLoader::ResolvePool(NoHeavy))
						{
							const EEnemyType CurrentType{ Catalog.Find(CurrentId)->Kind };
							InContext.Expect(CurrentType != EEnemyType::Heavy && CurrentType != EEnemyType::Boss, CurrentId + " is not an excluded class");
						} });

	InSuite.Add("Levels: the editor format lists the level and its enemies", [](TestContext& InContext)
		{
						LevelData CurrentLevel{ ValidLevel() };
						CurrentLevel.TotalEnemies = 9;
						const std::string Json{ LevelLoader::ToJson(CurrentLevel) };
						InContext.Expect(Json.find("\"total\": 9") != std::string::npos, "total enemies written");
						InContext.Expect(Json.find("\"Basic\"") != std::string::npos, "enemy ids written");
						InContext.Expect(Json.find('P') != std::string::npos, "the map is written"); });

	InSuite.Add("Data: every built-in level loads and every spawner can send someone", [](TestContext& InContext)
		{
						const int CurrentCount{ LevelLoader::GetBuiltinCount() };
						InContext.Expect(CurrentCount >= 1, "there are built-in levels");
						for (int Index = 0; Index < CurrentCount; ++Index)
						{
							LevelData CurrentLevel;
							const std::string CurrentId{ LevelLoader::BuiltinId(Index) };
							InContext.Expect(LevelLoader::Load(CurrentId, CurrentLevel), CurrentId + " loads");
							for (const auto& CurrentWave : CurrentLevel.Waves)
							{
								for (const auto& CurrentEntry : CurrentWave.Entries)
								{
									const auto Pool{ LevelLoader::ResolvePool(LevelLoader::GetRule(CurrentLevel, CurrentEntry.Spawner)) };
									InContext.Expect(!Pool.IsEmpty(), CurrentId + ": spawner " + std::string(1, CurrentEntry.Spawner) + " has a non-empty pool");
								}
							}
						} });
}
} // namespace game::tests
