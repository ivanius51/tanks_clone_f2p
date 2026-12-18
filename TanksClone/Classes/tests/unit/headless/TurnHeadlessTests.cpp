#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/TurnHeadlessTests.h"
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
#include <type_traits>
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
#include "model/stats/Stats.h"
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
#include "model/combat/HitResolver.h"
#include "model/combat/PickupLifetime.h"
#include "model/combat/TankComponents.h"
#include "model/component/ComponentSet.h"
#include "model/combat/ShellFlight.h"
#include "model/combat/WaveSchedule.h"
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
void AddTurnHeadlessTests(TestSuite& InSuite)
{
	using model::TurnState;

	InSuite.Add("Turning: angles take the shorter way and wrap around", [](TestContext& InContext)
		{
						InContext.ExpectNear(TurnState::Difference(0.0f, 270.0f), -90.0f, 0.001f, "up to left is a left turn");
						InContext.ExpectNear(TurnState::Difference(270.0f, 0.0f), 90.0f, 0.001f, "left to up is a right turn");
						InContext.ExpectNear(TurnState::Normalize(-90.0f), 270.0f, 0.001f, "negative angles wrap");
						InContext.ExpectNear(TurnState::Normalize(450.0f), 90.0f, 0.001f, "large angles wrap"); });

	InSuite.Add("Turning: a half turn takes twice the quarter-turn time", [](TestContext& InContext)
		{
						TurnState Turn;
						Turn.Start(90.0f, 270.0f, 0.3f);
						Turn.Update(0.45f);
						InContext.Expect(Turn.IsTurning(), "still turning after 1.5 quarter times");
						Turn.Update(0.2f);
						InContext.Expect(!Turn.IsTurning(), "done after two"); });

	InSuite.Add("Turning: a turn eases out and ends on its target in its time", [](TestContext& InContext)
		{
						TurnState Turn;
						Turn.Start(0.0f, 90.0f, 0.2f);
						InContext.Expect(Turn.IsTurning(), "turning");
						InContext.Expect(!Turn.Update(0.1f), "not finished halfway");
						InContext.Expect(Turn.GetAngle() > 45.0f && Turn.GetAngle() < 90.0f, "ease-out: more than half the way at half the time");
						InContext.Expect(Turn.Update(0.1f), "finishes on time");
						InContext.ExpectNear(Turn.GetAngle(), 90.0f, 0.001f, "on target");
						InContext.Expect(!Turn.IsTurning(), "stopped");
						Turn.Start(90.0f, 90.0f, 0.2f);
						InContext.Expect(!Turn.IsTurning(), "the same facing starts no turn"); });

	InSuite.Add("Turning: a counter-turn goes back to the previous facing, faster when started early", [](TestContext& InContext)
		{
						TurnState Turn;
						Turn.SetEaseRate(1.0f);
						Turn.Start(0.0f, 90.0f, 0.4f);
						Turn.Update(0.1f);
						InContext.Expect(Turn.Reverse(0.2f), "reversed");
						InContext.ExpectNear(Turn.GetTarget(), 0.0f, 0.001f, "heads back to the old facing");
						InContext.ExpectNear(Turn.GetPrevious(), 90.0f, 0.001f, "the abandoned target becomes the previous facing");
						InContext.Expect(!Turn.Update(0.04f), "a quarter undone takes a quarter of the counter-turn time");
						InContext.Expect(Turn.Update(0.02f), "and ends then");
						InContext.ExpectNear(Turn.GetAngle(), 0.0f, 0.001f, "back on the old facing");
						InContext.Expect(!Turn.Reverse(0.2f), "nothing to reverse after the turn"); });


	InSuite.Add("AI features: profile, enemy, difficulty and level switches apply in order, the last one winning", [](TestContext& InContext)
		{
						model::AiFeatureSet Features;
						Features.Apply({ { "dodge", true },{ "group", false },{ "unknown", true } });
						Features.Apply({ { "group", true } });
						Features.Apply({ { "dodge", false } });
						InContext.Expect(!Features.Has(model::AiFeature::Dodge), "the level turned dodging off");
						InContext.Expect(Features.Has(model::AiFeature::Group), "the difficulty turned the group on");
						InContext.Expect(!Features.Has(model::AiFeature::Flank), "untouched features stay off");
						InContext.Expect(model::AiFeatureSet::FromName("guard_drops") == model::AiFeature::GuardDrops && !model::AiFeatureSet::FromName("x"), "names"); });

	InSuite.Add("Anti-camping: a player who stays in one spot long enough counts as camping, moving away resets it", [](TestContext& InContext)
		{
						model::CampWatch Watch;
						Watch.Configure(10.0f, 2.0f);
						Watch.Update({ 0.0f, 0.0f }, 0.5f);
						for (int Step = 0; Step < 3; ++Step)
						{
							Watch.Update({ 3.0f, 4.0f }, 0.5f);
						}
						InContext.Expect(!Watch.IsCamping(), "1.5 s is not yet camping");
						Watch.Update({ -5.0f, 0.0f }, 0.5f);
						InContext.Expect(Watch.IsCamping(), "2 s within the radius is camping");
						Watch.Update({ 30.0f, 0.0f }, 0.5f);
						InContext.Expect(!Watch.IsCamping() && Watch.GetStillTime() == 0.0f, "leaving the circle starts over"); });


	InSuite.Add("AI tactics: in the player's row or column while reloading, step out of it, away from the player", [](TestContext& InContext)
		{
						const model::Vec2f Player(100.0f, 100.0f);
						InContext.Expect(model::AiTactics::IsExposed({ 105.0f, 400.0f }, Player, 10.0f), "same column");
						InContext.Expect(model::AiTactics::IsExposed({ 400.0f, 95.0f }, Player, 10.0f), "same row");
						InContext.Expect(!model::AiTactics::IsExposed({ 200.0f, 300.0f }, Player, 10.0f), "off both lines");
						const model::Vec2f Up{ model::AiTactics::SidestepDirection({ 95.0f, 400.0f }, Player) };
						InContext.Expect(Up.X == -1.0f && Up.Y == 0.0f, "in a column it steps sideways, away from the player's side");
						const model::Vec2f Side{ model::AiTactics::SidestepDirection({ 400.0f, 101.0f }, Player) };
						InContext.Expect(Side.X == 0.0f && Side.Y == 1.0f, "in a row it steps up or down");
						InContext.Expect(model::AiFeatureSet::FromName("cover") == model::AiFeature::Cover
							&& model::AiFeatureSet::FromName("fake_turn") == model::AiFeature::FakeTurn, "feature names"); });

	InSuite.Add("AI debug: every tactic has a name to show over the tank", [](TestContext& InContext)
		{
						for (size_t Index = 0; Index < static_cast<size_t>(model::EAiTactic::Count); ++Index)
						{
							InContext.Expect(!model::GetTacticName(static_cast<model::EAiTactic>(Index)).empty(), "tactic " + std::to_string(Index) + " has a name");
						}
						InContext.Expect(model::GetTacticName(model::EAiTactic::HuntCamper) == "hunt camper", "a known name"); });

	InSuite.Add("Bullet clash: each bullet loses the other's health, the weaker one breaks", [](TestContext& InContext)
		{
						const model::ClashResult Even{ model::Clash(1, 1) };
						InContext.Expect(Even.LeftA == 0 && Even.LeftB == 0, "equal bullets break each other");
						const model::ClashResult Heavy{ model::Clash(4, 1) };
						InContext.Expect(Heavy.LeftA == 3 && Heavy.LeftB == 0, "a heavy shell goes on, weakened");
						const model::ClashResult Weak{ model::Clash(2, 4) };
						InContext.Expect(Weak.LeftA == 0 && Weak.LeftB == 2, "the weaker one breaks"); });

	InSuite.Add("Projectile hit rules: bounce off walls, spend on chip, friendly share on allies", [](TestContext& InContext)
		{
						const model::ProjectileHitOutcome Bounce{ model::ResolveProjectileHit({ model::ProjectileTarget::Wall, 2, 3, false, 1.0f }) };
						InContext.Expect(Bounce.Action == model::ProjectileAction::Bounce && Bounce.BouncesLeft == 1 && !Bounce.bShellSpent, "wall with bounces left bounces");
						const model::ProjectileHitOutcome Chip{ model::ResolveProjectileHit({ model::ProjectileTarget::Wall, 0, 3, false, 1.0f }) };
						InContext.Expect(Chip.Action == model::ProjectileAction::ChipWall && Chip.bShellSpent, "wall without bounces is chipped");
						const model::ProjectileHitOutcome Ally{ model::ResolveProjectileHit({ model::ProjectileTarget::Tank, 2, 4, true, 0.5f }) };
						InContext.Expect(Ally.Action == model::ProjectileAction::DamageTarget && Ally.Damage == 2, "ally takes the share");
						const model::ProjectileHitOutcome Enemy{ model::ResolveProjectileHit({ model::ProjectileTarget::Tank, 0, 4, false, 0.5f }) };
						InContext.Expect(Enemy.Damage == 4, "enemy takes full damage"); });

	InSuite.Add("Friendly fire share: scales damage to allies, never below 1 while on", [](TestContext& InContext)
		{
						InContext.Expect(model::FriendlyDamage(4, 1.0f) == 4, "full share");
						InContext.Expect(model::FriendlyDamage(4, 0.5f) == 2, "half share");
						InContext.Expect(model::FriendlyDamage(1, 0.2f) == 1, "at least 1");
						InContext.Expect(model::FriendlyDamage(4, 0.0f) == 0, "share 0 means no damage");
						const auto Root{ JsonConfigNode::Parse(R"({"default":"a","modes":[{"id":"a","friendly_fire_share":0.5,"bullet_clash":true},{"id":"b"}]})", "test") };
						model::DifficultyBook Book;
						Book.Load(*Root);
						InContext.Expect(Book.Find("a").bBulletClash && std::abs(Book.Find("a").FriendlyFireShare - 0.5f) < 0.001f, "read from difficulty");
						InContext.Expect(!Book.Find("b").bBulletClash && Book.Find("b").FriendlyFireShare == 1.0f, "defaults: no clash, full share"); });

	InSuite.Add("Script: setup steps set health, buff, tactic and end the level, and write back the same", [](TestContext& InContext)
		{
						struct SetupWorld : model::IScriptWorld
						{
							TArray<std::string> Log;
							bool HasActor(const std::string&) const override { return true; }
							bool IsGone(const std::string&) const override { return false; }
							model::Vec2f GetCell(const std::string&) const override { return model::Vec2f(); }
							bool IsAt(const std::string&, const model::Vec2f&) const override { return true; }
							bool IsFacing(const std::string&, const std::string&) const override { return true; }
							bool HasEvent(const std::string&) const override { return false; }
							void MoveTo(const std::string&, const model::Vec2f&) override {}
							void Face(const std::string&, const std::string&) override {}
							void Shoot(const std::string&) override {}
							void ShowCaption(const std::string&) override {}
							void StopActor(const std::string&) override {}
							void SetHealth(const std::string& InActor, const float InShare) override { Log.PushBack("health " + InActor + " " + std::to_string(static_cast<int>(InShare * 100.0f))); }
							void ApplyBuff(const std::string& InActor, const std::string& InBuff) override { Log.PushBack("buff " + InActor + " " + InBuff); }
							void SetTactic(const std::string& InActor, const std::string& InTactic) override { Log.PushBack("tactic " + InActor + " " + InTactic); }
							void EndLevel(const bool bInWin) override { Log.PushBack(bInWin ? "win" : "lose"); }
						};
						const auto Root{ JsonConfigNode::Parse(R"({"actors":{"a":"enemy#1"},"steps":[
				{"actor":"a","set_health":0.25},{"actor":"a","buff":"rage"},{"actor":"a","tactic":"flank"},{"end_level":"lose"}]})", "test") };
						const model::Script Loaded{ model::Script::FromConfig(*Root) };
						InContext.ExpectEqual(Loaded.Steps.Size(), std::size_t(4), "four steps are read");
						model::ScriptPlayer Player(Loaded);
						SetupWorld World;
						Player.Update(0.1f, World);
						const TArray<std::string> Wanted{ "health a 25", "buff a rage", "tactic a flank", "lose" };
						InContext.Expect(World.Log == Wanted && !Player.IsRunning(), "all four run at once, in order");
						const auto Written{ JsonConfigNode::Parse(Loaded.ToJson().ToString(), "test") };
						const model::Script Again{ model::Script::FromConfig(*Written) };
						InContext.Expect(Again.Steps.Size() == 4 && Again.Steps[0].Amount == 0.25f && Again.Steps[1].Text == "rage" && Again.Steps[2].Text == "flank" && !Again.Steps[3].bWin, "the steps write back the same"); });

	InSuite.Add("Script: lock input and camera steps call the world in order, wait their seconds and write back the same", [](TestContext& InContext)
		{
						struct CamWorld : model::IScriptWorld
						{
							TArray<std::string> Log;
							bool HasActor(const std::string&) const override { return true; }
							bool IsGone(const std::string&) const override { return false; }
							model::Vec2f GetCell(const std::string&) const override { return model::Vec2f(); }
							bool IsAt(const std::string&, const model::Vec2f&) const override { return true; }
							bool IsFacing(const std::string&, const std::string&) const override { return true; }
							bool HasEvent(const std::string&) const override { return false; }
							void MoveTo(const std::string&, const model::Vec2f&) override {}
							void Face(const std::string&, const std::string&) override {}
							void Shoot(const std::string&) override {}
							void ShowCaption(const std::string&) override {}
							void StopActor(const std::string&) override {}
							void SetInputLocked(const bool bInLocked) override { Log.PushBack(bInLocked ? "lock" : "unlock"); }
							void CameraZoom(const float InZoom, const float InSeconds) override { Log.PushBack("zoom " + std::to_string(static_cast<int>(InZoom * 100.0f)) + " " + std::to_string(static_cast<int>(InSeconds * 100.0f))); }
							void CameraFocus(const std::string& InActor, const float InSeconds) override { Log.PushBack("focus " + InActor + " " + std::to_string(static_cast<int>(InSeconds * 100.0f))); }
							void CameraMove(const model::Vec2f& InCell, const float InSeconds) override { Log.PushBack("move " + std::to_string(static_cast<int>(InCell.X)) + "," + std::to_string(static_cast<int>(InCell.Y)) + " " + std::to_string(static_cast<int>(InSeconds * 100.0f))); }
							void CameraReset(const float InSeconds) override { Log.PushBack("reset " + std::to_string(static_cast<int>(InSeconds * 100.0f))); }
						};
						const auto Root{ JsonConfigNode::Parse(R"({"actors":{"a":"enemy#1"},"steps":[
				{"lock_input":true},{"camera_zoom":1.4,"seconds":1.0},{"camera_focus":"a","seconds":2.0},{"camera_move":[3,4],"seconds":0.5,"blocking":false},{"camera_reset":true,"seconds":1.0},{"unlock_input":true}]})", "test") };
						const model::Script Loaded{ model::Script::FromConfig(*Root) };
						InContext.ExpectEqual(Loaded.Steps.Size(), std::size_t(6), "six steps are read");
						model::ScriptPlayer Player(Loaded);
						CamWorld World;
						Player.Update(0.1f, World);
						InContext.Expect(World.Log == TArray<std::string>{"lock", "zoom 140 100"}&& Player.IsRunning(), "first two steps run and zoom blocks");
						Player.Update(1.0f, World);
						InContext.Expect(World.Log == TArray<std::string>{"lock", "zoom 140 100", "focus a 200"}&& Player.IsRunning(), "focus starts and blocks");
						Player.Update(2.0f, World);
						InContext.Expect(World.Log == TArray<std::string>{"lock", "zoom 140 100", "focus a 200", "move 3,4 50", "reset 100"}&& Player.IsRunning(), "move runs and reset starts");
						Player.Update(1.0f, World);
						InContext.Expect(World.Log == TArray<std::string>{"lock", "zoom 140 100", "focus a 200", "move 3,4 50", "reset 100", "unlock"} && !Player.IsRunning(), "unlock runs and player stops");
						const auto Written{ JsonConfigNode::Parse(Loaded.ToJson().ToString(), "test") };
						const model::Script Again{ model::Script::FromConfig(*Written) };
						InContext.ExpectEqual(Again.Steps.Size(), std::size_t(6), "six steps are written back");
						InContext.ExpectEqual(Again.Steps[1].Amount, 1.4f, "zoom amount is preserved");
						InContext.ExpectEqual(Again.Steps[2].Target, std::string("a"), "focus target is preserved");
						InContext.Expect(!Again.Steps[3].bBlocking, "move step is non-blocking");
						InContext.Expect(Again.Steps[4].Kind == model::ScriptStepKind::CameraReset, "reset step kind is preserved"); });

	InSuite.Add("ScriptCamera: zoom and focus ease over their seconds, follow a moving point and return to the player", [](TestContext& InContext)
		{
						model::ScriptCamera Camera;
						const model::Vec2f Player(10.0f, 10.0f);
						Camera.Update(0.0f, Player);
						InContext.Expect(!Camera.IsActive() && Camera.GetFocus().X == 10.0f && Camera.GetZoom() == 1.0f, "idle: follows the player at zoom 1");
						Camera.SetZoom(2.0f, 1.0f);
						Camera.Update(0.5f, Player);
						InContext.Expect(Camera.GetZoom() > 1.4f && Camera.GetZoom() < 1.6f, "halfway through the zoom (eased, so 1.5)");
						Camera.Update(0.6f, Player);
						InContext.ExpectEqual(Camera.GetZoom(), 2.0f, "zoom ends at the target");
						Camera.FocusOn(model::Vec2f(30.0f, 10.0f), 2.0f);
						Camera.Update(1.0f, Player);
						InContext.Expect(Camera.GetFocus().X > 19.0f && Camera.GetFocus().X < 21.0f, "halfway to the focus point");
						Camera.SetFocusPoint(model::Vec2f(50.0f, 10.0f));
						Camera.Update(1.5f, Player);
						InContext.ExpectEqual(Camera.GetFocus().X, 50.0f, "ends on the moved target");
						Camera.Reset(1.0f);
						Camera.Update(0.5f, Player);
						InContext.Expect(Camera.GetFocus().X > 29.0f && Camera.GetFocus().X < 31.0f, "returning: halfway back to the player");
						Camera.Update(0.6f, Player);
						InContext.Expect(Camera.GetFocus().X == 10.0f && Camera.GetZoom() == 1.0f && !Camera.IsActive(), "back to the player at zoom 1");
						Camera.FocusOn(model::Vec2f(5.0f, 5.0f), 0.0f);
						Camera.Update(0.0f, Player);
						InContext.ExpectEqual(Camera.GetFocus().Y, 5.0f, "zero seconds is instant"); });

	InSuite.Add("Script: until waits on counters (kills>=N) and on the player entering an area", [](TestContext& InContext)
		{
						struct EventWorld : model::IScriptWorld
						{
							int Kills{ 0 };
							model::Vec2f PlayerCell;
							bool HasActor(const std::string&) const override { return true; }
							bool IsGone(const std::string&) const override { return false; }
							model::Vec2f GetCell(const std::string&) const override { return model::Vec2f(); }
							bool IsAt(const std::string&, const model::Vec2f&) const override { return true; }
							bool IsFacing(const std::string&, const std::string&) const override { return true; }
							bool HasEvent(const std::string&) const override { return false; }
							void MoveTo(const std::string&, const model::Vec2f&) override {}
							void Face(const std::string&, const std::string&) override {}
							void Shoot(const std::string&) override {}
							void ShowCaption(const std::string&) override {}
							void StopActor(const std::string&) override {}
							int GetCounter(const std::string& InName) const override { return InName == "kills" ? Kills : 0; }
							bool IsPlayerInArea(const model::Vec2f& InOrigin, const model::Vec2f& InSize) const override
							{
								return PlayerCell.X >= InOrigin.X && PlayerCell.X < InOrigin.X + InSize.X && PlayerCell.Y >= InOrigin.Y && PlayerCell.Y < InOrigin.Y + InSize.Y;
							}
						};
						const auto Root{ JsonConfigNode::Parse(R"({"steps":[{"until":"kills>=2","timeout":100},{"until":"player.in_area:4,5,2,2","timeout":100}]})", "test") };
						model::ScriptPlayer Player(model::Script::FromConfig(*Root));
						EventWorld World;
						Player.Update(0.1f, World);
						InContext.ExpectEqual(Player.GetStepIndex(), std::size_t(0), "waits for two kills");
						World.Kills = 1;
						Player.Update(0.1f, World);
						InContext.ExpectEqual(Player.GetStepIndex(), std::size_t(0), "one kill is not enough");
						World.Kills = 2;
						Player.Update(0.1f, World);
						InContext.ExpectEqual(Player.GetStepIndex(), std::size_t(1), "two kills move on");
						World.PlayerCell = { 3.0f, 5.0f };
						Player.Update(0.1f, World);
						InContext.Expect(Player.IsRunning(), "outside the area it keeps waiting");
						World.PlayerCell = { 5.0f, 6.0f };
						Player.Update(0.1f, World);
						InContext.Expect(!Player.IsRunning(), "inside the area it finishes"); });

	InSuite.Add("Script: steps run in order, moves wait to arrive, shots are spaced, until ends on an event", [](TestContext& InContext)
		{
						struct FakeWorld : model::IScriptWorld
						{
							TArray<std::string> Log;
							int MovesLeft{ 2 };
							bool bDestroyed{ false };
							bool HasActor(const std::string& InActor) const override { return InActor == "a" || InActor == "b"; }
							bool IsGone(const std::string& InActor) const override { return InActor == "ghost"; }
							model::Vec2f GetCell(const std::string&) const override { return model::Vec2f(1.0f, 1.0f); }
							model::Vec2f LastTarget;
							bool IsAt(const std::string&, const model::Vec2f&) const override { return MovesLeft <= 0; }
							bool IsFacing(const std::string&, const std::string&) const override { return true; }
							bool HasEvent(const std::string& InEvent) const override { return InEvent == "b.destroyed" && bDestroyed; }
							void MoveTo(const std::string& InActor, const model::Vec2f& InCell) override { --MovesLeft; LastTarget = InCell; Log.PushBack("move " + InActor); }
							void Face(const std::string& InActor, const std::string&) override { Log.PushBack("face " + InActor); }
							void Shoot(const std::string& InActor) override { Log.PushBack("shoot " + InActor); }
							void ShowCaption(const std::string& InText) override { Log.PushBack("caption " + InText); }
							void StopActor(const std::string& InActor) override { Log.PushBack("stop " + InActor); }
						};
						const auto Root{ JsonConfigNode::Parse(R"({"actors":{"a":"enemy#1","b":"enemy#2"},"steps":[
				{"wait":1.0},{"actor":"a","move_by":[0,3]},{"actor":"a","face":"b"},{"caption":"hi"},
				{"actor":"a","shoot":2,"interval":0.5},{"actor":"ghost","shoot":1},{"until":"b.destroyed","timeout":4}]})", "test") };
						const model::Script Loaded{ model::Script::FromConfig(*Root) };
						InContext.Expect(Loaded.Steps.Size() == 7 && Loaded.Actors.Find("b") != nullptr && *Loaded.Actors.Find("b") == "enemy#2", "steps and actors are read");
						model::ScriptPlayer Player(Loaded);
						FakeWorld World;
						Player.Update(0.5f, World);
						InContext.Expect(World.Log.IsEmpty(), "waits before the first step");
						Player.Update(0.6f, World);
						Player.Update(0.1f, World);
						Player.Update(0.1f, World);
						InContext.Expect(World.Log.Size() >= 2 && World.Log[0] == "move a" && World.Log[1] == "move a", "moves until it arrives");
						InContext.Expect(World.LastTarget.X == 1.0f && World.LastTarget.Y == 4.0f, "move_by is counted from where the actor stands");
						const TArray<std::string> AfterMove(World.Log.begin() + 2, World.Log.end());
						InContext.Expect(AfterMove.Size() == 4 && AfterMove[0] == "stop a" && AfterMove[1] == "stop a" && AfterMove[2] == "caption hi" && AfterMove[3] == "shoot a", "arrives, faces, shows the caption and fires at once");
						Player.Update(0.3f, World);
						InContext.Expect(World.Log.Back() == "shoot a" && World.Log.Size() == 6, "the second shot waits for the interval");
						Player.Update(0.3f, World);
						InContext.Expect(World.Log.Size() == 7 && World.Log.Back() == "shoot a", "second shot");
						InContext.Expect(Player.IsRunning(), "a missing actor is skipped and until waits");
						{
							const auto LineUpRoot{ JsonConfigNode::Parse(R"({"steps":[{"actor":"a","line_up":"b","gap":2}]})", "test") };
							model::ScriptPlayer LineUp(model::Script::FromConfig(*LineUpRoot));
							FakeWorld Lined;
							LineUp.Update(0.1f, Lined);
							InContext.Expect(Lined.LastTarget.X == 1.0f && Lined.LastTarget.Y == 3.0f, "line_up in the same column keeps a gap of 2 cells");
						}
						World.bDestroyed = true;
						Player.Update(0.1f, World);
						InContext.Expect(!Player.IsRunning(), "the event ends the script"); });


	InSuite.Add("Hit face: a shot is placed on the face it hits", [](TestContext& InContext)
		{
						const model::Vec2f Up{ 0.0f, 1.0f };
						InContext.Expect(model::ShotSideClassifier::ClassifyFace(Up, { 0.0f, -1.0f }) == model::HitFace::Front, "a shot flying at the nose hits the front");
						InContext.Expect(model::ShotSideClassifier::ClassifyFace(Up, { 0.0f, 1.0f }) == model::HitFace::Back, "a shot from behind hits the back");
						InContext.Expect(model::ShotSideClassifier::ClassifyFace(Up, { 1.0f, 0.0f }) == model::HitFace::Left, "a shot flying right comes from the left");
						InContext.Expect(model::ShotSideClassifier::ClassifyFace(Up, { -1.0f, 0.0f }) == model::HitFace::Right, "a shot flying left comes from the right");
						InContext.Expect(model::ShotSideClassifier::ClassifyFace({ 1.0f, 0.0f }, { 0.0f, -1.0f }) == model::HitFace::Left, "facing right, a shot from above hits its left"); });

	InSuite.Add("AI tactics: in a group only the tank nearest the player comes head on", [](TestContext& InContext)
		{
						InContext.Expect(model::AiTactics::IsClosest(100.0f, { 200.0f, 300.0f }), "nearest pins");
						InContext.Expect(!model::AiTactics::IsClosest(250.0f, { 200.0f, 300.0f }), "the others flank");
						InContext.Expect(model::AiTactics::IsClosest(100.0f, {}), "alone it pins"); });


	InSuite.Add("AI tactics: a shot is led to where a moving target will be", [](TestContext& InContext)
		{
						const model::Vec2f Aim{ model::AiTactics::LeadPoint({ 0.0f, 0.0f }, { 0.0f, 400.0f }, { 100.0f, 0.0f }, 400.0f) };
						InContext.Expect(Aim.X > 90.0f && Aim.X < 110.0f, "about one second of target travel ahead");
						const model::Vec2f Still{ model::AiTactics::LeadPoint({ 0.0f, 0.0f }, { 0.0f, 400.0f }, { 0.0f, 0.0f }, 400.0f) };
						InContext.Expect(Still == model::Vec2f(0.0f, 400.0f), "a still target is aimed at directly"); });

	InSuite.Add("AI tactics: incoming bullets are threats, passing ones are not, and the dodge steps aside", [](TestContext& InContext)
		{
						const model::Vec2f Vehicle{ 0.0f, 0.0f };
						InContext.Expect(model::AiTactics::IsThreat(Vehicle, 20.0f, { 5.0f, -200.0f }, { 0.0f, 500.0f }, 0.6f), "coming straight at it");
						InContext.Expect(!model::AiTactics::IsThreat(Vehicle, 20.0f, { 60.0f, -200.0f }, { 0.0f, 500.0f }, 0.6f), "passing to the side");
						InContext.Expect(!model::AiTactics::IsThreat(Vehicle, 20.0f, { 0.0f, 200.0f }, { 0.0f, 500.0f }, 0.6f), "flying away");
						InContext.Expect(!model::AiTactics::IsThreat(Vehicle, 20.0f, { 0.0f, -900.0f }, { 0.0f, 500.0f }, 0.6f), "too far to matter yet");
						const model::Vec2f Step{ model::AiTactics::DodgeDirection(Vehicle, { 5.0f, -200.0f }, { 0.0f, 500.0f }) };
						InContext.Expect(Step == model::Vec2f(-1.0f, 0.0f), "steps away from the side the bullet is on");
						InContext.Expect(model::AiTactics::ShouldRetreat(0.2f, 0.25f) && !model::AiTactics::ShouldRetreat(0.5f, 0.25f), "falls back only when hurt"); });


	InSuite.Add("Difficulty: spawn counts scale, round and never drop below one", [](TestContext& InContext)
		{
						InContext.ExpectEqual(model::DifficultyBook::ScaleCount(5, 1.4f), 7, "nightmare adds enemies");
						InContext.ExpectEqual(model::DifficultyBook::ScaleCount(5, 0.8f), 4, "easy removes some");
						InContext.ExpectEqual(model::DifficultyBook::ScaleCount(1, 0.1f), 1, "never zero"); });


	InSuite.Add("Boss phases: each threshold starts its phase once and in order", [](TestContext& InContext)
		{
						model::PhaseTracker Tracker;
						Tracker.Configure({ 0.5f, 0.2f });
						InContext.Expect(Tracker.Update(0.8f).IsEmpty() && Tracker.GetCurrentPhase() == -1, "no phase at full health");
						InContext.ExpectEqual(static_cast<int>(Tracker.Update(0.5f).Size()), 1, "half health starts the first");
						InContext.Expect(Tracker.Update(0.4f).IsEmpty() && Tracker.GetCurrentPhase() == 0, "not started twice");
						const TArray<int> Started{ Tracker.Update(0.0f) };
						InContext.Expect(Started.Size() == 1 && Started[0] == 1, "the second one at a fifth"); });

	InSuite.Add("Boss phases: one big hit starts every skipped phase", [](TestContext& InContext)
		{
						model::PhaseTracker Tracker;
						Tracker.Configure({ 0.5f, 0.2f });
						const TArray<int> Started{ Tracker.Update(0.1f) };
						InContext.Expect(Started.Size() == 2 && Started[0] == 0 && Started[1] == 1, "both, in order"); });


	InSuite.Add("Cloaker: fades out, stays hidden, fades back in; a reveal shows it at once", [](TestContext& InContext)
		{
						model::CloakCycle Cycle;
						Cycle.Configure(2.0f, 1.0f, 0.5f, 0.1f);
						InContext.Expect(!Cycle.IsHidden() && Cycle.GetOpacity() == 1.0f, "starts seen");
						Cycle.Update(0.6f);
						InContext.Expect(Cycle.IsHidden() && Cycle.GetOpacity() > 0.1f && Cycle.GetOpacity() < 1.0f, "fading out");
						Cycle.Update(0.5f);
						InContext.Expect(Cycle.IsHidden() && std::fabs(Cycle.GetOpacity() - 0.1f) < 0.001f, "hidden");
						Cycle.Update(1.5f);
						InContext.Expect(!Cycle.IsHidden() && Cycle.GetOpacity() < 1.0f, "fading back in after the hidden time");
						Cycle.Update(1.0f);
						InContext.Expect(Cycle.IsHidden(), "and hides again");
						Cycle.Reveal();
						InContext.Expect(!Cycle.IsHidden() && Cycle.GetOpacity() == 1.0f, "a reveal shows it fully at once"); });


	InSuite.Add("ConfigCatalog: find by id, a repeated id replaces the entry and keeps its place", [](TestContext& InContext)
		{
						model::ConfigCatalog<model::AchievementDef> Catalog;
						Catalog.Add({ "a", "A", "kills", 1 });
						Catalog.Add({ "b", "B", "kills", 2 });
						Catalog.Add({ "a", "A2", "coins", 5 });
						InContext.Expect(Catalog.GetAll().Size() == 2, "two entries");
						InContext.Expect(Catalog.Find("a") != nullptr && Catalog.Find("a")->Target == 5, "the later one wins");
						InContext.Expect(Catalog.GetAll().Front().Id == "a", "keeps the list order");
						InContext.Expect(Catalog.Find("zzz") == nullptr && !Catalog.Contains("zzz"), "unknown id"); });

	InSuite.Add("WeightedTable: weights split the picks, zero weights never get in, a seed repeats them", [](TestContext& InContext)
		{
						model::WeightedTable<std::string> Table;
						model::Random EmptyRng(1);
						InContext.Expect(Table.Pick(EmptyRng) == nullptr, "empty picks nothing");
						Table.Add("common", 3);
						Table.Add("rare", 1);
						Table.Add("never", 0);
						InContext.Expect(Table.GetTotalWeight() == 4, "zero weight is skipped");
						model::Random Rng(99);
						int Rare{ 0 };
						for (int Index = 0; Index < 4000; ++Index)
						{
							const std::string* const Picked = Table.Pick(Rng);
							InContext.Expect(Picked != nullptr && *Picked != "never", "only real entries");
							Rare += Picked && *Picked == "rare" ? 1 : 0;
						}
						InContext.Expect(Rare > 800 && Rare < 1200, "rare is about a quarter"); });


	InSuite.Add("GameEvents: events are counted and logged with their time, Clear starts over", [](TestContext& InContext)
		{
						model::GameEvents Events;
						InContext.Expect(!Events.Has("pickup.taken"), "nothing yet");
						Events.Emit("pickup.taken", 1.5);
						Events.Emit("pickup.taken", 2.0);
						Events.Emit("enemy.spawned", 2.5);
						InContext.Expect(Events.Has("pickup.taken") && Events.GetCount("pickup.taken") == 2, "counted");
						InContext.Expect(Events.GetLog().Size() == 3 && Events.GetLog()[2].Name == "enemy.spawned", "logged in order");
						Events.Clear();
						InContext.Expect(!Events.Has("pickup.taken") && Events.GetLog().IsEmpty(), "a new level starts empty"); });

	InSuite.Add("TFunction: stores state inline, copies, moves, resets; TFunctionRef calls without owning", [](TestContext& InContext)
		{
						struct Probe
						{
							int* Alive;
							explicit Probe(int* const InAlive) : Alive(InAlive) { ++*Alive; }
							Probe(const Probe& InOther) : Alive(InOther.Alive) { ++*Alive; }
							~Probe() { --*Alive; }
						};
						int AliveCount{ 0 };
						int Total{ 0 };
						{
							TFunction<void(int), UiCallbackInlineSize> Add = [&Total, Held = Probe(&AliveCount)](const int InValue) { Total += InValue; };
							InContext.Expect(static_cast<bool>(Add) && AliveCount == 1, "a lambda is stored once");
							const TFunction<void(int), UiCallbackInlineSize> Copied{ Add };
							InContext.Expect(AliveCount == 2, "a copy holds its own state");
							Add(3);
							Copied(4);
							InContext.ExpectEqual(Total, 7, "both calls reach the captured counter");
							TFunction<void(int), UiCallbackInlineSize> Moved{ std::move(Add) };
							InContext.Expect(!Add && AliveCount == 2, "a moved-from function is empty and nothing leaks");
							Moved = nullptr;
							InContext.Expect(!Moved && AliveCount == 1, "reset destroys the stored state");
						}
						InContext.ExpectEqual(AliveCount, 0, "destroying the functions destroys every capture");

						TFunction<int(int, int)> Sum = [](const int InA, const int InB) { return InA + InB; };
						InContext.ExpectEqual(Sum(2, 3), 5, "returns the result");
						TFunction<int()> Empty;
						InContext.Expect(Empty == nullptr && !Empty.IsBound(), "default is empty");

						const auto Apply = [](const TFunctionRef<int(int)> InFunction) { return InFunction(10); };
						InContext.ExpectEqual(Apply([](const int InValue) { return InValue + 5; }), 15, "a reference calls a temporary lambda"); });

	InSuite.Add("TStoredString: one id per text, equal ids compare equal, Find never adds, empty is id 0", [](TestContext& InContext)
		{
						const FTransientString First("stored.test.alpha");
						const FTransientString Again(std::string("stored.test.") + "alpha");
						const FTransientString Other("stored.test.beta");
						InContext.Expect(First == Again && First.GetId() == Again.GetId(), "the same text gives the same id");
						InContext.Expect(First != Other, "different texts differ");
						InContext.Expect(First.View() == "stored.test.alpha" && First == std::string_view("stored.test.alpha"), "the text comes back");
						InContext.Expect(FTransientString::Find("stored.test.never_added").IsEmpty(), "Find of an unknown text is empty and adds nothing");
						InContext.Expect(FTransientString::Find("stored.test.never_added").IsEmpty() && FTransientString().View().empty(), "still unknown, the default is empty");
						InContext.Expect(FTransientString::Find("stored.test.beta") == Other, "Find returns a known text");
						static_assert(sizeof(FTransientString) == 8, "a stored string is a 8-byte id"); });

	InSuite.Add("TStoredString: flushing transient strings keeps persistent ones and forgets transient texts", [](TestContext& InContext)
		{
						const FPersistentString Kept("stored.flush.persistent");
						const FTransientString Dropped("stored.flush.transient");
						InContext.Expect(Kept == FPersistentString("stored.flush.persistent"), "a persistent text is interned once");

						FTransientString::ClearTransientStrings();

						InContext.Expect(Kept.View() == "stored.flush.persistent", "the persistent text survives a flush");
						InContext.Expect(FTransientString::Find("stored.flush.transient").IsEmpty(), "a flushed transient text is unknown again");
						InContext.Expect(Dropped.View() != "stored.flush.transient", "a handle kept across a flush no longer reads its old text");

						const FTransientString Fresh("stored.flush.fresh");
						InContext.Expect(Fresh.View() == "stored.flush.fresh", "a new transient text is stored after a flush"); });

	InSuite.Add("TStoredString: statistics count each text once and the flush empties only the transient pool", [](TestContext& InContext)
		{
						const size_t PersistentBefore{ FPersistentString::GetStringCount() };
						const size_t BytesBefore{ FPersistentString::GetStringBytes() };
						const FPersistentString First("stored.stats.persistent");
						const FPersistentString Again("stored.stats.persistent");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 1, "a repeated text adds one entry");
						InContext.ExpectEqual(FPersistentString::GetStringBytes(), BytesBefore + First.View().size(), "bytes grow by the text length once");
						InContext.Expect(Again == First, "duplicates share an id");

						const FTransientString Temp("stored.stats.transient");
						InContext.Expect(FTransientString::GetStringCount() >= 1 && FTransientString::GetStringBytes() >= Temp.View().size(), "the transient pool counts its own texts");
						const size_t PersistentMid{ FPersistentString::GetStringCount() };
						FTransientString::ClearTransientStrings();
						InContext.ExpectEqual(FTransientString::GetStringCount(), static_cast<size_t>(0), "a flush empties the transient pool");
						InContext.ExpectEqual(FTransientString::GetStringBytes(), static_cast<size_t>(0), "a flush frees the transient bytes");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentMid, "a flush leaves the persistent pool alone"); });

	InSuite.Add("TStoredString: loading the enemy catalog and a level interns each id once", [](TestContext& InContext)
		{
						const FPersistentString Probe("stored.stats.probe");
						const size_t Before{ FPersistentString::GetStringCount() };
						TArray<FPersistentString> Ids;
						for (int Round = 0; Round < 3; ++Round)
						{
							Ids.PushBack(FPersistentString{ "Basic" });
							Ids.PushBack(FPersistentString{ "stored.stats.probe" });
						}
						InContext.Expect(FPersistentString::GetStringCount() <= Before + 1, "repeated ids from data never grow the pool");
						InContext.Expect(Ids[0] == Ids[2] && Ids[1] == Probe, "equal texts compare as equal ids"); });

	InSuite.Add("Model GameObjectState: damage, healing and destruction stay engine independent", [](TestContext& InContext)
		{
						model::GameObject Object;
						const model::JsonValue Config{ model::JsonValue::Parse(R"({"health":5,"destroyable":true,"position":[32,64],"rotation":90,"scale":2.5})") };
						Object.Configure(Config.GetMembers());
						InContext.Expect(Object.GetScale().X == 2.5f && Object.GetScale().Y == 2.5f, "configuration sets the scale without any view");

						const model::JsonValue Fitted{ model::JsonValue::Parse(R"({"size_tiles":1.0})") };
						model::GameObject Wall;
						Wall.Configure(Fitted.GetMembers());
						InContext.Expect(Wall.GetDisplaySize(64.0f).X == 64.0f && Wall.ComputeFitScale({ 32.0f, 128.0f }, 64.0f).X == 2.0f && Wall.ComputeFitScale({ 32.0f, 128.0f }, 64.0f).Y == 0.5f, "a configured size in tiles fits any content to the square, without a view");
						InContext.ExpectEqual(Object.GetHealth(), 5, "configuration initializes health");
						InContext.Expect(Object.GetPosition().X == 32.0f && Object.GetPosition().Y == 64.0f && Object.GetRotation() == 90.0f, "configuration places the object without any view");
						InContext.Expect(Object.ApplyDamage(3, ETeam::Enemy) == model::GameObject::EDamageResult::Damaged, "non-lethal damage is applied");
						InContext.ExpectEqual(Object.GetHealth(), 2, "damage reduces health");
						InContext.Expect(Object.GetLastDamageSource() == ETeam::Enemy, "the model records the damage source");
						Object.Heal(2);
						InContext.ExpectEqual(Object.GetHealth(), 4, "healing restores health");
						InContext.Expect(Object.ApplyDamage(10, ETeam::Player) == model::GameObject::EDamageResult::Killed, "lethal damage reports a kill");
						InContext.ExpectEqual(Object.GetLastOverkill(), 6, "the model records overkill");
						InContext.Expect(Object.BeginDestroy(), "destruction begins once");
						InContext.Expect(Object.ApplyDamage(1, ETeam::Enemy) == model::GameObject::EDamageResult::Ignored, "destroying objects reject damage"); });


	InSuite.Add("GameObjectState: position and rotation live in the model and mirror to the visual", [](TestContext& InContext)
		{
						struct TestVisual final : ports::IObjectVisual
						{
							void SetPosition(const model::Vec2f& InPosition) override { Position = InPosition; }
							model::Vec2f GetPosition() const override { return Position; }
							void SetRotation(const float InRotation) override { Rotation = InRotation; }
							float GetRotation() const override { return Rotation; }
model::Vec2f GetSize() const override { return {}; }
model::Vec2f GetScale() const override { return {}; }
bool HasParent() const override { return false; }
model::Vec2f GetScreenPoint(const model::Vec2f& InPoint) const override { return InPoint; }
void SetScale(float) override {}
void SetAnimationSpeed(std::string_view, float) override {}
void SetOpacity(float) override {}
void PlayEffect(std::string_view, const model::Vec2f&, const model::Vec2f&, const model::EffectStyle&) override {}
void PlayExplosion(const model::Vec2f&, bool) override {}
void PlayRepairPulse(const model::Vec2f&) override {}
void ApplyAttachment(const model::Attachment&, model::AttachmentSet::EChange) override {}
							void SetVisible(const bool) override {}
							bool IsRunning() const override { return false; }
							void RemoveFromParentLater() override {}
							void ScheduleUpdate(const TFunction<void(float)>&) override {}
							void UnscheduleUpdate() override {}
							void SetOnDetached(const TFunction<void()>&) override {}
							void Release() override {}

							model::Vec2f Position;
							float Rotation{ 0.0f };
						};
						struct TestState final : viewmodel::GameObjectState
						{
							bool Build() override { return true; }
							void Attach(ports::IObjectVisual& InVisual) { SetVisual(&InVisual); }
						};

						TestState State;
						State.SetPosition({ 3.0f, 4.0f });
						State.SetRotation(90.0f);
						InContext.ExpectEqual(State.GetModel().GetPosition().X, 3.0f, "the model stores the position without a visual");
						InContext.ExpectEqual(State.GetRotation(), 90.0f, "the model stores the rotation without a visual");

						TestVisual Visual;
						State.Attach(Visual);
						InContext.ExpectEqual(Visual.Position.Y, 4.0f, "attaching a visual pushes the model position");
						State.SetPosition({ 7.0f, 8.0f });
						InContext.ExpectEqual(Visual.Position.X, 7.0f, "moving the state moves the visual");
						InContext.ExpectEqual(State.GetPosition().Y, 8.0f, "the state reads the position from the model"); });

	InSuite.Add("GameObjectState: attachments, size and scale are model data that a visual receives", [](TestContext& InContext)
		{
						struct RecordingVisual final : ports::IObjectVisual
						{
							void SetPosition(const model::Vec2f&) override {}
							model::Vec2f GetPosition() const override { return {}; }
							void SetRotation(float) override {}
							float GetRotation() const override { return 0.0f; }
							model::Vec2f GetSize() const override { return model::Vec2f(32.0f, 16.0f); }
							model::Vec2f GetScale() const override { return Scale; }
							bool HasParent() const override { return false; }
							model::Vec2f GetScreenPoint(const model::Vec2f& InPoint) const override { return InPoint; }
							void SetScale(const float InScale) override { Scale = model::Vec2f(InScale, InScale); }
							void SetAnimationSpeed(std::string_view, float) override {}
							void SetOpacity(float) override {}
							void PlayEffect(std::string_view, const model::Vec2f&, const model::Vec2f&, const model::EffectStyle&) override {}
							void PlayExplosion(const model::Vec2f&, bool) override {}
							void PlayRepairPulse(const model::Vec2f&) override {}
							void ApplyAttachment(const model::Attachment& InAttachment, const model::AttachmentSet::EChange InChange) override
							{
								Applied.push_back(InAttachment.Id + std::string(InChange == model::AttachmentSet::EChange::Pulse ? ":pulse" : ":other"));
							}
							void SetVisible(bool) override {}
							bool IsRunning() const override { return false; }
							void RemoveFromParentLater() override {}
							void ScheduleUpdate(const TFunction<void(float)>&) override {}
							void UnscheduleUpdate() override {}
							void SetOnDetached(const TFunction<void()>&) override {}
							void Release() override {}

							model::Vec2f Scale{ model::Vec2f(1.5f, 1.5f) };
							std::vector<std::string> Applied;
						};
						struct TestState final : viewmodel::GameObjectState
						{
							bool Build() override { return true; }
							void Attach(ports::IObjectVisual& InVisual) { SetVisual(&InVisual); }
						};

						TestState State;
						State.GetAttachments().Add({ "shield", "shield", "center", "", "", true });
						InContext.Expect(State.GetAttachments().GetAll().size() == 1, "an attachment is stored without any visual");

						RecordingVisual Visual;
						State.Attach(Visual);
						InContext.Expect(!Visual.Applied.empty(), "attaching a visual replays the stored attachments");
						InContext.Expect(State.GetModel().GetSize().X == 32.0f && State.GetModel().GetSize().Y == 16.0f, "the model takes the size the visual reports");
						InContext.ExpectEqual(State.GetModel().GetScale().X, 1.5f, "the model takes the scale the visual reports");

						const size_t Before{ Visual.Applied.size() };
						State.GetAttachments().Pulse("shield");
						InContext.Expect(Visual.Applied.size() == Before + 1 && Visual.Applied.back() == "shield:pulse", "a pulse reaches the attached visual");

						State.SetVisualScale(3.0f);
						InContext.ExpectEqual(State.GetModel().GetScale().X, 3.0f, "scaling updates the model");
						InContext.ExpectEqual(Visual.Scale.X, 3.0f, "scaling reaches the visual"); });

	InSuite.Add("Model PhysicsObject: collision box comes from the configured size or the sprite", [](TestContext& InContext)
		{
						model::PhysicsObject Object;
						const model::RectF Box{ Object.GetCollisionRectAt(model::Vec2f(100.0f, 50.0f), model::Vec2f(40.0f, 20.0f), model::Vec2f(1.0f, 1.0f), 0.0f, EObjectType::Wall) };
						InContext.ExpectEqual(Box.Origin.X, 80.0f, "box origin x is correct");
						InContext.ExpectEqual(Box.Origin.Y, 40.0f, "box origin y is correct");
						InContext.ExpectEqual(Box.Size.X, 40.0f, "box size x is correct");
						InContext.ExpectEqual(Box.Size.Y, 20.0f, "box size y is correct");

						const model::RectF BoxScaled{ Object.GetCollisionRectAt(model::Vec2f(100.0f, 50.0f), model::Vec2f(40.0f, 20.0f), model::Vec2f(2.0f, 1.0f), 0.0f, EObjectType::Wall) };
						InContext.ExpectEqual(BoxScaled.Size.X, 80.0f, "box scaled size x is correct");

						Object.SetConfiguredSize(model::Vec2f(16.0f, 16.0f));
						const model::RectF BoxFromConfig{ Object.GetCollisionRectAt(model::Vec2f(100.0f, 50.0f), model::Vec2f(40.0f, 20.0f), model::Vec2f(2.0f, 1.0f), 0.0f, EObjectType::Wall) };
						InContext.ExpectEqual(BoxFromConfig.Size.X, 16.0f, "box configured size x is correct");
						InContext.ExpectEqual(BoxFromConfig.Size.Y, 16.0f, "box configured size y is correct"); });

	InSuite.Add("Model PhysicsObject: bounds, channels and body bookkeeping", [](TestContext& InContext)
		{
						model::PhysicsObject Object;
						InContext.Expect(!Object.HasBounds(), "no bounds initially");
						InContext.Expect(Object.IsInsideBounds(model::RectF(1000.0f, 1000.0f, 5.0f, 5.0f)), "outside bounds are accepted when none set");

						Object.SetBounds(model::RectF(0.0f, 0.0f, 100.0f, 100.0f));
						InContext.Expect(Object.HasBounds(), "has bounds after setting");
						InContext.Expect(Object.IsInsideBounds(model::RectF(10.0f, 10.0f, 20.0f, 20.0f)), "rect inside bounds is accepted");
						InContext.Expect(!Object.IsInsideBounds(model::RectF(90.0f, 90.0f, 20.0f, 20.0f)), "rect outside bounds is rejected");

						InContext.Expect(model::PhysicsObject::GetCollisionChannel(EObjectType::Bullet, false) == model::CollisionChannel::Projectile, "bullet channel is projectile");
						InContext.Expect(model::PhysicsObject::GetCollisionChannel(EObjectType::Wall, true) == model::CollisionChannel::WorldDynamic, "passable wall channel is dynamic");
						InContext.Expect(model::PhysicsObject::GetCollisionChannel(EObjectType::Wall, false) == model::CollisionChannel::Pawn, "impassable wall channel is pawn");

						InContext.Expect(!Object.HasBody(), "no body initially");
						InContext.Expect(!Object.NeedsBodyRebuild(model::RectF(0.0f, 0.0f, 10.0f, 10.0f)), "needs rebuild false for no body");

						Object.SetBody(model::BodyId{ 7 }, model::Vec2f(10.0f, 10.0f));
						InContext.Expect(Object.HasBody(), "has body after setting");
						InContext.ExpectEqual(Object.GetBodyId().Value, 7u, "body id is correct");
						InContext.Expect(!Object.NeedsBodyRebuild(model::RectF(0.0f, 0.0f, 10.0f, 10.0f)), "needs rebuild false for same size");
						InContext.Expect(Object.NeedsBodyRebuild(model::RectF(0.0f, 0.0f, 12.0f, 10.0f)), "needs rebuild true for different size");

						Object.ResetBody();
						InContext.Expect(!Object.HasBody(), "no body after reset"); });


	InSuite.Add("TUniquePtr: owns one object, moves, converts to a base and frees once", [](TestContext& InContext)
		{
						struct Base
						{
							explicit Base(int* const InDestroyed) : Destroyed(InDestroyed) {}
							virtual ~Base() { ++*Destroyed; }
							int* Destroyed;
						};
						struct Derived : Base
						{
							using Base::Base;
						};
						int Destroyed{ 0 };
						{
							TUniquePtr<Derived> Child{ MakeUnique<Derived>(&Destroyed) };
							InContext.Expect(Child && Child.Get() != nullptr, "a made pointer owns an object");
							TUniquePtr<Base> Parent{ std::move(Child) };
							InContext.Expect(!Child && Parent && Destroyed == 0, "a move to a base hands the object over");
							TUniquePtr<Base> Other;
							Other = std::move(Parent);
							InContext.Expect(!Parent && Other && Destroyed == 0, "a move assignment hands the object over");
							Other.Reset();
							InContext.Expect(Destroyed == 1 && !Other, "Reset frees the object");
							TUniquePtr<Base> Released{ MakeUnique<Base>(&Destroyed) };
							Base* const Raw = Released.Release();
							InContext.Expect(!Released && Destroyed == 1, "Release gives the object up without freeing it");
							delete Raw;
						}
						InContext.Expect(Destroyed == 2, "every object was freed exactly once"); });

	InSuite.Add("TSharedValue: copies of a handle share one value until the last one goes", [](TestContext& InContext)
		{
						struct Counted
						{
							explicit Counted(int* const InDestroyed) : Destroyed(InDestroyed) {}
							~Counted() { ++*Destroyed; }
							int* Destroyed;
							int Value{ 0 };
						};
						int Destroyed{ 0 };
						{
							TSharedHandle<Counted> First{ MakeSharedValue<Counted>(&Destroyed) };
							First->Get().Value = 7;
							{
								const TSharedHandle<Counted> Second{ First };
								InContext.Expect(Second->Get().Value == 7 && Second->GetRefCount() == 2, "a copy sees the same value");
							}
							InContext.Expect(First->GetRefCount() == 1 && Destroyed == 0, "the value outlives a copy");
						}
						InContext.Expect(Destroyed == 1, "the last handle frees it once"); });

	InSuite.Add("AllocationCounter: counts heap allocations and frees (Debug and Test builds)", [](TestContext& InContext)
		{
						if (!AllocationCounter::IsEnabled())
						{
							InContext.Expect(AllocationCounter::Capture().Allocations == 0, "a disabled counter reports zeros");
							return;
						}
						const AllocationCounter::Snapshot Before{ AllocationCounter::Capture() };
						void* const Block = ::operator new(sizeof(int) * 256);
						const AllocationCounter::Snapshot During{ AllocationCounter::Capture() };
						InContext.Expect(During.Allocations > Before.Allocations, "an allocation is counted");
						InContext.Expect(During.AllocatedBytes >= Before.AllocatedBytes + sizeof(int) * 256, "its size is counted");
						InContext.Expect(During.LiveBytes >= Before.LiveBytes + static_cast<std::int64_t>(sizeof(int) * 256), "the live bytes grow");
						::operator delete(Block);
						InContext.Expect(AllocationCounter::Capture().Frees > During.Frees, "a free is counted");
						InContext.Expect(AllocationCounter::GetPeakStackBytes() > 0, "the stack depth is known"); });

	InSuite.Add("TRingBuffer: FIFO order, refuses pushes when full, wraps around", [](TestContext& InContext)
		{
						TRingBuffer<int, 3> Queue;
						InContext.Expect(Queue.Push(1) && Queue.Push(2) && Queue.Push(3), "three values fit");
						InContext.Expect(!Queue.Push(4) && Queue.IsFull(), "a full buffer refuses a push");
						int Value{ 0 };
						InContext.Expect(Queue.Pop(Value) && Value == 1, "the oldest value comes out first");
						InContext.Expect(Queue.Push(4), "a freed slot is reused");
						InContext.Expect(Queue.Pop(Value) && Value == 2, "order is kept across the wrap");
						Queue.Pop(Value);
						Queue.Pop(Value);
						InContext.Expect(!Queue.Pop(Value) && Queue.IsEmpty(), "an empty buffer refuses a pop"); });

	InSuite.Add("TObjectPool: acquires until empty, releases and reuses slots", [](TestContext& InContext)
		{
						TObjectPool<int> Pool(2);
						int* const First = Pool.Acquire();
						int* const Second = Pool.Acquire();
						InContext.Expect(First != nullptr && Second != nullptr && First != Second, "two distinct slots are handed out");
						InContext.Expect(Pool.Acquire() == nullptr, "an exhausted pool returns nullptr");
						InContext.Expect(Pool.Release(First) && Pool.FreeCount() == 1, "a released slot becomes free");
						InContext.Expect(Pool.Acquire() == First, "the released slot is reused");
						int Outside{ 0 };
						InContext.Expect(!Pool.Release(&Outside), "an object from outside the pool is refused"); });

	InSuite.Add("TSlotMap: handles resolve until removed, stale handles are rejected after slot reuse", [](TestContext& InContext)
		{
						TSlotMap<int> Map;
						const TEntityHandle Ship{ Map.Add(11) };
						InContext.Expect(Map.Find(Ship) != nullptr && *Map.Find(Ship) == 11, "a new handle reads its value");
						InContext.Expect(Map.Remove(Ship) && Map.Find(Ship) == nullptr, "a removed handle no longer resolves");
						const TEntityHandle Reused{ Map.Add(22) };
						InContext.Expect(Reused.Index == Ship.Index && Reused.Generation != Ship.Generation, "the slot is reused with a new generation");
						InContext.Expect(Map.Find(Ship) == nullptr && *Map.Find(Reused) == 22, "the stale handle does not reach the new item");
						InContext.Expect(!TEntityHandle{}.IsValid() && Map.Size() == 1, "a default handle is invalid"); });

	InSuite.Add("TArray: insert, erase, swap-remove and pop keep the remaining order", [](TestContext& InContext)
		{
						TArray<int> Items(std::pmr::get_default_resource());
						Items.PushBack(1);
						Items.PushBack(3);
						Items.Insert(Items.begin() + 1, 2);
						InContext.Expect(Items.Size() == 3 && Items[1] == 2 && Items.Front() == 1 && Items.Back() == 3, "insert keeps order");
						Items.RemoveAt(0);
						InContext.Expect(Items[0] == 2 && Items.Size() == 2, "RemoveAt shifts the rest");
						Items.PushBack(4);
						Items.RemoveAtSwap(0);
						InContext.Expect(Items[0] == 4 && Items.Size() == 2, "RemoveAtSwap fills the hole with the last item");
						Items.PopBack();
						InContext.Expect(Items.Size() == 1 && !Items.IsEmpty(), "PopBack removes the last item");
						Items.Clear();
						InContext.Expect(Items.IsEmpty(), "Clear empties it"); });

	InSuite.Add("TSmallArray: stays inline up to its capacity, spills past it, copies and moves keep values", [](TestContext& InContext)
		{
						TSmallArray<int, 2> Small;
						Small.PushBack(1);
						Small.PushBack(2);
						InContext.Expect(Small.IsInline() && Small.Size() == 2, "two values fit inline");
						Small.PushBack(3);
						InContext.Expect(!Small.IsInline() && Small.Size() == 3 && Small[2] == 3, "a third value spills to the arena");
						const TSmallArray<int, 2> Copied{ Small };
						InContext.Expect(Copied.Size() == 3 && Copied[0] == 1 && Copied[2] == 3, "a copy keeps every value");
						TSmallArray<int, 2> Moved{ std::move(Small) };
						InContext.Expect(Moved.Size() == 3 && Moved[1] == 2, "a move keeps every value");
						Moved.Clear();
						InContext.Expect(Moved.IsEmpty(), "Clear empties a spilled array"); });

	InSuite.Add("Log: lines reach the installed sink with their level and formatted text", [](TestContext& InContext)
		{
						struct CaptureSink : ports::ILogSink
						{
							model::ELogLevel Level{ model::ELogLevel::Info };
							std::string Text;
							void Write(const model::ELogLevel InLevel, const std::string_view InText) override
							{
								Level = InLevel;
								Text = std::string(InText);
							}
						};
						CaptureSink Sink;
						model::Log::SetSink(&Sink);
						model::Log::Error("bad %s %d", "id", 7);
						model::Log::SetSink(nullptr);
						model::Log::Warn("dropped without a sink");
						InContext.ExpectEqual(Sink.Text, std::string("bad id 7"), "formatted text");
						InContext.Expect(Sink.Level == model::ELogLevel::Error, "level"); });

	InSuite.Add("TSet: insert once, contains, remove, iterates in key order", [](TestContext& InContext)
		{
						TSet<int> Numbers;
						InContext.Expect(Numbers.Insert(5) && Numbers.Insert(2) && Numbers.Insert(9), "new keys are added");
						InContext.Expect(!Numbers.Insert(5), "a duplicate is rejected");
						InContext.Expect(Numbers.Size() == 3 && Numbers.Contains(2) && !Numbers.Contains(3), "size and lookup");
						std::string Order;
						for (const int Number : Numbers)
						{
							Order += std::to_string(Number);
						}
						InContext.Expect(Order == "259", "iterates in key order");
						InContext.Expect(Numbers.Remove(5) && !Numbers.Remove(5) && Numbers.Size() == 2, "remove reports whether the key was there");
						TSet<int> Same{ 2, 9 };
						InContext.Expect(Numbers == Same && Numbers != TSet<int>{ 2 }, "sets compare by content");
						TSet<FPersistentString> Names;
						Names.Insert("armor");
						InContext.Expect(Names.Contains("armor") && !Names.Contains("never_interned_name_xyz"), "a string lookup never interns the name");
						Numbers.Clear();
						InContext.Expect(Numbers.IsEmpty(), "clear"); });
	InSuite.Add("TMap: insert or assign, find, remove, iterates in key order", [](TestContext& InContext)
		{
						TMap<int, int> Scores;
						Scores.InsertOrAssign(3, 30);
						Scores.InsertOrAssign(1, 10);
						Scores.InsertOrAssign(3, 33);
						InContext.Expect(Scores.Size() == 2 && *Scores.Find(3) == 33, "assign replaces the value of an existing key");
						InContext.Expect(Scores.Contains(1) && Scores.Find(7) == nullptr, "a missing key is not found");
						TArray<int> Keys;
						for (const auto& Entry : Scores)
						{
							Keys.PushBack(Entry.Key);
						}
						InContext.Expect(Keys == TArray<int>({ 1, 3 }), "keys come out sorted");
						InContext.Expect(Scores.Remove(1) && !Scores.Remove(1) && !Scores.Contains(1), "remove works once");
						Scores.Clear();
						InContext.Expect(Scores.IsEmpty(), "Clear empties the map"); });

	InSuite.Add("TEnumArray: indexes by enum, Fill sets every slot", [](TestContext& InContext)
		{
						enum class TestSlot : std::uint8_t { First, Second, Third, Count };
						TEnumArray<TestSlot, int> Slots(5);
						Slots[TestSlot::Second] = 9;
						InContext.Expect(Slots[TestSlot::First] == 5 && Slots[TestSlot::Second] == 9, "the default fills every slot, writes stay local");
						Slots.Fill(1);
						InContext.Expect(Slots[TestSlot::Third] == 1 && decltype(Slots)::Size == 3, "Fill sets every slot"); });

	InSuite.Add("TEnumFlags: set, clear, toggle, has, has any, has all", [](TestContext& InContext)
		{
						enum class TestFlag : std::uint8_t { Left = 1, Right = 2, Bottom = 4 };
						TEnumFlags<TestFlag> Flags;
						InContext.Expect(Flags.IsEmpty(), "a new set is empty");
						Flags.Set(TestFlag::Left);
						Flags.Set(TestFlag::Bottom);
						InContext.Expect(Flags.Has(TestFlag::Left) && !Flags.Has(TestFlag::Right), "set flags are reported");
						InContext.Expect(Flags.HasAll(TEnumFlags<TestFlag>(TestFlag::Left) | TEnumFlags<TestFlag>(TestFlag::Bottom)), "HasAll needs every flag");
						InContext.Expect(Flags.HasAny(TEnumFlags<TestFlag>(TestFlag::Right) | TEnumFlags<TestFlag>(TestFlag::Bottom)), "HasAny needs one flag");
						Flags.Clear(TestFlag::Left);
						Flags.Toggle(TestFlag::Right);
						InContext.Expect(!Flags.Has(TestFlag::Left) && Flags.Has(TestFlag::Right), "Clear and Toggle change one flag");
						Flags.ClearAll();
						InContext.Expect(!Flags && Flags.GetRaw() == 0, "ClearAll empties the set"); });

	InSuite.Add("TObserved: listeners run only on change, unsubscribed ones stop, immediate notify on subscribe", [](TestContext& InContext)
		{
						TObserved<int> Health(10);
						int Calls{ 0 };
						int LastSeen{ -1 };
						const TObserved<int>::ListenerId Id = Health.Subscribe([&Calls, &LastSeen](const int InNew) { ++Calls; LastSeen = InNew; });
						Health.Set(7);
						InContext.Expect(Calls == 1 && LastSeen == 7, "a change notifies with the new value");
						Health.Set(7);
						InContext.Expect(Calls == 1, "setting the same value does not notify");
						Health.Unsubscribe(Id);
						Health = 3;
						InContext.Expect(Calls == 1 && Health.Get() == 3, "an unsubscribed listener is not called");
						int Immediate{ -1 };
						Health.Subscribe([&Immediate](const int InNew) { Immediate = InNew; }, true);
						InContext.Expect(Immediate == 3, "bNotifyImmediately calls the listener at once"); });

	InSuite.Add("TScopeGuard and TScopeExit: run at scope end, Dismiss and Release cancel, move keeps one run", [](TestContext& InContext)
		{
						int Guarded{ 0 };
						{
							auto Guard = MakeScopeGuard([&Guarded]() { ++Guarded; });
						}
						InContext.ExpectEqual(Guarded, 1, "a guard runs at scope end");
						{
							auto Guard = MakeScopeGuard([&Guarded]() { ++Guarded; });
							Guard.Dismiss();
						}
						InContext.ExpectEqual(Guarded, 1, "a dismissed guard does not run");
						{
							auto Guard = MakeScopeGuard([&Guarded]() { ++Guarded; });
							auto Moved{ std::move(Guard) };
						}
						InContext.ExpectEqual(Guarded, 2, "a moved guard runs exactly once");
						{
							auto Exit = MakeScopeExit([&Guarded]() { ++Guarded; });
							Exit.Release();
						}
						InContext.ExpectEqual(Guarded, 2, "a released scope exit does not run"); });

	InSuite.Add("TOverloaded: picks the lambda that matches the argument type", [](TestContext& InContext)
		{
						TOverloaded Visitor{
							[](const int) { return 1; },
							[](const double) { return 2; }
						};
						InContext.ExpectEqual(Visitor(4), 1, "an int uses the int lambda");
						InContext.ExpectEqual(Visitor(4.0), 2, "a double uses the double lambda"); });

	InSuite.Add("TStrongType: values compare, increment and report validity", [](TestContext& InContext)
		{
						struct TestIdTag {};
						using TestId = TStrongType<int, TestIdTag>;
						const TestId Empty;
						TestId Current(5);
						InContext.Expect(!Empty.IsValid() && static_cast<bool>(Current), "zero is invalid, others are valid");
						InContext.Expect(Current == TestId(5) && Current != Empty && Empty < Current, "equality and ordering use the value");
						++Current;
						InContext.Expect(Current == TestId(6) && Current++ == TestId(6) && Current == TestId(7), "pre and post increment"); });

	InSuite.Add("Scheduler: runs callbacks when due, in order, cancelled ones never, callbacks may schedule more", [](TestContext& InContext)
		{
						model::Scheduler Plan;
						TArray<int> Ran;
						Plan.At(2.0, [&Ran]() { Ran.PushBack(2); });
						Plan.At(1.0, [&Ran]() { Ran.PushBack(1); });
						const model::Scheduler::Handle Dropped = Plan.At(1.5, [&Ran]() { Ran.PushBack(99); });
						Plan.At(1.0, [&Ran]() { Ran.PushBack(11); });
						InContext.Expect(Plan.Cancel(Dropped) && !Plan.Cancel(Dropped), "a pending one is cancelled once");
						Plan.RunDue(0.5);
						InContext.Expect(Ran.IsEmpty(), "nothing is due yet");
						Plan.RunDue(1.0);
						InContext.Expect(Ran == TArray<int>({ 1, 11 }), "due ones run, same time in the order added");
						Plan.After(0.5f, [&Ran]() { Ran.PushBack(15); });
						Plan.RunDue(1.4);
						InContext.Expect(Ran.Size() == 2, "After counts from the last run time");
						Plan.RunDue(2.0);
						InContext.Expect(Ran == TArray<int>({ 1, 11, 15, 2 }) && Plan.GetPendingCount() == 0, "the rest ran"); });

	InSuite.Add("Scheduler: a budget stops after the callback that used it up, the rest run next tick", [](TestContext& InContext)
		{
						model::Scheduler Plan;
						int Ran{ 0 };
						for (int Index = 0; Index < 3; ++Index)
						{
							Plan.At(0.0, [&Ran]() { ++Ran; });
						}
						Plan.RunDue(1.0, std::chrono::microseconds(0));
						InContext.Expect(Ran == 1 && Plan.GetPendingCount() == 2, "a zero budget still runs one");
						Plan.Tick(0.0f, UnlimitedBudget);
						InContext.Expect(Ran == 3, "no budget runs the rest"); });

	InSuite.Add("TimerManager: After fires on real time, sliced jobs spread over updates and can be cancelled", [](TestContext& InContext)
		{
						model::TimerManager Timers;
						int Fired{ 0 };
						Timers.After(1.0f, [&Fired]() { ++Fired; });
						int Steps{ 0 };
						bool bDone{ false };
						// A zero budget still runs one step per update.
						Timers.RunSliced(std::chrono::microseconds(0), [&Steps]() { return ++Steps < 3; }, [&bDone]() { bDone = true; });
						const model::TimerManager::Handle Dropped = Timers.RunSliced(std::chrono::microseconds(0), []() { return true; });
						InContext.Expect(Timers.Cancel(Dropped) && !Timers.Cancel(Dropped), "a sliced job is cancelled once");
						Timers.Tick(500.0f, UnlimitedBudget);
						InContext.Expect(Steps == 1 && !bDone && Fired == 0, "one step per update with no budget");
						Timers.Tick(600.0f, UnlimitedBudget);
						Timers.Tick(100.0f, UnlimitedBudget);
						InContext.Expect(Steps == 3 && bDone && Fired == 1 && Timers.GetPendingCount() == 0, "the job finished, the timer fired, nothing is left");
						int Counted{ 0 };
						const bool bFinished = RunWithinBudget(std::chrono::seconds(10), [&Counted]() { return ++Counted < 1000; });
						InContext.Expect(bFinished && Counted == 1000, "a generous budget runs the work to the end"); });

	InSuite.Add("Timed callbacks: the same time cut into other steps, or with zero-length ticks between, fires them at the same moments", [](TestContext& InContext)
		{
						static constexpr float StepMs = 1000.0f / 60.0f;
						const auto Run = [](const int InStepsPerFrame, const bool bInZeroTicks)
							{
								model::Scheduler Plan;
								model::TimerManager Timers;
								model::SimulationClock Clock;
								TArray<int> PlanFiredAt;
								TArray<int> TimerFiredAt;
								int Step{ 0 };
								Plan.After(0.5f, [&]() { PlanFiredAt.PushBack(Step); });
								Timers.After(0.25f, [&]() { TimerFiredAt.PushBack(Step); });
								while (Step < 60)
								{
									for (int Index = 0; Index < InStepsPerFrame && Step < 60; ++Index)
									{
										++Step;
										Plan.Tick(StepMs, UnlimitedBudget);
										Timers.Tick(StepMs, UnlimitedBudget);
										Clock.Tick(StepMs, UnlimitedBudget);
									}
									if (bInZeroTicks)
									{
										Plan.Tick(0.0f, UnlimitedBudget);
										Timers.Tick(0.0f, UnlimitedBudget);
										Clock.Tick(0.0f, UnlimitedBudget);
									}
								}
								return std::make_tuple(PlanFiredAt, TimerFiredAt, Clock.GetGameplayTick());
							};
						const auto Single{ Run(1, false) };
						const auto Batched{ Run(4, true) };
						const auto Padded{ Run(1, true) };
						InContext.Expect(std::get<0>(Single) == std::get<0>(Batched) && std::get<0>(Single) == std::get<0>(Padded), "the scheduler fires on the same step");
						InContext.Expect(std::get<1>(Single) == std::get<1>(Batched) && std::get<1>(Single) == std::get<1>(Padded), "the timer fires on the same step");
						InContext.ExpectEqual(static_cast<int>(std::get<0>(Single).Size() + std::get<1>(Single).Size()), 2, "each fired once");
						InContext.ExpectEqual(static_cast<int>(std::get<2>(Single)), static_cast<int>(std::get<2>(Padded)), "zero-length ticks are not simulation steps"); });

	InSuite.Add("Countdown: ticks restart the interval, readiness runs 0 to 1", [](TestContext& InContext)
		{
						model::Countdown Timer;
						Timer.Configure(2.0f);
						InContext.ExpectNear(Timer.GetReadiness(), 0.0f, 0.001f, "just started");
						InContext.Expect(!Timer.Tick(1.0f), "half way");
						InContext.ExpectNear(Timer.GetReadiness(), 0.5f, 0.001f, "half ready");
						InContext.Expect(Timer.Tick(1.5f), "ran out");
						InContext.ExpectNear(Timer.GetRemaining(), 2.0f, 0.001f, "starts over"); });

	InSuite.Add("Minelayer: a mine is due every interval of driving, standing still pauses the count", [](TestContext& InContext)
		{
						model::DropTimer Timer;
						Timer.Configure(1.0f);
						InContext.Expect(!Timer.Update(0.6f, true), "not yet");
						InContext.Expect(!Timer.Update(5.0f, false), "standing still drops nothing");
						InContext.Expect(Timer.GetRemaining() > 0.39f && Timer.GetRemaining() < 0.41f, "and keeps the count");
						InContext.Expect(Timer.Update(0.5f, true), "due after a second of driving");
						InContext.Expect(Timer.GetReadiness() < 0.01f, "the next one starts over"); });


	InSuite.Add("Engineer: repairs the most hurt allies within reach, never the healthy or the far", [](TestContext& InContext)
		{
		const TArray<model::RepairCandidate> Candidates
		{
			{ 5, 5, 10.0f },	  // healthy
				{ 2, 6, 20.0f },  // a third left
				{ 1, 4, 500.0f }, // too far
				{ 3, 4, 30.0f },  // three quarters left
			{
				1, 2, 40.0f
			} // half left
			};
			const TArray<int> Two{ model::RepairPicker::Pick(Candidates, 100.0f, 2) };
			InContext.Expect(Two == TArray<int>({ 1, 4 }), "the two most hurt in reach, most hurt first");
			InContext.ExpectEqual(static_cast<int>(model::RepairPicker::Pick(Candidates, 100.0f, 10).Size()), 3, "all damaged ones in reach");
			InContext.Expect(model::RepairPicker::Pick(Candidates, 5.0f, 2).IsEmpty(), "nobody in reach"); });


	InSuite.Add("Shield: a shot against the facing hits the front, along it the back, across it the side", [](TestContext& InContext)
		{
						using model::ShotSide;
						using model::ShotSideClassifier;
						InContext.Expect(ShotSideClassifier::Classify({ 0.0f, 1.0f }, { 0.0f, -1.0f }) == ShotSide::Front, "facing up, a shot flying down hits the front");
						InContext.Expect(ShotSideClassifier::Classify({ 0.0f, 1.0f }, { 0.0f, 1.0f }) == ShotSide::Back, "facing up, a shot flying up hits the back");
						InContext.Expect(ShotSideClassifier::Classify({ 0.0f, 1.0f }, { 1.0f, 0.0f }) == ShotSide::Side, "a shot across hits the side");
						InContext.Expect(ShotSideClassifier::Classify({ 1.0f, 0.0f }, { -3.0f, 0.0f }) == ShotSide::Front, "facing right, a shot flying left hits the front");
						InContext.Expect(ShotSideClassifier::Classify({ 1.0f, 0.0f }, { 0.0f, 0.0f }) == ShotSide::Side, "no direction counts as the side"); });


	InSuite.Add("Ram: a charge ends in a stun, then a cooldown, then it is ready again", [](TestContext& InContext)
		{
						using Phase = model::ChargeState::Phase;
						model::ChargeState State;
						State.Configure(1.0f, 0.5f, 2.0f);
						InContext.Expect(State.Start() && State.IsCharging(), "charging");
						InContext.Expect(!State.Start(), "no second charge while charging");
						State.Update(0.4f);
						State.Hit();
						InContext.Expect(State.IsStunned(), "a hit ends the charge in a stun");
						InContext.Expect(State.Update(0.5f) && State.GetPhase() == Phase::Cooldown, "the stun wears off into the cooldown");
						InContext.Expect(State.GetReadiness() > 0.0f && State.GetReadiness() < 1.0f, "recharging");
						InContext.Expect(State.Update(2.0f) && State.GetPhase() == Phase::Ready, "ready after the cooldown");
						State.Start();
						State.Update(1.0f);
						InContext.Expect(State.IsStunned(), "a charge that runs out of time stuns too");
						State.Hit();
						InContext.Expect(State.IsStunned() && State.GetRemaining() > 0.49f, "a hit while stunned changes nothing"); });

	InSuite.Add("Tank hit: side from facing, shield on the front, rear scale, armor and invulnerability", [](TestContext& InContext)
		{
						const model::Vec2f Up{ 0.0f, 1.0f };
						const model::TankHitOutcome Front{ model::ResolveTankHit({ Up, { 0.0f, -1.0f }, 4, true, 0.5f, 1, false }) };
						InContext.Expect(Front.Side == model::ShotSide::Front && Front.bBlockedByShield, "a shield stops a frontal shot");
						const model::TankHitOutcome Bare{ model::ResolveTankHit({ Up, { 0.0f, -1.0f }, 4, false, 0.5f, 1, false }) };
						InContext.Expect(!Bare.bBlockedByShield && Bare.Armor.Damage == 3, "no shield: armor takes 1 off");
						const model::TankHitOutcome Back{ model::ResolveTankHit({ Up, { 0.0f, 1.0f }, 4, true, 1.5f, 0, false }) };
						InContext.Expect(Back.Side == model::ShotSide::Back && Back.ScaledDamage == 6 && Back.Armor.Damage == 6, "the rear takes the scale, the shield does not apply");
						const model::TankHitOutcome Side{ model::ResolveTankHit({ Up, { 1.0f, 0.0f }, 4, true, 1.5f, 0, false }) };
						InContext.Expect(Side.Side == model::ShotSide::Side && Side.Armor.Damage == 4, "a side hit is unscaled");
						const model::ArmorOutcome Thick{ model::ResolveArmor(2, 5, false) };
						InContext.Expect(Thick.Damage == 1 && Thick.bArmorAbsorbed, "armor never takes damage below 1");
						const model::ArmorOutcome Ghost{ model::ResolveArmor(3, 0, true) };
						InContext.Expect(Ghost.Damage == 0 && Ghost.bInvulnerable && Ghost.bArmorAbsorbed, "invulnerable takes nothing");
						InContext.Expect(model::ResolveArmor(0, 2, false).Damage == 0, "no damage stays none"); });

	InSuite.Add("Side hit tracker: stops the vehicle once the losses pass the share, then starts over", [](TestContext& InContext)
		{
						model::SideHitTracker Tracker;
						InContext.Expect(!Tracker.Add(3, 10, 0.5f), "3 of 10 is under half");
						InContext.Expect(!Tracker.Add(2, 10, 0.5f), "5 of 10 is not past half");
						InContext.Expect(Tracker.Add(1, 10, 0.5f) && Tracker.GetLost() == 0, "6 of 10 stops and resets");
						InContext.Expect(!Tracker.Add(-4, 0, 0.5f), "no maximum never stops");
						model::SideHitTracker Exact;
						InContext.Expect(!Exact.Add(5, 10, 0.5f) && Exact.GetLost() == 5, "a loss equal to the share does not stop"); });

	InSuite.Add("Tank hit: edge cases of zero damage, rounding and the armor boundary", [](TestContext& InContext)
		{
						const model::Vec2f Up{ 0.0f, 1.0f };
						const model::TankHitOutcome Zero{ model::ResolveTankHit({ Up, { 0.0f, -1.0f }, 0, true, 1.0f, 0, false }) };
						InContext.Expect(!Zero.bBlockedByShield && Zero.ScaledDamage == 0, "a shield does not block a shot with no damage");
						const model::TankHitOutcome Rounded{ model::ResolveTankHit({ Up, { 0.0f, 1.0f }, 1, false, 0.4f, 0, false }) };
						InContext.Expect(Rounded.ScaledDamage == 0 && Rounded.Armor.Damage == 0, "a rear scale that rounds to 0 does no damage");
						const model::TankHitOutcome Ghost{ model::ResolveTankHit({ Up, { 1.0f, 0.0f }, 3, false, 1.0f, 0, true }) };
						InContext.Expect(Ghost.Armor.bInvulnerable && Ghost.Armor.Damage == 0, "invulnerable reaches the outcome");
						const model::ArmorOutcome Equal{ model::ResolveArmor(3, 3, false) };
						InContext.Expect(Equal.Damage == 1 && Equal.bArmorAbsorbed, "armor equal to the damage still absorbs");
						InContext.Expect(!model::ResolveArmor(4, 3, false).bArmorAbsorbed, "armor under the damage does not absorb"); });

	InSuite.Add("Pickup lifetime: vanishes on time, blinks in the last seconds, a lifetime of 0 stays", [](TestContext& InContext)
		{
						model::PickupLifetime Forever;
						Forever.Configure(0.0f, 2.0f, 0.1f);
						InContext.Expect(Forever.Tick(100.0f) && Forever.IsVisible() && !Forever.IsLimited(), "no lifetime never vanishes");
						InContext.Expect(Forever.GetSecondsLeft() == model::PickupLifetime::NeverVanishes, "and shows no time left");
						model::PickupLifetime Life;
						Life.Configure(10.0f, 2.0f, 0.1f);
						InContext.Expect(Life.Tick(7.0f) && Life.IsVisible(), "steady before the blink time");
						InContext.Expect(Life.Tick(1.15f) && !Life.IsVisible(), "dark half of a blink");
						InContext.Expect(Life.Tick(0.1f) && Life.IsVisible(), "lit half of the next blink");
						InContext.Expect(std::abs(Life.GetSecondsLeft() - 1.75f) < 0.001f, "seconds left");
						InContext.Expect(!Life.Tick(2.0f), "ran out"); });

	InSuite.Add("Wave schedule: delay, spawning limited by max alive, wait until clear, next wave, done", [](TestContext& InContext)
		{
						model::WaveRule First;
						First.Delay = 1.0f;
						First.Interval = 0.5f;
						First.MaxAlive = 2;
						First.Entries.PushBack({ 'E', 3 });
						model::WaveRule Second;
						Second.Delay = 0.0f;
						Second.Interval = 0.5f;
						Second.MaxAlive = 5;
						Second.Entries.PushBack({ 'F', 1 });
						TArray<model::WaveRule> Rules;
						Rules.PushBack(First);
						Rules.PushBack(Second);
						model::WaveSchedule Schedule;
						Schedule.Configure(Rules);
						InContext.Expect(Schedule.GetWaveCount() == 2 && !Schedule.IsFinished(), "two waves, not finished");
						InContext.Expect(Schedule.Step(0.5f, 0).StartedWave == 0, "still waiting for the delay");
						const model::WaveSchedule::StepResult Started{ Schedule.Step(0.6f, 0) };
						InContext.Expect(Started.StartedWave == 1 && !Started.bSpawnDue, "wave 1 starts");
						int Alive{ 0 };
						InContext.Expect(Schedule.Step(0.0f, Alive).bSpawnDue, "the first enemy comes at once");
						InContext.Expect(Schedule.PeekSpawner() == 'E', "from the entry's spawner");
						Schedule.Commit();
						Schedule.Arrived(true, 'E');
						++Alive;
						InContext.Expect(!Schedule.Step(0.4f, Alive).bSpawnDue, "the interval has not passed");
						InContext.Expect(Schedule.Step(0.2f, Alive).bSpawnDue, "the interval passed");
						Schedule.Commit();
						Schedule.Arrived(true, 'E');
						++Alive;
						InContext.Expect(!Schedule.Step(1.0f, Alive).bSpawnDue, "two alive is the most");
						Alive = 1;
						InContext.Expect(Schedule.Step(0.0f, Alive).bSpawnDue, "one died, the last one is due");
						Schedule.Commit();
						Schedule.Arrived(false, 'E');
						InContext.Expect(Schedule.Step(0.6f, Alive).bSpawnDue, "a point taken meanwhile: it comes again");
						Schedule.Commit();
						Schedule.Arrived(true, 'E');
						Schedule.Step(0.0f, 2);
						InContext.Expect(Schedule.GetState() == model::WaveSchedule::EState::WaitClear && Schedule.IsFinished(), "all sent, waiting for the wave to be cleared");
						InContext.Expect(Schedule.Step(0.0f, 2).StartedWave == 0, "not before they are destroyed");
						Schedule.Step(0.0f, 0);
						InContext.Expect(Schedule.Step(0.0f, 0).StartedWave == 2, "wave 2 follows at once (no delay)");
						Schedule.Commit();
						Schedule.Arrived(true, 'F');
						Schedule.Step(0.0f, 1);
						Schedule.Step(0.0f, 0);
						InContext.Expect(Schedule.IsDone(), "no waves left");
						Schedule.AddReplacement('F');
						InContext.Expect(Schedule.GetState() == model::WaveSchedule::EState::Spawning, "a replacement wakes the schedule");
						model::WaveSchedule Empty;
						Empty.Configure({});
						InContext.Expect(Empty.IsDone() && !Empty.Step(1.0f, 0).bSpawnDue, "no waves means done"); });

	InSuite.Add("Wave schedule: skip drops one entry, a replacement is sent next, empty entries finish at once", [](TestContext& InContext)
		{
						model::WaveRule Rule;
						Rule.Delay = 0.0f;
						Rule.Interval = 0.0f;
						Rule.MaxAlive = 3;
						Rule.Entries.PushBack({ 'E', 1 });
						Rule.Entries.PushBack({ 'F', 0 });
						TArray<model::WaveRule> Rules;
						Rules.PushBack(Rule);
						model::WaveSchedule Schedule;
						Schedule.Configure(Rules);
						Schedule.Step(0.0f, 0);
						InContext.Expect(Schedule.Step(0.0f, 0).bSpawnDue && Schedule.PeekSpawner() == 'E', "a count of 0 queues nothing");
						Schedule.Skip();
						InContext.Expect(Schedule.GetPending() == 0, "skip is not an enemy on its way");
						Schedule.Step(0.0f, 0);
						InContext.Expect(Schedule.GetState() == model::WaveSchedule::EState::WaitClear, "nothing left to send");
						Schedule.AddReplacement('G');
						InContext.Expect(Schedule.Step(0.0f, 0).bSpawnDue && Schedule.PeekSpawner() == 'G', "the replacement is due next");
						Schedule.Commit();
						InContext.Expect(Schedule.GetPending() == 1, "committed enemy is pending"); });

	InSuite.Add("Shell flight: lifetime and range limits, 0 means no limit, reset clears everything", [](TestContext& InContext)
		{
						model::ShellFlight Flight;
						InContext.Expect(!Flight.AdvanceAge(100.0f) && !Flight.IsRangeReached(), "no limits by default");
						Flight.Reset();
						Flight.SetLifetime(1.0f);
						Flight.SetRange(100.0f);
						Flight.SetBouncesLeft(2);
						Flight.SetClashHealth(3);
						InContext.Expect(!Flight.AdvanceAge(0.5f) && Flight.AdvanceAge(0.5f), "the lifetime runs out at 1 s");
						Flight.AddTravel(60.0f);
						InContext.Expect(!Flight.IsRangeReached(), "60 of 100");
						Flight.AddTravel(40.0f);
						InContext.Expect(Flight.IsRangeReached(), "100 of 100");
						InContext.Expect(Flight.GetBouncesLeft() == 2 && Flight.GetClashHealth() == 3 && Flight.GetRange() == 100.0f, "values are kept");
						Flight.Reset();
						InContext.Expect(Flight.GetAge() == 0.0f && Flight.GetBouncesLeft() == 0 && Flight.GetClashHealth() == 1 && Flight.GetRange() == 0.0f && !Flight.AdvanceAge(100.0f), "reset clears the range and the lifetime too"); });

	InSuite.Add("Tank parts: ammo is spent, added and cut to the maximum, unlimited stock never runs out", [](TestContext& InContext)
		{
						model::TankComponents Components;
						Components.Ammo.Fill(10);
						InContext.Expect(Components.Ammo.GetCount() == 10 && Components.Ammo.CanFire(true), "filled");
						Components.Ammo.Spend(true);
						Components.Ammo.Spend(false);
						InContext.Expect(Components.Ammo.GetCount() == 9, "only a shot that uses ammo spends it");
						Components.Ammo.Add(5, 10);
						InContext.Expect(Components.Ammo.GetCount() == 10, "capped at the maximum");
						Components.Ammo.Clamp(4);
						InContext.Expect(Components.Ammo.GetCount() == 4, "a lower maximum cuts the stock");
						Components.Ammo.Set(-3, 4);
						InContext.Expect(Components.Ammo.GetCount() == 0 && !Components.Ammo.CanFire(true) && Components.Ammo.CanFire(false), "empty: only a shot without ammo is possible");
						Components.Ammo.SetUnlimited(true);
						Components.Ammo.Spend(true);
						InContext.Expect(Components.Ammo.CanFire(true) && Components.Ammo.GetCount() == 0, "unlimited never runs out"); });

	InSuite.Add("Tank parts: cover hides the tank until it shoots, tells the view once, and describes a cloak", [](TestContext& InContext)
		{
						model::TankComponents Components;
						InContext.Expect(!Components.Cover.IsConcealed() && Components.Cover.GetOpacity() == 1.0f, "no cover on bare ground");
						Components.Cover.SetGround(3.0f, 0.4f, 1.0f);
						InContext.Expect(Components.Cover.IsConcealed() && Components.Cover.GetOpacity() == 0.4f, "hidden in cover");
						InContext.Expect(Components.Cover.ConsumeChange() && !Components.Cover.ConsumeChange(), "the change is reported once");
						Components.Cover.OnShot();
						InContext.Expect(!Components.Cover.IsConcealed() && Components.Cover.GetOpacity() == 1.0f, "a shot reveals the tank");
						Components.Tick(0.6f);
						InContext.Expect(!Components.Cover.IsConcealed(), "still revealed");
						Components.Tick(0.6f);
						InContext.Expect(Components.Cover.IsConcealed() && Components.Cover.GetSightTiles() == 3.0f, "hidden again after the reveal time");
						model::AttachmentSet Set;
						Components.Describe(Set);
						const model::Attachment* const Cloak{ Set.Find("cloak") };
						InContext.Expect(Cloak && Cloak->bActive, "the cloak attachment is active while hidden"); });

	InSuite.Add("Tank parts: weapon rack reloads, overheats, fires bursts and queues a shot", [](TestContext& InContext)
		{
						model::TankComponents Components;
						model::WeaponRack& Rack{ Components.Weapons };
						Rack.Add({ 0, 0.0f, 0.3f, 3, 0.1f });
						Rack.Add({ 2, 2.0f, 0.3f, 1, 0.0f });
						InContext.Expect(Rack.GetCount() == 2 && !Rack.IsReloading(), "two guns, ready");
						Rack.OnFired(1.0f);
						InContext.Expect(Rack.IsReloading() && Rack.GetReloadRemaining() == 1.0f, "reloading after a shot");
						InContext.Expect(!Rack.IsBurstDue(0.05f, false, true), "the burst waits its interval");
						InContext.Expect(Rack.IsBurstDue(0.06f, false, true), "the second shell of the burst is due");
						Rack.BurstFired();
						InContext.Expect(!Rack.IsBurstDue(0.2f, true, true), "no burst while turning");
						InContext.Expect(Rack.IsBurstDue(0.0f, false, true), "due once the turn ends");
						Rack.BurstFired();
						InContext.Expect(!Rack.IsBurstDue(1.0f, false, true), "the burst is over");
						Components.Tick(1.5f);
						InContext.Expect(!Rack.IsReloading(), "the reload ran down");
						Rack.OnFired(1.0f);
						Rack.SelectNext();
						InContext.Expect(!Rack.IsBurstDue(1.0f, false, true), "switching guns drops the burst");
						InContext.Expect(Rack.GetActive() == 1 && !Rack.Select(5) && Rack.SelectNext() && Rack.GetActive() == 0, "select wraps and rejects a bad index");
						Rack.Select(1);
						Rack.OnFired(0.5f);
						Rack.OnFired(0.5f);
						InContext.Expect(Rack.GetReloadRemaining() == 2.0f, "an overheated gun waits its cool time");
						Rack.QueueShot();
						InContext.Expect(Rack.IsShotQueued() && Rack.TakeQueuedShot() && !Rack.TakeQueuedShot(), "a queued shot is taken once");
						Rack.Clear();
						InContext.Expect(Rack.GetCount() == 0 && Rack.GetReloadRemaining() == 0.0f, "cleared"); });

	InSuite.Add("Tank components: guns cool after the delay and the set cannot be copied", [](TestContext& InContext)
		{
						static_assert(!std::is_copy_constructible_v<model::TankComponents>, "the set holds raw pointers to its sibling members");
						model::TankComponents Components;
						Components.Weapons.Add({ 2, 1.0f, 0.5f, 1, 0.0f });
						Components.Weapons.OnFired(0.1f);
						Components.Tick(0.2f);
						Components.Weapons.OnFired(0.1f);
						InContext.Expect(Components.Weapons.GetReloadRemaining() == 1.0f, "two quick shots overheat it");
						Components.Tick(2.0f);
						Components.Weapons.OnFired(0.1f);
						Components.Tick(0.6f);
						Components.Weapons.OnFired(0.1f);
						InContext.Expect(Components.Weapons.GetReloadRemaining() == 0.1f, "a pause past the cool delay cooled it, so no overheat"); });
	InSuite.Add("Component set: ticks in order, ignores null and duplicates, collects attachments", [](TestContext& InContext)
		{
						struct Recorder final : model::IComponent
						{
							Recorder(std::string InId, std::string& InLog) : Id{ std::move(InId) }, Log{ InLog } {}
							std::string Id;
							std::string& Log;
							float Total{ 0.0f };
							void Tick(const float InDelta) override { Log += Id; Total += InDelta; }
							void Describe(model::AttachmentSet& OutAttachments) const override
							{
								model::Attachment Item;
								Item.Id = Id;
								Item.Kind = Id;
								OutAttachments.Add(Item);
							}
						};
						std::string Log;
						Recorder First{ "a", Log };
						Recorder Second{ "b", Log };
						model::ComponentSet Set;
						Set.Register(&First);
						Set.Register(&First);
						Set.Register(nullptr);
						Set.Register(&Second);
						InContext.Expect(Set.GetCount() == 2, "a duplicate and a null are ignored");
						Set.Tick(0.5f);
						Set.Tick(0.25f);
						InContext.Expect(Log == "abab" && First.Total == 0.75f, "every component is ticked each time, in registration order");
						model::AttachmentSet Attachments;
						Set.Describe(Attachments);
						InContext.Expect(Attachments.GetAll().size() == 2 && Attachments.GetAll()[0].Kind == "a" && Attachments.GetAll()[1].Kind == "b", "each component adds its attachment, in order"); });

	InSuite.Add("Tank components: difficulty scales keep their lower limits and the damage at least 1", [](TestContext& InContext)
		{
						model::TankComponents Components;
						InContext.Expect(Components.Difficulty.ScaleDamage(7) == 7 && Components.Difficulty.GetReloadScale() == 1.0f, "default scales change nothing");
						model::DifficultyDef Mode;
						Mode.EnemyDamage = 1.5f;
						Mode.ReloadTime = 0.0f;
						Mode.BulletSpeed = -2.0f;
						Mode.AbilityCooldown = 2.0f;
						Mode.bFriendlyFire = true;
						Mode.FriendlyFireShare = 0.5f;
						Mode.bBulletClash = true;
						Components.Difficulty.Apply(Mode);
						InContext.Expect(Components.Difficulty.ScaleDamage(3) == 5, "3 x 1.5 rounds to 5");
						InContext.Expect(Components.Difficulty.GetReloadScale() == 0.05f && Components.Difficulty.GetBulletSpeedScale() == 0.05f, "reload and shell speed never drop below 0.05");
						InContext.Expect(Components.Difficulty.GetCooldownScale() == 2.0f, "cool-down scale taken");
						InContext.Expect(Components.Difficulty.IsFriendlyFire() && Components.Difficulty.GetFriendlyFireShare() == 0.5f && Components.Difficulty.HasBulletClash(), "switches taken");
						Mode.EnemyDamage = 0.0f;
						Components.Difficulty.Apply(Mode);
						InContext.Expect(Components.Difficulty.ScaleDamage(9) == 1, "zero damage scale still hits for 1"); });

	InSuite.Add("Tank components: reward data and a split target without a name splits into none", [](TestContext& InContext)
		{
						model::TankComponents Components;
						Components.Rewards.Configure(250, 12, FPersistentString{}, FPersistentString{}, 3, 1.5f);
						InContext.Expect(Components.Rewards.GetScore() == 250 && Components.Rewards.GetCoins() == 12, "score and coins kept");
						InContext.Expect(Components.Rewards.GetSplitCount() == 0 && Components.Rewards.GetSplitSpacingTiles() == 1.5f, "no split target means no split count");
						const FPersistentString Target{ "small_tank" };
						Components.Rewards.Configure(1, 2, Target, Target, 3, 0.5f);
						InContext.Expect(Components.Rewards.GetSplitCount() == 3 && Components.Rewards.GetSplitInto() == Target && Components.Rewards.GetDropTable() == Target, "a named target keeps its count"); });

	InSuite.Add("Tank components: driver flags, the credited seat and phases through the set", [](TestContext& InContext)
		{
						model::TankComponents Components;
						InContext.Expect(!Components.Driver.IsFrozen() && !Components.Driver.IsAiSuspended() && !Components.Driver.IsLeftByPlayer() && Components.Driver.GetCreditedSeat() == -1, "a new tank is free and unseated");
						Components.Driver.SetSeat(2);
						InContext.Expect(Components.Driver.GetCreditedSeat() == 2, "its hits are credited to the seat");
						Components.Driver.SetLeftByPlayer(true);
						InContext.Expect(Components.Driver.GetCreditedSeat() == -1, "after the player left no seat is credited");
						Components.Driver.SetFrozen(true);
						Components.Driver.SetAiSuspended(true);
						InContext.Expect(Components.Driver.IsFrozen() && Components.Driver.IsAiSuspended(), "frozen and AI paused are separate flags");
						TArray<float> Thresholds;
						Thresholds.PushBack(0.5f);
						Thresholds.PushBack(0.2f);
						Components.Phases.Configure(Thresholds);
						const TArray<int> Started{ Components.Phases.Update(0.1f) };
						InContext.Expect(Started.Size() == 2 && Started[0] == 0 && Started[1] == 1 && Components.Phases.GetCurrentPhase() == 1, "one deep hit starts both phases, in order"); });

	InSuite.Add("Tank components: stats and buffs sit in the set and a buff changes the final stat", [](TestContext& InContext)
		{
						model::TankComponents Components;
						Components.Stats.SetBase(model::StatType::Damage, 10.0f);
						model::BuffDef Boost;
						Boost.Id = FPersistentString{ "boost" };
						Boost.Duration = 1.0f;
						model::StatModifier Modifier;
						Modifier.Stat = model::StatType::Damage;
						Modifier.Add = 5.0f;
						Boost.Modifiers.PushBack(Modifier);
						Components.Buffs.Add(Boost);
						Components.Stats.ApplyModifiers(Components.Buffs.CollectModifiers());
						InContext.Expect(Components.Stats.GetInt(model::StatType::Damage) == 15 && Components.Buffs.Has("boost"), "the buff adds to the base");
						InContext.Expect(Components.Buffs.Update(2.0f) && !Components.Buffs.Has("boost"), "the buff expires after its duration");
						Components.Stats.ApplyModifiers(Components.Buffs.CollectModifiers());
						InContext.Expect(Components.Stats.GetInt(model::StatType::Damage) == 10, "back to the base"); });

	InSuite.Add("Tank components: ability loadout scales cool-downs, improves by buff and finds locked ones", [](TestContext& InContext)
		{
						model::TankComponents Components;
						model::AbilityDef Shield;
						Shield.BuffId = FPersistentString{ "shield" };
						Shield.Cooldown = 10.0f;
						Shield.Button = FPersistentString{ "ability" };
						model::AbilityDef Speed;
						Speed.BuffId = FPersistentString{ "speed" };
						Speed.Cooldown = 4.0f;
						model::AbilityDef Hidden;
						Hidden.BuffId = FPersistentString{ "cloak" };
						Hidden.bLocked = true;
						Components.Loadout.Add(Shield);
						Components.Loadout.Add(Speed);
						Components.Loadout.AddLocked(Hidden);
						InContext.Expect(Components.Loadout.GetCount() == 2 && Components.Loadout.GetDef(0).Button.View() == "ability", "locked ones are not counted");
						InContext.Expect(Components.Loadout.GetScaled(1, 2.0f).Cooldown == 8.0f && Components.Loadout.GetDef(1).Cooldown == 4.0f, "the scaled copy leaves the stored definition alone");
						const TArray<int> Changed{ Components.Loadout.Improve("shield", 0.5f) };
						InContext.Expect(Changed.Size() == 1 && Changed[0] == 0 && Components.Loadout.GetDef(0).Cooldown == 5.0f, "an improvement changes only the abilities with that buff, for good");
						InContext.Expect(Components.Loadout.Improve("none", 0.5f).IsEmpty(), "an unknown buff changes nothing");
						InContext.Expect(Components.Loadout.FindLocked("cloak").Size() == 1 && Components.Loadout.FindLocked("shield").IsEmpty(), "only locked definitions are found");
						Components.Loadout.Clear();
						InContext.Expect(Components.Loadout.GetCount() == 0 && Components.Loadout.FindLocked("cloak").IsEmpty(), "cleared with the locked ones"); });

	InSuite.Add("Tank components: armor builds the hit input and keeps the side loss across configure", [](TestContext& InContext)
		{
						model::TankComponents Components;
						InContext.Expect(!Components.Armor.HasFrontalShield() && Components.Armor.GetRearDamageScale() == 1.0f, "no protection by default");
						Components.Armor.Configure(true, 2.0f);
						const model::TankHitInput Hit{ Components.Armor.MakeHit({ 1.0f, 0.0f }, { -1.0f, 0.0f }, 4, 1, false) };
						InContext.Expect(Hit.bFrontalShield && Hit.RearDamageScale == 2.0f && Hit.Damage == 4 && Hit.Armor == 1 && !Hit.bInvulnerable, "the input carries the protection and the arguments");
						InContext.Expect(model::ResolveTankHit(Hit).bBlockedByShield, "a shell from the front is stopped by the shield");
						InContext.Expect(!Components.Armor.AddSideLoss(2, 10, 0.5f) && Components.Armor.GetSideLoss() == 2, "below the share the loss only counts");
						Components.Armor.Configure(false, 1.0f);
						InContext.Expect(Components.Armor.GetSideLoss() == 2 && Components.Armor.AddSideLoss(4, 10, 0.5f) && Components.Armor.GetSideLoss() == 0, "configuring keeps the count; passing the share stops the tank and restarts it"); });

	InSuite.Add("Wreck health and health scale: overkill thins the wreck, the mode scales the maximum", [](TestContext& InContext)
		{
						InContext.Expect(model::ResolveWreckHealth(3, 0, 10, 1.0f) == 3, "no overkill leaves the full wreck");
						InContext.Expect(model::ResolveWreckHealth(4, 5, 10, 1.0f) == 2, "half the limit overshot leaves half");
						InContext.Expect(model::ResolveWreckHealth(3, 10, 10, 1.0f) == 1 && model::ResolveWreckHealth(3, 500, 10, 1.0f) == 1, "never below 1");
						InContext.Expect(model::ResolveWreckHealth(0, 0, 0, 0.0f) == 1, "degenerate settings still give 1");
						model::TankComponents Components;
						InContext.Expect(Components.Difficulty.ScaleHealth(7) == 7, "default scale keeps the maximum");
						model::DifficultyDef Mode;
						Mode.EnemyHealth = 1.5f;
						Components.Difficulty.Apply(Mode);
						InContext.Expect(Components.Difficulty.ScaleHealth(5) == 8, "5 x 1.5 rounds to 8"); });
}
} // namespace game::tests
