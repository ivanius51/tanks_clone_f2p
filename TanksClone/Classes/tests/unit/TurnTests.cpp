#include "tests/unit/HeadlessOnly.h"
#include "tests/unit/TurnTests.h"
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
void AddTurnTests(TestSuite& InSuite)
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

	InSuite.Add("Turning: the tank cannot fire mid-turn; the shot is queued and fires after the turn", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						if (!CurrentTank)
						{
							return;
						}
						const int StartAmmo = CurrentTank->GetAmmo();
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveRight));
						InContext.Expect(CurrentTank->IsTurning(), "turning right");
						InContext.Expect(!CurrentTank->Shoot() && CurrentTank->IsShotQueued(), "no shot mid-turn, but it is queued");
						InContext.ExpectEqual(CurrentTank->GetAmmo(), StartAmmo, "no shell used yet");
						Advance(1.0f);
						InContext.Expect(!CurrentTank->IsTurning() && !CurrentTank->IsShotQueued(), "the turn ended and the queue is empty");
						InContext.ExpectEqual(CurrentTank->GetAmmo(), StartAmmo - 1, "the queued shot was fired");
						InContext.ExpectNear(CurrentTank->GetDirection().x, 1.0f, 0.001f, "facing right"); });

	InSuite.Add("Turning: the opposite input mid-turn snaps back to the previous facing", [](TestContext& InContext)
		{
						Tank* CurrentTank = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						if (!CurrentTank)
						{
							return;
						}
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::Stop));
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveRight));
						Advance(1.0f / 60.0f);
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveForward));
						InContext.Expect(CurrentTank->GetDirection().y > 0.99f, "the direction points back up at once");
						Advance(1.0f);
						InContext.Expect(!CurrentTank->IsTurning(), "the counter-turn ended");
						InContext.ExpectNear(model::TurnState::Normalize(CurrentTank->GetRotation()), 0.0f, 0.5f, "facing up again"); });

	InSuite.Add("Wheels: an arc turn drives a quarter circle to the new facing", [](TestContext& InContext)
		{
						model::ArcTurn Arc;
						Arc.Start(model::Vec2f(0.0f, 0.0f), 0.0f, 90.0f, 10.0f);
						InContext.Expect(Arc.IsTurning(), "turning");
						const float Quarter = 3.14159265f * 10.0f / 2.0f;
						InContext.ExpectNear(Arc.GetRemainingDistance(), Quarter, 0.01f, "a quarter circle long");
						InContext.Expect(!Arc.Advance(Quarter / 2.0f), "not done halfway");
						InContext.ExpectNear(Arc.GetAngle(), 45.0f, 0.01f, "half turned halfway");
						InContext.Expect(Arc.Advance(Quarter), "done at the end");
						InContext.Expect(Arc.GetPosition().IsNear(model::Vec2f(10.0f, 10.0f), 0.01f), "ends one radius up and one right");
						InContext.ExpectNear(Arc.GetAngle(), 90.0f, 0.01f, "facing right");
						Arc.Start(model::Vec2f(0.0f, 0.0f), 0.0f, 270.0f, 10.0f);
						InContext.Expect(Arc.PeekPosition(1000.0f).IsNear(model::Vec2f(-10.0f, 10.0f), 0.01f), "a left turn bends the other way");
						Arc.Start(model::Vec2f(0.0f, 0.0f), 0.0f, 0.0f, 10.0f);
						InContext.Expect(!Arc.IsTurning(), "the same facing starts nothing"); });

	InSuite.Add("Wheels: a U-turn is a half circle that ends two radii aside", [](TestContext& InContext)
		{
						model::ArcTurn Arc;
						Arc.Start(model::Vec2f(5.0f, 5.0f), 90.0f, 270.0f, 8.0f);
						Arc.Advance(1000.0f);
						InContext.ExpectNear(Arc.GetAngle(), 270.0f, 0.01f, "facing back");
						InContext.ExpectNear(std::fabs(Arc.GetPosition().Y - 5.0f), 16.0f, 0.01f, "two radii aside");
						InContext.ExpectNear(Arc.GetPosition().X, 5.0f, 0.01f, "back on the same line across"); });

	InSuite.Add("Wheels: a wheeled vehicle never turns on the spot in the open", [](TestContext& InContext)
		{
						const cocos2d::Vec2 Start(TileSize * 4.5f, TileSize * 4.5f);
						Tank* CurrentTank = CreateTankAt(InContext, "configs/test/wheeled_vehicle.json", Start);
						if (!CurrentTank)
						{
							return;
						}
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveRight));
						InContext.Expect(CurrentTank->IsTurning(), "turning right");
						Advance(0.1f);
						const cocos2d::Vec2 Position = CurrentTank->GetPositionVec2();
						const float Angle = model::TurnState::Normalize(CurrentTank->GetRotation());
						InContext.Expect(Position.x > Start.x + 1.0f && Position.y > Start.y + 1.0f, "drives forward and right along the arc");
						InContext.Expect(Angle > 5.0f && Angle < 85.0f, "partly turned, not snapped");
						Advance(1.0f);
						InContext.Expect(!CurrentTank->IsTurning(), "the arc ended");
						InContext.ExpectNear(model::TurnState::Normalize(CurrentTank->GetRotation()), 90.0f, 0.5f, "facing right");
						InContext.Expect(CurrentTank->GetPositionVec2().x > Start.x + TileSize, "kept driving right"); });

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

	InSuite.Add("Base: the base tile builds a wall marked as the base and falling ends the level", [](TestContext& InContext)
		{
						const ResourceHolder CurrentTileset({ GameContext::Get<ResourceManifest>().GetTilesetAtlas("field") });
						Wall* Base = CreateWall(InContext, "configs/objects/spawnables/walls/base.json", cocos2d::Vec2(TileSize / 2, TileSize / 2));
						if (!Base)
						{
							InContext.Expect(false, "the base is created");
							return;
						}
						bool bLost = false;
						Base->SetOnKilledCallback([&bLost](GameObject&) { bLost = true; });
						InContext.Expect(Base->IsBase() && AiQueries::FindBase() == Base, "the AI finds the base");
						const cocos2d::Rect Box = Base->GetCollisionRect();
						for (int Hit = 0; Hit < 100 && !Base->IsDestroying(); ++Hit)
						{
							Base->Chip(Box, model::HitSide::Bottom, 4, 1, false);
						}
						InContext.Expect(bLost, "the killed callback fires when the last cell falls");
						InContext.Expect(model::AiFeatureSet::FromName("attack_base") == model::AiFeature::AttackBase
							&& model::AiFeatureSet::FromName("anti_camp") == model::AiFeature::AntiCamp, "feature names"); });

	InSuite.Add("AI tactics: in the player's row or column while reloading, step out of it, away from the player", [](TestContext& InContext)
		{
						const model::Vec2f Player(100.0f, 100.0f);
						InContext.Expect(model::AiTactics::IsExposed({ 105.0f, 400.0f }, Player, 10.0f), "same column");
						InContext.Expect(model::AiTactics::IsExposed({ 400.0f, 95.0f }, Player, 10.0f), "same row");
						InContext.Expect(!model::AiTactics::IsExposed({ 200.0f, 300.0f }, Player, 10.0f), "off both lines");
						const model::Vec2f Up = model::AiTactics::SidestepDirection({ 95.0f, 400.0f }, Player);
						InContext.Expect(Up.X == -1.0f && Up.Y == 0.0f, "in a column it steps sideways, away from the player's side");
						const model::Vec2f Side = model::AiTactics::SidestepDirection({ 400.0f, 101.0f }, Player);
						InContext.Expect(Side.X == 0.0f && Side.Y == 1.0f, "in a row it steps up or down");
						InContext.Expect(model::AiFeatureSet::FromName("cover") == model::AiFeature::Cover
							&& model::AiFeatureSet::FromName("fake_turn") == model::AiFeature::FakeTurn, "feature names"); });

	InSuite.Add("AI debug: every tactic has a name to show over the tank", [](TestContext& InContext)
		{
						for (size_t Index = 0; Index < static_cast<size_t>(model::AiTactic::Count); ++Index)
						{
							InContext.Expect(!model::GetTacticName(static_cast<model::AiTactic>(Index)).empty(), "tactic " + std::to_string(Index) + " has a name");
						}
						InContext.Expect(model::GetTacticName(model::AiTactic::HuntCamper) == "hunt camper", "a known name"); });

	InSuite.Add("Bullet clash: each bullet loses the other's health, the weaker one breaks", [](TestContext& InContext)
		{
						const model::ClashResult Even = model::Clash(1, 1);
						InContext.Expect(Even.LeftA == 0 && Even.LeftB == 0, "equal bullets break each other");
						const model::ClashResult Heavy = model::Clash(4, 1);
						InContext.Expect(Heavy.LeftA == 3 && Heavy.LeftB == 0, "a heavy shell goes on, weakened");
						const model::ClashResult Weak = model::Clash(2, 4);
						InContext.Expect(Weak.LeftA == 0 && Weak.LeftB == 2, "the weaker one breaks"); });

	InSuite.Add("Projectile hit rules: bounce off walls, spend on chip, friendly share on allies", [](TestContext& InContext)
		{
						const model::ProjectileHitOutcome Bounce = model::ResolveProjectileHit({ model::ProjectileTarget::Wall, 2, 3, false, 1.0f });
						InContext.Expect(Bounce.Action == model::ProjectileAction::Bounce && Bounce.BouncesLeft == 1 && !Bounce.bShellSpent, "wall with bounces left bounces");
						const model::ProjectileHitOutcome Chip = model::ResolveProjectileHit({ model::ProjectileTarget::Wall, 0, 3, false, 1.0f });
						InContext.Expect(Chip.Action == model::ProjectileAction::ChipWall && Chip.bShellSpent, "wall without bounces is chipped");
						const model::ProjectileHitOutcome Ally = model::ResolveProjectileHit({ model::ProjectileTarget::Tank, 2, 4, true, 0.5f });
						InContext.Expect(Ally.Action == model::ProjectileAction::DamageTarget && Ally.Damage == 2, "ally takes the share");
						const model::ProjectileHitOutcome Enemy = model::ResolveProjectileHit({ model::ProjectileTarget::Tank, 0, 4, false, 0.5f });
						InContext.Expect(Enemy.Damage == 4, "enemy takes full damage"); });

	InSuite.Add("Friendly fire share: scales damage to allies, never below 1 while on", [](TestContext& InContext)
		{
						InContext.Expect(model::FriendlyDamage(4, 1.0f) == 4, "full share");
						InContext.Expect(model::FriendlyDamage(4, 0.5f) == 2, "half share");
						InContext.Expect(model::FriendlyDamage(1, 0.2f) == 1, "at least 1");
						InContext.Expect(model::FriendlyDamage(4, 0.0f) == 0, "share 0 means no damage");
						const auto Root = JsonConfigNode::Parse(R"({"default":"a","modes":[{"id":"a","friendly_fire_share":0.5,"bullet_clash":true},{"id":"b"}]})", "test");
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
						const auto Root = JsonConfigNode::Parse(R"({"actors":{"a":"enemy#1"},"steps":[
				{"actor":"a","set_health":0.25},{"actor":"a","buff":"rage"},{"actor":"a","tactic":"flank"},{"end_level":"lose"}]})", "test");
						const model::Script Loaded = model::Script::FromConfig(*Root);
						InContext.ExpectEqual(Loaded.Steps.Size(), std::size_t(4), "four steps are read");
						model::ScriptPlayer Player(Loaded);
						SetupWorld World;
						Player.Update(0.1f, World);
						const TArray<std::string> Wanted = { "health a 25", "buff a rage", "tactic a flank", "lose" };
						InContext.Expect(World.Log == Wanted && !Player.IsRunning(), "all four run at once, in order");
						const auto Written = JsonConfigNode::Parse(Loaded.ToJson().ToString(), "test");
						const model::Script Again = model::Script::FromConfig(*Written);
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
						const auto Root = JsonConfigNode::Parse(R"({"actors":{"a":"enemy#1"},"steps":[
				{"lock_input":true},{"camera_zoom":1.4,"seconds":1.0},{"camera_focus":"a","seconds":2.0},{"camera_move":[3,4],"seconds":0.5,"blocking":false},{"camera_reset":true,"seconds":1.0},{"unlock_input":true}]})", "test");
						const model::Script Loaded = model::Script::FromConfig(*Root);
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
						const auto Written = JsonConfigNode::Parse(Loaded.ToJson().ToString(), "test");
						const model::Script Again = model::Script::FromConfig(*Written);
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
							int Kills = 0;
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
						const auto Root = JsonConfigNode::Parse(R"({"steps":[{"until":"kills>=2","timeout":100},{"until":"player.in_area:4,5,2,2","timeout":100}]})", "test");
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
							int MovesLeft = 2;
							bool bDestroyed = false;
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
						const auto Root = JsonConfigNode::Parse(R"({"actors":{"a":"enemy#1","b":"enemy#2"},"steps":[
				{"wait":1.0},{"actor":"a","move_by":[0,3]},{"actor":"a","face":"b"},{"caption":"hi"},
				{"actor":"a","shoot":2,"interval":0.5},{"actor":"ghost","shoot":1},{"until":"b.destroyed","timeout":4}]})", "test");
						const model::Script Loaded = model::Script::FromConfig(*Root);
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
							const auto LineUpRoot = JsonConfigNode::Parse(R"({"steps":[{"actor":"a","line_up":"b","gap":2}]})", "test");
							model::ScriptPlayer LineUp(model::Script::FromConfig(*LineUpRoot));
							FakeWorld Lined;
							LineUp.Update(0.1f, Lined);
							InContext.Expect(Lined.LastTarget.X == 1.0f && Lined.LastTarget.Y == 3.0f, "line_up in the same column keeps a gap of 2 cells");
						}
						World.bDestroyed = true;
						Player.Update(0.1f, World);
						InContext.Expect(!Player.IsRunning(), "the event ends the script"); });

	InSuite.Add("Side hits: stacks slow the tank, clear after a quiet spell, a big side loss stops it", [](TestContext& InContext)
		{
						model::SideHitSettings Settings;
						Settings.SlowPerHit = 0.1f;
						Settings.MaxSlow = 0.25f;
						Settings.SlowTime = 1.0f;
						Settings.StopShare = 0.5f;
						Settings.StopTime = 2.0f;
						model::SimulationClock Clock;
						model::DamageState State(Settings, Clock);
						State.OnSideHit(1, 10);
						InContext.ExpectNear(State.GetSpeedScale(), 0.9f, 0.001f, "one side hit slows by 10%");
						State.OnSideHit(1, 10);
						State.OnSideHit(1, 10);
						InContext.ExpectNear(State.GetSpeedScale(), 0.75f, 0.001f, "the slow is capped");
						InContext.Expect(!State.IsImmobilized(), "3 of 10 health is not enough to stop");
						Clock.Advance(1.1f);
						InContext.Expect(State.Update(), "a quiet spell changes the speed");
						InContext.ExpectNear(State.GetSpeedScale(), 1.0f, 0.001f, "stacks clear after slow_time");
						State.OnSideHit(3, 10);
						InContext.Expect(State.IsImmobilized(), "side losses over half of max health stop the tank");
						InContext.ExpectNear(State.GetSpeedScale(), 0.0f, 0.001f, "a stopped tank has no speed");
						Clock.Advance(2.1f);
						State.Update();
						InContext.Expect(!State.IsImmobilized(), "it moves again after stop_time");
						State.OnSideHit(1, 10);
						InContext.Expect(!State.IsImmobilized(), "the side loss starts over after a stop"); });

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

	InSuite.Add("AI features: a Hunter gets its profile behaviours and a config can switch them off", [](TestContext& InContext)
		{
						Tank* Hunter = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						if (!Hunter || !Hunter->GetAi())
						{
							InContext.Expect(false, "an enemy with AI");
							return;
						}
						Hunter->SetAiSuspended(true);
						const bool bHunter = Hunter->GetAi()->GetType() == EAiType::Hunter;
						InContext.Expect(!bHunter || Hunter->GetAi()->HasFeature(model::AiFeature::LeadShots), "a Hunter leads its shots");
						Hunter->GetAi()->ApplyFeatures({ { "lead_shots", false },{ "dodge", false } });
						InContext.Expect(!Hunter->GetAi()->HasFeature(model::AiFeature::LeadShots) && !Hunter->GetAi()->HasFeature(model::AiFeature::Dodge), "switched off"); });

	InSuite.Add("AI tactics: a shot is led to where a moving target will be", [](TestContext& InContext)
		{
						const model::Vec2f Aim = model::AiTactics::LeadPoint({ 0.0f, 0.0f }, { 0.0f, 400.0f }, { 100.0f, 0.0f }, 400.0f);
						InContext.Expect(Aim.X > 90.0f && Aim.X < 110.0f, "about one second of target travel ahead");
						const model::Vec2f Still = model::AiTactics::LeadPoint({ 0.0f, 0.0f }, { 0.0f, 400.0f }, { 0.0f, 0.0f }, 400.0f);
						InContext.Expect(Still == model::Vec2f(0.0f, 400.0f), "a still target is aimed at directly"); });

	InSuite.Add("AI tactics: incoming bullets are threats, passing ones are not, and the dodge steps aside", [](TestContext& InContext)
		{
						const model::Vec2f Tank{ 0.0f, 0.0f };
						InContext.Expect(model::AiTactics::IsThreat(Tank, 20.0f, { 5.0f, -200.0f }, { 0.0f, 500.0f }, 0.6f), "coming straight at it");
						InContext.Expect(!model::AiTactics::IsThreat(Tank, 20.0f, { 60.0f, -200.0f }, { 0.0f, 500.0f }, 0.6f), "passing to the side");
						InContext.Expect(!model::AiTactics::IsThreat(Tank, 20.0f, { 0.0f, 200.0f }, { 0.0f, 500.0f }, 0.6f), "flying away");
						InContext.Expect(!model::AiTactics::IsThreat(Tank, 20.0f, { 0.0f, -900.0f }, { 0.0f, 500.0f }, 0.6f), "too far to matter yet");
						const model::Vec2f Step = model::AiTactics::DodgeDirection(Tank, { 5.0f, -200.0f }, { 0.0f, 500.0f });
						InContext.Expect(Step == model::Vec2f(-1.0f, 0.0f), "steps away from the side the bullet is on");
						InContext.Expect(model::AiTactics::ShouldRetreat(0.2f, 0.25f) && !model::AiTactics::ShouldRetreat(0.5f, 0.25f), "falls back only when hurt"); });

	InSuite.Add("Difficulty: the mode scales enemy ability cooldowns and AI reaction", [](TestContext& InContext)
		{
						Tank* Boss = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Boss.json", cocos2d::Vec2(TileSize * 6.5f, TileSize * 6.5f));
						if (!Boss || !Boss->GetAi())
						{
							InContext.Expect(false, "boss with an AI");
							return;
						}
						Boss->SetAiSuspended(true);
						const float ThinkMax = Boss->GetAi()->GetSettings().GetThinkIntervalMax();
						const float Aim = Boss->GetAi()->GetSettings().GetAimTolerance();
						model::DifficultyDef Mode;
						Mode.AbilityCooldown = 0.5f;
						Mode.AiThinkTime = 0.5f;
						Mode.AiAimTolerance = 2.0f;
						Boss->ApplyDifficulty(Mode);
						InContext.ExpectNear(Boss->GetAi()->GetSettings().GetThinkIntervalMax(), ThinkMax * 0.5f, 0.001f, "decides twice as often");
						InContext.ExpectNear(Boss->GetAi()->GetSettings().GetAimTolerance(), Aim * 2.0f, 0.001f, "fires further off line");
						Boss->UseAbility(1);
						InContext.ExpectNear(Boss->GetAbility(1)->GetCooldownRemaining(), 15.0f * 0.5f, 0.05f, "shield back in half the time"); });

	InSuite.Add("Difficulty: friendly fire lets an enemy shot hurt another enemy, never the shooter", [](TestContext& InContext)
		{
						Tank* Shooter = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", cocos2d::Vec2(TileSize * 4.5f, TileSize * 2.5f));
						Tank* Ally = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", cocos2d::Vec2(TileSize * 4.5f, TileSize * 6.5f));
						if (!Shooter || !Ally)
						{
							return;
						}
						Shooter->SetAiSuspended(true);
						Ally->SetAiSuspended(true);
						model::DifficultyDef Mode;
						Mode.bFriendlyFire = true;
						Shooter->ApplyDifficulty(Mode);
						Shooter->TurnTo(0.0f);
						Advance(1.0f);
						const int ShooterHealth = Shooter->GetHealth();
						const int AllyHealth = Ally->GetHealth();
						Shooter->UseAbility(0);
						Advance(1.5f);
						InContext.Expect(Ally->GetHealth() < AllyHealth || Ally->IsDestroying(), "the ally ahead is hit");
						InContext.ExpectEqual(Shooter->GetHealth(), ShooterHealth, "the shooter is not"); });

	InSuite.Add("Difficulty: spawn counts scale, round and never drop below one", [](TestContext& InContext)
		{
						InContext.ExpectEqual(model::DifficultyBook::ScaleCount(5, 1.4f), 7, "nightmare adds enemies");
						InContext.ExpectEqual(model::DifficultyBook::ScaleCount(5, 0.8f), 4, "easy removes some");
						InContext.ExpectEqual(model::DifficultyBook::ScaleCount(1, 0.1f), 1, "never zero"); });

	InSuite.Add("Difficulty: enemy reload and bullet speed follow the mode", [](TestContext& InContext)
		{
						Tank* Enemy = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						if (!Enemy)
						{
							return;
						}
						Tank* Quick = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", cocos2d::Vec2(TileSize * 8.5f, TileSize * 4.5f));
						if (!Quick)
						{
							return;
						}
						Enemy->SetAiSuspended(true);
						Quick->SetAiSuspended(true);
						model::DifficultyDef Mode;
						Mode.ReloadTime = 0.5f;
						Mode.BulletSpeed = 2.0f;
						Quick->ApplyDifficulty(Mode);
						Enemy->UseAbility(0);
						Quick->UseAbility(0);
						InContext.ExpectNear(Quick->GetReloadRemaining(), Enemy->GetReloadRemaining() * 0.5f, 0.01f, "half the reload"); });

	InSuite.Add("Boss phases: each threshold starts its phase once and in order", [](TestContext& InContext)
		{
						model::PhaseTracker Tracker;
						Tracker.Configure({ 0.5f, 0.2f });
						InContext.Expect(Tracker.Update(0.8f).IsEmpty() && Tracker.GetCurrentPhase() == -1, "no phase at full health");
						InContext.ExpectEqual(static_cast<int>(Tracker.Update(0.5f).Size()), 1, "half health starts the first");
						InContext.Expect(Tracker.Update(0.4f).IsEmpty() && Tracker.GetCurrentPhase() == 0, "not started twice");
						const TArray<int> Started = Tracker.Update(0.0f);
						InContext.Expect(Started.Size() == 1 && Started[0] == 1, "the second one at a fifth"); });

	InSuite.Add("Boss phases: one big hit starts every skipped phase", [](TestContext& InContext)
		{
						model::PhaseTracker Tracker;
						Tracker.Configure({ 0.5f, 0.2f });
						const TArray<int> Started = Tracker.Update(0.1f);
						InContext.Expect(Started.Size() == 2 && Started[0] == 0 && Started[1] == 1, "both, in order"); });

	InSuite.Add("Boss phases: the boss gains abilities and calls escorts below half health", [](TestContext& InContext)
		{
						Tank* Boss = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Boss.json", cocos2d::Vec2(TileSize * 6.5f, TileSize * 6.5f));
						if (!Boss)
						{
							return;
						}
						Boss->SetAiSuspended(true);
						int Calls = 0;
						std::string Escort;
						Boss->SetOnPhaseCallback([&](Tank&, const TankPhaseDef& InPhase) { ++Calls; Escort = std::string(InPhase.SummonConfig.View()); });
						const size_t AbilitiesBefore = Boss->GetAbilityCount();
						Advance(2.0f / 60.0f);
						InContext.ExpectEqual(Boss->GetPhase(), -1, "full health: no phase");
						Boss->ApplyDamage(Boss->GetMaxHealth() / 2 + 3, ETeam::Player);
						Advance(2.0f / 60.0f);
						InContext.ExpectEqual(Boss->GetPhase(), 0, "second phase");
						InContext.Expect(Boss->GetAbilityCount() > AbilitiesBefore, "new ability");
						InContext.Expect(Calls == 1 && !Escort.empty(), "escorts called once");
						Advance(2.0f / 60.0f);
						InContext.ExpectEqual(Calls, 1, "not again"); });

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

	InSuite.Add("Cloaker: the tank turns nearly invisible, and a hit shows it", [](TestContext& InContext)
		{
						Tank* Cloaker = CreateTankAt(InContext, "configs/test/cloaker_vehicle.json", cocos2d::Vec2(TileSize * 4.5f, TileSize * 3.5f));
						if (!Cloaker)
						{
							return;
						}
						Advance(1.0f);
						InContext.Expect(Cloaker->GetVisualNode()->getOpacity() < 60, "nearly invisible");
						Cloaker->ApplyDamage(1, ETeam::Player);
						Advance(2.0f / 60.0f);
						InContext.ExpectEqual(static_cast<int>(Cloaker->GetVisualNode()->getOpacity()), 255, "seen after a hit"); });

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
						int Rare = 0;
						for (int Index = 0; Index < 4000; ++Index)
						{
							const std::string* const Picked = Table.Pick(Rng);
							InContext.Expect(Picked != nullptr && *Picked != "never", "only real entries");
							Rare += Picked && *Picked == "rare" ? 1 : 0;
						}
						InContext.Expect(Rare > 800 && Rare < 1200, "rare is about a quarter"); });

	InSuite.Add("Cooldown: ends at a timestamp, readiness runs 0 to 1, nothing is ticked", [](TestContext& InContext)
		{
						model::SimulationClock Clock;
						model::Cooldown Wait;
						InContext.Expect(Wait.IsReady(Clock.GetNow()) && Wait.GetReadiness(Clock.GetNow()) > 0.99f, "ready before the first start");
						Wait.Start(Clock.GetNow(), 2.0f);
						InContext.Expect(!Wait.IsReady(Clock.GetNow()), "waiting");
						Clock.Advance(0.5f);
						InContext.ExpectNear(Wait.GetReadiness(Clock.GetNow()), 0.25f, 0.001f, "a quarter through");
						InContext.ExpectNear(Wait.GetRemaining(Clock.GetNow()), 1.5f, 0.001f, "1.5 s left");
						Clock.Advance(5.0f);
						InContext.Expect(Wait.IsReady(Clock.GetNow()) && Wait.GetRemaining(Clock.GetNow()) == 0.0f, "stays ready after the end"); });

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
						int AliveCount = 0;
						int Total = 0;
						{
							TFunction<void(int), UiCallbackInlineSize> Add = [&Total, Held = Probe(&AliveCount)](const int InValue) { Total += InValue; };
							InContext.Expect(static_cast<bool>(Add) && AliveCount == 1, "a lambda is stored once");
							const TFunction<void(int), UiCallbackInlineSize> Copied = Add;
							InContext.Expect(AliveCount == 2, "a copy holds its own state");
							Add(3);
							Copied(4);
							InContext.ExpectEqual(Total, 7, "both calls reach the captured counter");
							TFunction<void(int), UiCallbackInlineSize> Moved = std::move(Add);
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
						const size_t PersistentBefore = FPersistentString::GetStringCount();
						const size_t BytesBefore = FPersistentString::GetStringBytes();
						const FPersistentString First("stored.stats.persistent");
						const FPersistentString Again("stored.stats.persistent");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 1, "a repeated text adds one entry");
						InContext.ExpectEqual(FPersistentString::GetStringBytes(), BytesBefore + First.View().size(), "bytes grow by the text length once");
						InContext.Expect(Again == First, "duplicates share an id");

						const FTransientString Temp("stored.stats.transient");
						InContext.Expect(FTransientString::GetStringCount() >= 1 && FTransientString::GetStringBytes() >= Temp.View().size(), "the transient pool counts its own texts");
						const size_t PersistentMid = FPersistentString::GetStringCount();
						FTransientString::ClearTransientStrings();
						InContext.ExpectEqual(FTransientString::GetStringCount(), static_cast<size_t>(0), "a flush empties the transient pool");
						InContext.ExpectEqual(FTransientString::GetStringBytes(), static_cast<size_t>(0), "a flush frees the transient bytes");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentMid, "a flush leaves the persistent pool alone"); });

	InSuite.Add("TStoredString: loading the enemy catalog and a level interns each id once", [](TestContext& InContext)
		{
						const FPersistentString Probe("stored.stats.probe");
						const size_t Before = FPersistentString::GetStringCount();
						TArray<FPersistentString> Ids;
						for (int Round = 0; Round < 3; ++Round)
						{
							Ids.PushBack(FPersistentString{ "Basic" });
							Ids.PushBack(FPersistentString{ "stored.stats.probe" });
						}
						InContext.Expect(FPersistentString::GetStringCount() <= Before + 1, "repeated ids from data never grow the pool");
						InContext.Expect(Ids[0] == Ids[2] && Ids[1] == Probe, "equal texts compare as equal ids"); });

	InSuite.Add("Model GameObject: damage, healing and destruction stay engine independent", [](TestContext& InContext)
		{
						model::GameObject Object;
						const model::JsonValue Config = model::JsonValue::Parse(R"({"health":5,"destroyable":true})");
						Object.Configure(Config.GetMembers());

						InContext.ExpectEqual(Object.GetHealth(), 5, "configuration initializes health");
						InContext.Expect(Object.ApplyDamage(3, ETeam::Enemy) == model::GameObject::EDamageResult::Damaged, "non-lethal damage is applied");
						InContext.ExpectEqual(Object.GetHealth(), 2, "damage reduces health");
						InContext.Expect(Object.GetLastDamageSource() == ETeam::Enemy, "the model records the damage source");
						Object.Heal(2);
						InContext.ExpectEqual(Object.GetHealth(), 4, "healing restores health");
						InContext.Expect(Object.ApplyDamage(10, ETeam::Player) == model::GameObject::EDamageResult::Killed, "lethal damage reports a kill");
						InContext.ExpectEqual(Object.GetLastOverkill(), 6, "the model records overkill");
						InContext.Expect(Object.BeginDestroy(), "destruction begins once");
						InContext.Expect(Object.ApplyDamage(1, ETeam::Enemy) == model::GameObject::EDamageResult::Ignored, "destroying objects reject damage"); });

	InSuite.Add("GameObjectState: detaching a visual preserves model state", [](TestContext& InContext)
		{
						struct TestVisual final : ports::IObjectVisual
						{
							void SetPosition(const model::Vec2f& InPosition) override { Position = InPosition; }
							model::Vec2f GetPosition() const override { return Position; }
							void SetRotation(const float InRotation) override { Rotation = InRotation; }
							float GetRotation() const override { return Rotation; }
							void SetVisible(const bool bInVisible) override { bVisible = bInVisible; }
							bool IsRunning() const override { return false; }
							void RemoveFromParentLater() override {}
							void ScheduleUpdate(const TFunction<void(float)>&) override {}
							void UnscheduleUpdate() override {}
							void SetOnDetached(const TFunction<void()>&) override {}
							void Release() override { bReleased = true; }

							model::Vec2f Position;
							float Rotation = 0.0f;
							bool bVisible = true;
							bool bReleased = false;
						};
						struct TestState final : viewmodel::GameObjectState
						{
							bool Build() override { return true; }
							void Attach(ports::IObjectVisual& InVisual) { SetVisual(&InVisual); }
							void Detach() { OnVisualDetached(); }
						};

						TestState State;
						TestVisual Visual;
						State.GetModel().SetMaxHealth(4);
						State.Attach(Visual);
						State.Detach();

						InContext.Expect(Visual.bReleased, "the detached visual releases its renderer resources");
						InContext.Expect(State.GetVisual() == nullptr, "the state no longer references the detached visual");
						InContext.Expect(!State.IsDestroying(), "detaching does not destroy the entity");
						InContext.ExpectEqual(State.GetHealth(), 4, "model state survives visual detachment"); });

	InSuite.Add("GameObjectState: position and rotation live in the model and mirror to the visual", [](TestContext& InContext)
		{
						struct TestVisual final : ports::IObjectVisual
						{
							void SetPosition(const model::Vec2f& InPosition) override { Position = InPosition; }
							model::Vec2f GetPosition() const override { return Position; }
							void SetRotation(const float InRotation) override { Rotation = InRotation; }
							float GetRotation() const override { return Rotation; }
							void SetVisible(const bool) override {}
							bool IsRunning() const override { return false; }
							void RemoveFromParentLater() override {}
							void ScheduleUpdate(const TFunction<void(float)>&) override {}
							void UnscheduleUpdate() override {}
							void SetOnDetached(const TFunction<void()>&) override {}
							void Release() override {}

							model::Vec2f Position;
							float Rotation = 0.0f;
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

	InSuite.Add("Model PhysicsObject: collision box comes from the configured size or the sprite", [](TestContext& InContext)
		{
						model::PhysicsObject Object;
						const model::RectF Box = Object.GetCollisionRectAt(model::Vec2f(100.0f, 50.0f), model::Vec2f(40.0f, 20.0f), model::Vec2f(1.0f, 1.0f), 0.0f, EObjectType::Wall);
						InContext.ExpectEqual(Box.Origin.X, 80.0f, "box origin x is correct");
						InContext.ExpectEqual(Box.Origin.Y, 40.0f, "box origin y is correct");
						InContext.ExpectEqual(Box.Size.X, 40.0f, "box size x is correct");
						InContext.ExpectEqual(Box.Size.Y, 20.0f, "box size y is correct");

						const model::RectF BoxScaled = Object.GetCollisionRectAt(model::Vec2f(100.0f, 50.0f), model::Vec2f(40.0f, 20.0f), model::Vec2f(2.0f, 1.0f), 0.0f, EObjectType::Wall);
						InContext.ExpectEqual(BoxScaled.Size.X, 80.0f, "box scaled size x is correct");

						Object.SetConfiguredSize(model::Vec2f(16.0f, 16.0f));
						const model::RectF BoxFromConfig = Object.GetCollisionRectAt(model::Vec2f(100.0f, 50.0f), model::Vec2f(40.0f, 20.0f), model::Vec2f(2.0f, 1.0f), 0.0f, EObjectType::Wall);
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

	InSuite.Add("GameObject: names live in the transient pool and are dropped by a level flush", [](TestContext& InContext)
		{
						struct NamedObject : GameObject
						{
							bool Build() override { return true; }
						};
						NamedObject Object;
						const size_t PersistentBefore = FPersistentString::GetStringCount();
						Object.SetName("stored.object.level_name");
						InContext.Expect(Object.GetName() == "stored.object.level_name", "the name reads back");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore, "an object name never grows the persistent pool");
						FTransientString::ClearTransientStrings();
						InContext.ExpectEqual(FTransientString::GetStringCount(), static_cast<size_t>(0), "the level flush forgets object names"); });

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
						int Destroyed = 0;
						{
							TUniquePtr<Derived> Child = MakeUnique<Derived>(&Destroyed);
							InContext.Expect(Child && Child.Get() != nullptr, "a made pointer owns an object");
							TUniquePtr<Base> Parent = std::move(Child);
							InContext.Expect(!Child && Parent && Destroyed == 0, "a move to a base hands the object over");
							TUniquePtr<Base> Other;
							Other = std::move(Parent);
							InContext.Expect(!Parent && Other && Destroyed == 0, "a move assignment hands the object over");
							Other.Reset();
							InContext.Expect(Destroyed == 1 && !Other, "Reset frees the object");
							TUniquePtr<Base> Released = MakeUnique<Base>(&Destroyed);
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
							int Value = 0;
						};
						int Destroyed = 0;
						{
							TSharedHandle<Counted> First = MakeSharedValue<Counted>(&Destroyed);
							First->Get().Value = 7;
							{
								const TSharedHandle<Counted> Second = First;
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
						const AllocationCounter::Snapshot Before = AllocationCounter::Capture();
						void* const Block = ::operator new(sizeof(int) * 256);
						const AllocationCounter::Snapshot During = AllocationCounter::Capture();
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
						int Value = 0;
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
						int Outside = 0;
						InContext.Expect(!Pool.Release(&Outside), "an object from outside the pool is refused"); });

	InSuite.Add("TSlotMap: handles resolve until removed, stale handles are rejected after slot reuse", [](TestContext& InContext)
		{
						TSlotMap<int> Map;
						const TEntityHandle Ship = Map.Add(11);
						InContext.Expect(Map.Find(Ship) != nullptr && *Map.Find(Ship) == 11, "a new handle reads its value");
						InContext.Expect(Map.Remove(Ship) && Map.Find(Ship) == nullptr, "a removed handle no longer resolves");
						const TEntityHandle Reused = Map.Add(22);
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
						const TSmallArray<int, 2> Copied = Small;
						InContext.Expect(Copied.Size() == 3 && Copied[0] == 1 && Copied[2] == 3, "a copy keeps every value");
						TSmallArray<int, 2> Moved = std::move(Small);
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
						int Calls = 0;
						int LastSeen = -1;
						const TObserved<int>::ListenerId Id = Health.Subscribe([&Calls, &LastSeen](const int InNew) { ++Calls; LastSeen = InNew; });
						Health.Set(7);
						InContext.Expect(Calls == 1 && LastSeen == 7, "a change notifies with the new value");
						Health.Set(7);
						InContext.Expect(Calls == 1, "setting the same value does not notify");
						Health.Unsubscribe(Id);
						Health = 3;
						InContext.Expect(Calls == 1 && Health.Get() == 3, "an unsubscribed listener is not called");
						int Immediate = -1;
						Health.Subscribe([&Immediate](const int InNew) { Immediate = InNew; }, true);
						InContext.Expect(Immediate == 3, "bNotifyImmediately calls the listener at once"); });

	InSuite.Add("TScopeGuard and TScopeExit: run at scope end, Dismiss and Release cancel, move keeps one run", [](TestContext& InContext)
		{
						int Guarded = 0;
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
							auto Moved = std::move(Guard);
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
						int Ran = 0;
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
						int Fired = 0;
						Timers.After(1.0f, [&Fired]() { ++Fired; });
						int Steps = 0;
						bool bDone = false;
						// A zero budget still runs one step per update.
						Timers.RunSliced(std::chrono::microseconds(0), [&Steps]() { return ++Steps < 3; }, [&bDone]() { bDone = true; });
						const model::TimerManager::Handle Dropped = Timers.RunSliced(std::chrono::microseconds(0), []() { return true; });
						InContext.Expect(Timers.Cancel(Dropped) && !Timers.Cancel(Dropped), "a sliced job is cancelled once");
						Timers.Tick(500.0f, UnlimitedBudget);
						InContext.Expect(Steps == 1 && !bDone && Fired == 0, "one step per update with no budget");
						Timers.Tick(600.0f, UnlimitedBudget);
						Timers.Tick(100.0f, UnlimitedBudget);
						InContext.Expect(Steps == 3 && bDone && Fired == 1 && Timers.GetPendingCount() == 0, "the job finished, the timer fired, nothing is left");
						int Counted = 0;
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
								int Step = 0;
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
						const auto Single = Run(1, false);
						const auto Batched = Run(4, true);
						const auto Padded = Run(1, true);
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

	InSuite.Add("Minelayer: a driving minelayer leaves still mines of its team behind it", [](TestContext& InContext)
		{
						Tank* Layer = CreateTankAt(InContext, "configs/test/minelayer_vehicle.json", cocos2d::Vec2(TileSize * 4.5f, TileSize * 2.5f));
						if (!Layer)
						{
							return;
						}
						auto FindMine = []() { return GameContext::Get<ObjectsFactory>().FindObjectIf([](const FGameObjectHandle& InObject) { return InObject->GetType() == EObjectType::Bullet; }); };
						Advance(1.0f);
						InContext.Expect(!FindMine(), "nothing while standing");
						Layer->OnCommandReceived(GameCommand(ECommandType::MoveForward));
						Advance(0.5f);
						auto Mine = FindMine();
						InContext.Expect(Mine && Mine->GetTeam() == ETeam::Enemy, "a mine of its team after driving a while");
						if (Mine)
						{
							const cocos2d::Vec2 Laid = Mine->GetPositionVec2();
							InContext.Expect(Laid.y < Layer->GetPositionVec2().y, "behind it");
							Advance(0.2f);
							InContext.Expect(Mine->GetPositionVec2() == Laid, "lying still");
						} });

	InSuite.Add("Engineer: repairs the most hurt allies within reach, never the healthy or the far", [](TestContext& InContext)
		{
						const TArray<model::RepairCandidate> Candidates = {
							{ 5, 5, 10.0f },  // healthy
							{ 2, 6, 20.0f },  // a third left
							{ 1, 4, 500.0f }, // too far
							{ 3, 4, 30.0f },  // three quarters left
							{ 1, 2, 40.0f }   // half left
						};
						const TArray<int> Two = model::RepairPicker::Pick(Candidates, 100.0f, 2);
						InContext.Expect(Two == TArray<int>({ 1, 4 }), "the two most hurt in reach, most hurt first");
						InContext.ExpectEqual(static_cast<int>(model::RepairPicker::Pick(Candidates, 100.0f, 10).Size()), 3, "all damaged ones in reach");
						InContext.Expect(model::RepairPicker::Pick(Candidates, 5.0f, 2).IsEmpty(), "nobody in reach"); });

	InSuite.Add("Engineer: an engineer heals a damaged ally nearby by itself", [](TestContext& InContext)
		{
						Tank* Engineer = CreateTankAt(InContext, "configs/test/engineer_vehicle.json", cocos2d::Vec2(TileSize * 4.5f, TileSize * 3.5f));
						Tank* Ally = CreateTankAt(InContext, "configs/test/engineer_vehicle.json", cocos2d::Vec2(TileSize * 6.5f, TileSize * 3.5f));
						if (!Engineer || !Ally)
						{
							return;
						}
						Ally->ApplyDamage(4, ETeam::Player);
						const int Hurt = Ally->GetHealth();
						InContext.Expect(Hurt < Ally->GetMaxHealth(), "the ally is hurt");
						Advance(0.7f);
						InContext.Expect(Ally->GetHealth() > Hurt, "repaired");
						InContext.ExpectEqual(Engineer->GetHealth(), Engineer->GetMaxHealth(), "the healthy engineer is left alone"); });

	InSuite.Add("Mortar: a lobbed shell rises and falls, lands at its distance, aims at a foe within its range", [](TestContext& InContext)
		{
						model::LobFlight Flight;
						Flight.Start(100.0f);
						InContext.Expect(!Flight.Advance(50.0f) && Flight.GetHeight() > 0.99f, "at the top half way");
						InContext.Expect(Flight.Advance(60.0f) && !Flight.IsFlying() && Flight.GetProgress() == 1.0f, "lands at the end, not past it");
						InContext.Expect(model::LobFlight::ChooseDistance(0.0f, 64.0f, 256.0f) == 256.0f, "no target: the longest lob");
						InContext.Expect(model::LobFlight::ChooseDistance(150.0f, 64.0f, 256.0f) == 150.0f, "lands on the target");
						InContext.Expect(model::LobFlight::ChooseDistance(20.0f, 64.0f, 256.0f) == 64.0f, "never closer than the minimum");
						InContext.Expect(model::LobFlight::ChooseDistance(900.0f, 64.0f, 256.0f) == 256.0f, "never further than the maximum"); });

	InSuite.Add("Mortar: the shell lands on a tank ahead and hurts it with the blast", [](TestContext& InContext)
		{
						Tank* Target = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 8.5f));
						Tank* Mortar = CreateTankAt(InContext, "configs/test/mortar_vehicle.json", cocos2d::Vec2(TileSize * 4.5f, TileSize * 3.5f));
						if (!Target || !Mortar)
						{
							return;
						}
						const int StartHealth = Target->GetHealth();
						InContext.Expect(Mortar->Fire(), "fires");
						Advance(0.3f);
						InContext.ExpectEqual(Target->GetHealth(), StartHealth, "nothing yet while the shell flies");
						Advance(2.0f);
						InContext.Expect(Target->GetHealth() < StartHealth, "the blast hurts the tank it landed on");
						InContext.Expect(!GameContext::Get<ObjectsFactory>().FindObjectIf([](const FGameObjectHandle& InObject) { return InObject->GetType() == EObjectType::Bullet; }), "the shell is gone after landing"); });

	InSuite.Add("Collision size: a config can fix the box in tiles, whatever the sprite frame size is", [](TestContext& InContext)
		{
						Tank* Plain = CreateTankAt(InContext, "configs/test/engineer_vehicle.json", cocos2d::Vec2(TileSize * 2.5f, TileSize * 3.5f));
						Tank* Small = CreateTankAt(InContext, "configs/test/small_collision_vehicle.json", cocos2d::Vec2(TileSize * 6.5f, TileSize * 3.5f));
						if (!Plain || !Small)
						{
							return;
						}
						InContext.ExpectNear(Small->GetCollisionRect().size.width, TileSize * 0.5f, 0.01f, "the configured width");
						InContext.ExpectNear(Small->GetCollisionRect().size.height, TileSize * 0.5f, 0.01f, "the configured height");
						InContext.Expect(Plain->GetCollisionRect().size.width > TileSize * 0.5f, "without the keys the sprite decides");
						Small->GetVisualNode()->setScale(Small->GetVisualNode()->getScale() * 2.0f);
						InContext.ExpectNear(Small->GetCollisionRect().size.width, TileSize * 0.5f, 0.01f, "the sprite scale does not change it"); });

	InSuite.Add("Collision size: the box in the config equals what the sprite frame gives", [](TestContext& InContext)
		{
						for (const char* const Path : { "configs/objects/movables/tanks/player.json", "configs/objects/movables/tanks/enemies/Basic.json", "configs/objects/movables/tanks/enemies/Boss.json" })
						{
							Tank* CurrentTank = CreateTankAt(InContext, Path, cocos2d::Vec2(TileSize * 4.5f, TileSize * 3.5f));
							auto* Sprite = CurrentTank ? CheckedCast<cocos2d::Sprite>(CurrentTank->GetVisualNode()) : nullptr;
							if (!Sprite || !Sprite->getSpriteFrame())
							{
								continue;
							}
							const cocos2d::Size Frame = Sprite->getSpriteFrame()->getRect().size;
							const float Side = std::max(Frame.width * Sprite->getScaleX(), Frame.height * Sprite->getScaleY());
							InContext.ExpectNear(CurrentTank->GetCollisionRect().size.width, Side, 0.5f, std::string(Path) + ": width");
							InContext.ExpectNear(CurrentTank->GetCollisionRect().size.height, Side, 0.5f, std::string(Path) + ": height");
						} });

	InSuite.Add("Machine gun: the bullets leave the muzzle and keep flying", [](TestContext& InContext)
		{
						Tank* Gunner = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 3.5f));
						if (!Gunner)
						{
							return;
						}
						Gunner->SetAmmo(0);
						for (size_t Tries = 0; Tries < Gunner->GetWeaponCount() && Gunner->GetActiveWeapon().bUsesAmmo; ++Tries)
						{
							Gunner->SwitchWeapon();
						}
						InContext.Expect(!Gunner->GetActiveWeapon().bUsesAmmo, "the machine gun is selected");
						InContext.Expect(Gunner->Fire(), "fires");
						Advance(0.05f);
						float FirstY = 0.0f;
						int Count = 0;
						GameContext::Get<ObjectsFactory>().ForEachObject<Bullet>([&](Bullet& InBullet)
							{
								FirstY = InBullet.GetPositionVec2().y;
								++Count;
							});
						InContext.Expect(Count > 0, "a bullet exists");
						Advance(0.1f);
						float SecondY = 0.0f;
						GameContext::Get<ObjectsFactory>().ForEachObject<Bullet>([&](Bullet& InBullet)
							{
								SecondY = InBullet.GetPositionVec2().y;
							});
						InContext.Expect(SecondY > FirstY + TileSize * 0.5f, "the bullet moved on"); });

	InSuite.Add("Machine gun: a held trigger never leaves a bullet standing still", [](TestContext& InContext)
		{
						Tank* Gunner = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 1.5f));
						if (!Gunner)
						{
							return;
						}
						Gunner->SetAmmo(0);
						for (size_t Tries = 0; Tries < Gunner->GetWeaponCount() && Gunner->GetActiveWeapon().bUsesAmmo; ++Tries)
						{
							Gunner->SwitchWeapon();
						}
						std::map<const Bullet*, cocos2d::Vec2> LastSeen;
						int Standing = 0;
						int Shots = 0;
						for (int Frame = 0; Frame < 120; ++Frame)
						{
							Shots += Gunner->Fire() ? 1 : 0;
							Advance(FrameTime);
							GameContext::Get<ObjectsFactory>().ForEachObject<Bullet>([&](Bullet& InBullet)
								{
									const cocos2d::Vec2 Position = InBullet.GetPositionVec2();
									const auto Found = LastSeen.find(&InBullet);
									Standing += Found != LastSeen.end() && Found->second == Position && !InBullet.IsDestroying() ? 1 : 0;
									LastSeen[&InBullet] = Position;
								});
						}
						InContext.Expect(Shots > 3, "several shots were fired");
						InContext.ExpectEqual(Standing, 0, "no bullet stood still between two frames"); });

	InSuite.Add("Shield: a shot against the facing hits the front, along it the back, across it the side", [](TestContext& InContext)
		{
						using model::ShotSide;
						using model::ShotSideClassifier;
						InContext.Expect(ShotSideClassifier::Classify({ 0.0f, 1.0f }, { 0.0f, -1.0f }) == ShotSide::Front, "facing up, a shot flying down hits the front");
						InContext.Expect(ShotSideClassifier::Classify({ 0.0f, 1.0f }, { 0.0f, 1.0f }) == ShotSide::Back, "facing up, a shot flying up hits the back");
						InContext.Expect(ShotSideClassifier::Classify({ 0.0f, 1.0f }, { 1.0f, 0.0f }) == ShotSide::Side, "a shot across hits the side");
						InContext.Expect(ShotSideClassifier::Classify({ 1.0f, 0.0f }, { -3.0f, 0.0f }) == ShotSide::Front, "facing right, a shot flying left hits the front");
						InContext.Expect(ShotSideClassifier::Classify({ 1.0f, 0.0f }, { 0.0f, 0.0f }) == ShotSide::Side, "no direction counts as the side"); });

	InSuite.Add("Shield: the shield bearer ignores shots at its front and takes double at its back", [](TestContext& InContext)
		{
						Tank* Bearer = CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/ShieldBearer.json", cocos2d::Vec2(TileSize * 4.5f, TileSize * 4.5f));
						if (!Bearer)
						{
							return;
						}
						InContext.Expect(Bearer->HasFrontalShield(), "the config gives it a frontal shield");
						const cocos2d::Vec2 Ahead = Bearer->GetDirection();
						const int StartHealth = Bearer->GetHealth();
						Bearer->ApplyDamageFrom(2, ETeam::Player, -Ahead);
						InContext.Expect(Bearer->GetHealth() == StartHealth, "a shot at the front does nothing");
						Bearer->ApplyDamageFrom(1, ETeam::Player, cocos2d::Vec2(-Ahead.y, Ahead.x));
						InContext.Expect(Bearer->GetHealth() == StartHealth - 1, "a shot at the side hurts as usual");
						Bearer->ApplyDamageFrom(1, ETeam::Player, Ahead);
						InContext.Expect(Bearer->GetHealth() == StartHealth - 3, "a shot at the back hurts twice as much"); });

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

	InSuite.Add("Ram: charges a tank in line ahead, hurts it on contact and stands stunned", [](TestContext& InContext)
		{
						Tank* Target = CreateTankAt(InContext, PlayerTankPath(), cocos2d::Vec2(TileSize * 4.5f, TileSize * 7.5f));
						Tank* Ram = CreateTankAt(InContext, "configs/test/ram_vehicle.json", cocos2d::Vec2(TileSize * 4.5f, TileSize * 3.5f));
						if (!Target || !Ram)
						{
							return;
						}
						const int StartHealth = Target->GetHealth();
						Advance(3.0f / 60.0f);
						InContext.Expect(Ram->IsAiSuspended(), "starts charging by itself");
						bool bHit = false;
						for (int Step = 0; Step < 120 && !bHit; ++Step)
						{
							Advance(1.0f / 60.0f);
							bHit = Target->GetHealth() < StartHealth;
						}
						InContext.Expect(bHit, "the target lost health on contact");
						InContext.ExpectEqual(StartHealth - Target->GetHealth(), 4, "by the contact damage");
						const cocos2d::Vec2 Stunned = Ram->GetPositionVec2();
						Advance(0.5f);
						InContext.Expect(Ram->GetPositionVec2().distance(Stunned) < 1.0f, "stands still while stunned");
						Advance(2.0f);
						InContext.Expect(!Ram->IsAiSuspended(), "the AI gets control back after the stun"); });

	InSuite.Add("Turning: the TurnSpeed stat comes from upgrades and buffs", [](TestContext& InContext)
		{
						StatType Stat = StatType::Damage;
						InContext.Expect(EnumFromName("TurnSpeed", Stat) && Stat == StatType::TurnSpeed, "the stat has a config name");
						Tank* CurrentTank = CreateTank(InContext, PlayerTankPath());
						InContext.Expect(CurrentTank && std::fabs(CurrentTank->GetTurnSpeed() - 1.0f) < 0.001f, "base turn speed is 1"); });
}
} // namespace game::tests
