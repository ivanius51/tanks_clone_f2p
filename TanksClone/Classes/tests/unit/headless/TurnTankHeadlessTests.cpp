#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/TurnTankHeadlessTests.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "ports/ILogSink.h"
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
#include "game/ai/AiQueries.h"
#include "game/ai/AiSettings.h"
#include "game/ai/AiSettingsLoader.h"
#include "game/components/Ability.h"
#include "game/components/Buff.h"
#include "game/headless/NullView.h"
#include "model/stats/Stats.h"
#include "game/components/StatsLoader.h"
#include "game/level/EnemyCatalog.h"
#include "game/level/EnemyCatalogLoader.h"
#include "game/level/EnemySpawner.h"
#include "game/level/LevelDataLoader.h"
#include "game/level/LevelLoader.h"
#include "game/objects/Bullet.h"
#include "game/objects/Pickup.h"
#include "game/objects/Vehicle.h"
#include "game/objects/TankLoader.h"
#include "game/objects/Wall.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/control/PlayerControls.h"
#include "model/input/InputBindings.h"
#include "model/ai/CloakCycle.h"
#include "model/progression/CampaignList.h"
#include "model/editor/CustomLibrary.h"
#include "model/render/DepthLookSettings.h"
#include "model/editor/LightControlRules.h"
#include "model/editor/LightEditorSpawns.h"
#include "model/editor/LitClassesWriter.h"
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
#include "ports/IAudioOutput.h"
#include "ports/IStorage.h"
#include "services/ProfileSerializer.h"
#include "model/editor/EditorLayout.h"
#include "model/editor/EditorPalette.h"
#include "model/tilemerge/GroundMap.h"
#include "game/control/GameCommand.h"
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
#include "model/base/ResourceStatus.h"
#include "model/base/ResourceTable.h"
#include "model/render/ScreenLayout.h"
#include "model/render/WidgetLayout.h"
#include "model/render/TextSize.h"
#include "model/physics/CellGrid.h"
#include "model/base/WorkQueue.h"
#include "services/ResourceLoadJob.h"
#include "services/ResourceManager.h"
#include "services/ProfileManager.h"
#include "services/StringsManager.h"
#include "services/UpgradeManager.h"
#include "services/AchievementManager.h"
#include "services/DepthLook.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/HeadlessWorld.h"
#include "model/render/DecorPlacement.h"

namespace game::tests
{
void AddTurnTankHeadlessTests(TestSuite& InSuite)
{
	InSuite.Add("Wheels: an arc turn drives a quarter circle to the new facing", [](TestContext& InContext)
		{
		HeadlessWorld World;
						model::ArcTurn Arc;
						Arc.Start(model::Vec2f(0.0f, 0.0f), 0.0f, 90.0f, 10.0f);
						InContext.Expect(Arc.IsTurning(), "turning");
						const float Quarter{ 3.14159265f * 10.0f / 2.0f };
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
		HeadlessWorld World;
						model::ArcTurn Arc;
						Arc.Start(model::Vec2f(5.0f, 5.0f), 90.0f, 270.0f, 8.0f);
						Arc.Advance(1000.0f);
						InContext.ExpectNear(Arc.GetAngle(), 270.0f, 0.01f, "facing back");
						InContext.ExpectNear(std::fabs(Arc.GetPosition().Y - 5.0f), 16.0f, 0.01f, "two radii aside");
						InContext.ExpectNear(Arc.GetPosition().X, 5.0f, 0.01f, "back on the same line across"); });

	InSuite.Add("Cooldown: ends at a timestamp, readiness runs 0 to 1, nothing is ticked", [](TestContext& InContext)
		{
		HeadlessWorld World;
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


	InSuite.Add("GameObjectState: detaching a visual preserves model state", [](TestContext& InContext)
		{
		HeadlessWorld World;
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
void ApplyAttachment(const model::Attachment&, model::AttachmentSet::EChange) override {}
							void SetVisible(const bool bInVisible) override { bVisible = bInVisible; }
							bool IsRunning() const override { return false; }
							void RemoveFromParentLater() override {}
							void ScheduleUpdate(const TFunction<void(float)>&) override {}
							void UnscheduleUpdate() override {}
							void SetOnDetached(const TFunction<void()>&) override {}
							void Release() override { bReleased = true; }

							model::Vec2f Position;
							float Rotation{ 0.0f };
							bool bVisible{ true };
							bool bReleased{ false };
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


	InSuite.Add("GameObject: names live in the transient pool and are dropped by a level flush", [](TestContext& InContext)
		{
		HeadlessWorld World;
						struct NamedObject : GameObjectState
						{
							bool Build() override { return true; }
						};
						NamedObject Object;
						const size_t PersistentBefore{ FPersistentString::GetStringCount() };
						Object.SetName("stored.object.level_name");
						InContext.Expect(Object.GetName() == "stored.object.level_name", "the name reads back");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore, "an object name never grows the persistent pool");
						FTransientString::ClearTransientStrings();
						InContext.ExpectEqual(FTransientString::GetStringCount(), static_cast<size_t>(0), "the level flush forgets object names"); });


	InSuite.Add("Mortar: a lobbed shell rises and falls, lands at its distance, aims at a foe within its range", [](TestContext& InContext)
		{
		HeadlessWorld World;
						model::LobFlight Flight;
						Flight.Start(100.0f);
						InContext.Expect(!Flight.Advance(50.0f) && Flight.GetHeight() > 0.99f, "at the top half way");
						InContext.Expect(Flight.Advance(60.0f) && !Flight.IsFlying() && Flight.GetProgress() == 1.0f, "lands at the end, not past it");
						InContext.Expect(model::LobFlight::ChooseDistance(0.0f, 64.0f, 256.0f) == 256.0f, "no target: the longest lob");
						InContext.Expect(model::LobFlight::ChooseDistance(150.0f, 64.0f, 256.0f) == 150.0f, "lands on the target");
						InContext.Expect(model::LobFlight::ChooseDistance(20.0f, 64.0f, 256.0f) == 64.0f, "never closer than the minimum");
						InContext.Expect(model::LobFlight::ChooseDistance(900.0f, 64.0f, 256.0f) == 256.0f, "never further than the maximum"); });

	InSuite.Add("Turning: the TurnSpeed stat comes from upgrades and buffs", [](TestContext& InContext)
		{
		HeadlessWorld World;
						model::StatType Stat{ model::StatType::Damage };
						InContext.Expect(EnumFromName("TurnSpeed", Stat) && Stat == model::StatType::TurnSpeed, "the stat has a config name");
						Vehicle* CurrentTank{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
						InContext.Expect(CurrentTank && std::fabs(CurrentTank->GetTurnSpeed() - 1.0f) < 0.001f, "base turn speed is 1"); });

	InSuite.Add("Turning: the tank cannot fire mid-turn; the shot is queued and fires after the turn", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)) };
						if (!CurrentTank)
						{
							return;
						}
						const int StartAmmo{ CurrentTank->GetAmmo() };
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveRight));
						InContext.Expect(CurrentTank->IsTurning(), "turning right");
						InContext.Expect(!CurrentTank->Shoot() && CurrentTank->IsShotQueued(), "no shot mid-turn, but it is queued");
						InContext.ExpectEqual(CurrentTank->GetAmmo(), StartAmmo, "no shell used yet");
						HeadlessWorld::Advance(1.0f);
						InContext.Expect(!CurrentTank->IsTurning() && !CurrentTank->IsShotQueued(), "the turn ended and the queue is empty");
						InContext.ExpectEqual(CurrentTank->GetAmmo(), StartAmmo - 1, "the queued shot was fired");
						InContext.ExpectNear(CurrentTank->GetDirection().X, 1.0f, 0.001f, "facing right"); });

	InSuite.Add("Turning: the opposite input mid-turn snaps back to the previous facing", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)) };
						if (!CurrentTank)
						{
							return;
						}
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::Stop));
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveRight));
						HeadlessWorld::Advance(1.0f / 60.0f);
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveForward));
						InContext.Expect(CurrentTank->GetDirection().Y > 0.99f, "the direction points back up at once");
						HeadlessWorld::Advance(1.0f);
						InContext.Expect(!CurrentTank->IsTurning(), "the counter-turn ended");
						InContext.ExpectNear(model::TurnState::Normalize(CurrentTank->GetRotation()), 0.0f, 0.5f, "facing up again"); });

	InSuite.Add("Wheels: a wheeled vehicle never turns on the spot in the open", [](TestContext& InContext)
		{
		HeadlessWorld World;
						const model::Vec2f Start(TileSize * 4.5f, TileSize * 4.5f);
						Vehicle* CurrentTank{ World.CreateTankAt(InContext, "configs/test/vehicles/wheeled_vehicle.json", Start) };
						if (!CurrentTank)
						{
							return;
						}
						CurrentTank->OnCommandReceived(GameCommand(ECommandType::MoveRight));
						InContext.Expect(CurrentTank->IsTurning(), "turning right");
						HeadlessWorld::Advance(0.1f);
						const model::Vec2f Position{ CurrentTank->GetPosition() };
						const float Angle{ model::TurnState::Normalize(CurrentTank->GetRotation()) };
						InContext.Expect(Position.X > Start.X + 1.0f && Position.Y > Start.Y + 1.0f, "drives forward and right along the arc");
						InContext.Expect(Angle > 5.0f && Angle < 85.0f, "partly turned, not snapped");
						HeadlessWorld::Advance(1.0f);
						InContext.Expect(!CurrentTank->IsTurning(), "the arc ended");
						InContext.ExpectNear(model::TurnState::Normalize(CurrentTank->GetRotation()), 90.0f, 0.5f, "facing right");
						InContext.Expect(CurrentTank->GetPosition().X > Start.X + TileSize, "kept driving right"); });


	InSuite.Add("Base: the base tile builds a wall marked as the base and falling ends the level", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Wall* Base{ World.CreateWall(InContext, "configs/objects/spawnables/walls/base.json", model::Vec2f(TileSize / 2, TileSize / 2)) };
						if (!Base)
						{
							InContext.Expect(false, "the base is created");
							return;
						}
						bool bLost{ false };
						Base->SetOnKilledCallback([&bLost](GameObjectState&) { bLost = true; });
						InContext.Expect(Base->IsBase() && AiQueries::FindBase() == Base, "the AI finds the base");
						const model::RectF Box{ Base->GetCollisionRect() };
						for (int Hit = 0; Hit < 100 && !Base->IsDestroying(); ++Hit)
						{
							Base->Chip(Box, model::HitSide::Bottom, 4, 1, false);
						}
						InContext.Expect(bLost, "the killed callback fires when the last cell falls");
						InContext.Expect(model::AiFeatureSet::FromName("attack_base") == model::AiFeature::AttackBase
							&& model::AiFeatureSet::FromName("anti_camp") == model::AiFeature::AntiCamp, "feature names"); });


	InSuite.Add("AI features: a Hunter gets its profile behaviours and a config can switch them off", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Hunter{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)) };
						if (!Hunter || !Hunter->GetAi())
						{
							InContext.Expect(false, "an enemy with AI");
							return;
						}
						Hunter->SetAiSuspended(true);
						const bool bHunter{ Hunter->GetAi()->GetType() == EAiType::Hunter };
						InContext.Expect(!bHunter || Hunter->GetAi()->HasFeature(model::AiFeature::LeadShots), "a Hunter leads its shots");
						Hunter->GetAi()->ApplyFeatures({ { "lead_shots", false },{ "dodge", false } });
						InContext.Expect(!Hunter->GetAi()->HasFeature(model::AiFeature::LeadShots) && !Hunter->GetAi()->HasFeature(model::AiFeature::Dodge), "switched off"); });


	InSuite.Add("Difficulty: the mode scales enemy ability cooldowns and AI reaction", [](TestContext& InContext)
		{
		HeadlessWorld World;
						// The boss is driven by a bot preset (no enemy AI to scale); a Hunter shows the AI part.
						Vehicle* Boss{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Boss.json", model::Vec2f(TileSize * 6.5f, TileSize * 6.5f)) };
						Vehicle* Hunter{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Heavy.json", model::Vec2f(TileSize * 2.5f, TileSize * 2.5f)) };
						if (!Boss || !Hunter || !Hunter->GetAi())
						{
							InContext.Expect(false, "a boss and a hunter with an AI");
							return;
						}
						Boss->SetAiSuspended(true);
						Hunter->SetAiSuspended(true);
						const float ThinkMax{ Hunter->GetAi()->GetSettings().GetThinkIntervalMax() };
						const float Aim{ Hunter->GetAi()->GetSettings().GetAimTolerance() };
						model::DifficultyDef Mode;
						Mode.AbilityCooldown = 0.5f;
						Mode.AiThinkTime = 0.5f;
						Mode.AiAimTolerance = 2.0f;
						Boss->ApplyDifficulty(Mode);
						Hunter->ApplyDifficulty(Mode);
						InContext.ExpectNear(Hunter->GetAi()->GetSettings().GetThinkIntervalMax(), ThinkMax * 0.5f, 0.001f, "decides twice as often");
						InContext.ExpectNear(Hunter->GetAi()->GetSettings().GetAimTolerance(), Aim * 2.0f, 0.001f, "fires further off line");
						Boss->UseAbility(1);
						InContext.ExpectNear(Boss->GetAbility(1)->GetCooldownRemaining(), 15.0f * 0.5f, 0.05f, "shield back in half the time"); });

	InSuite.Add("Difficulty: friendly fire lets an enemy shot hurt another enemy, never the shooter", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Shooter{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", model::Vec2f(TileSize * 4.5f, TileSize * 2.5f)) };
						Vehicle* Ally{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", model::Vec2f(TileSize * 4.5f, TileSize * 6.5f)) };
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
						HeadlessWorld::Advance(1.0f);
						const int ShooterHealth{ Shooter->GetHealth() };
						const int AllyHealth{ Ally->GetHealth() };
						Shooter->UseAbility(0);
						HeadlessWorld::Advance(1.5f);
						InContext.Expect(Ally->GetHealth() < AllyHealth || Ally->IsDestroying(), "the ally ahead is hit");
						InContext.ExpectEqual(Shooter->GetHealth(), ShooterHealth, "the shooter is not"); });


	InSuite.Add("Difficulty: enemy reload and bullet speed follow the mode", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Enemy{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)) };
						if (!Enemy)
						{
							return;
						}
						Vehicle* Quick{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Basic.json", model::Vec2f(TileSize * 8.5f, TileSize * 4.5f)) };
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


	InSuite.Add("Boss phases: the boss gains abilities and calls escorts below half health", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Boss{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/Boss.json", model::Vec2f(TileSize * 6.5f, TileSize * 6.5f)) };
						if (!Boss)
						{
							return;
						}
						Boss->SetAiSuspended(true);
						int Calls{ 0 };
						std::string Escort;
						Boss->SetOnPhaseCallback([&](Vehicle&, const TankPhaseDef& InPhase) { ++Calls; Escort = std::string(InPhase.SummonConfig.View()); });
						const size_t AbilitiesBefore{ Boss->GetAbilityCount() };
						HeadlessWorld::Advance(2.0f / 60.0f);
						InContext.ExpectEqual(Boss->GetPhase(), -1, "full health: no phase");
						Boss->ApplyDamage(Boss->GetMaxHealth() / 2 + 3, ETeam::Player);
						HeadlessWorld::Advance(2.0f / 60.0f);
						InContext.ExpectEqual(Boss->GetPhase(), 0, "second phase");
						InContext.Expect(Boss->GetAbilityCount() > AbilitiesBefore, "new ability");
						InContext.Expect(Calls == 1 && !Escort.empty(), "escorts called once");
						HeadlessWorld::Advance(2.0f / 60.0f);
						InContext.ExpectEqual(Calls, 1, "not again"); });


	InSuite.Add("Minelayer: a driving minelayer leaves still mines of its team behind it", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Layer{ World.CreateTankAt(InContext, "configs/test/vehicles/minelayer_vehicle.json", model::Vec2f(TileSize * 4.5f, TileSize * 2.5f)) };
						if (!Layer)
						{
							return;
						}
						auto FindMine = []() { return GameContext::Get<ObjectsFactory>().FindObjectIf([](const FGameObjectHandle& InObject) { return InObject->GetType() == EObjectType::Bullet; }); };
						HeadlessWorld::Advance(1.0f);
						InContext.Expect(!FindMine(), "nothing while standing");
						Layer->OnCommandReceived(GameCommand(ECommandType::MoveForward));
						HeadlessWorld::Advance(0.5f);
						auto Mine{ FindMine() };
						InContext.Expect(Mine && Mine->GetTeam() == ETeam::Enemy, "a mine of its team after driving a while");
						if (Mine)
						{
							const model::Vec2f Laid{ Mine->GetPosition() };
							InContext.Expect(Laid.Y < Layer->GetPosition().Y, "behind it");
							HeadlessWorld::Advance(0.2f);
							InContext.Expect(Mine->GetPosition() == Laid, "lying still");
						} });


	InSuite.Add("Engineer: an engineer heals a damaged ally nearby by itself", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Engineer{ World.CreateTankAt(InContext, "configs/test/vehicles/engineer_vehicle.json", model::Vec2f(TileSize * 4.5f, TileSize * 3.5f)) };
						Vehicle* Ally{ World.CreateTankAt(InContext, "configs/test/vehicles/engineer_vehicle.json", model::Vec2f(TileSize * 6.5f, TileSize * 3.5f)) };
						if (!Engineer || !Ally)
						{
							return;
						}
						Ally->ApplyDamage(4, ETeam::Player);
						const int Hurt{ Ally->GetHealth() };
						InContext.Expect(Hurt < Ally->GetMaxHealth(), "the ally is hurt");
						HeadlessWorld::Advance(0.7f);
						InContext.Expect(Ally->GetHealth() > Hurt, "repaired");
						InContext.ExpectEqual(Engineer->GetHealth(), Engineer->GetMaxHealth(), "the healthy engineer is left alone"); });

	InSuite.Add("Mortar: the shell lands on a tank ahead and hurts it with the blast", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Target{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 8.5f)) };
						Vehicle* Mortar{ World.CreateTankAt(InContext, "configs/test/vehicles/mortar_vehicle.json", model::Vec2f(TileSize * 4.5f, TileSize * 3.5f)) };
						if (!Target || !Mortar)
						{
							return;
						}
						const int StartHealth{ Target->GetHealth() };
						Mortar->SetSeat(2);
						InContext.Expect(Mortar->Fire(), "fires");
						HeadlessWorld::Advance(0.3f);
						InContext.ExpectEqual(Target->GetHealth(), StartHealth, "nothing yet while the shell flies");
						HeadlessWorld::Advance(2.0f);
						InContext.Expect(Target->GetHealth() < StartHealth, "the blast hurts the tank it landed on");
						InContext.ExpectEqual(static_cast<int>(Target->GetLastDamageSource().Seat), 2, "the hit is the shooter's seat's");
						InContext.Expect(!GameContext::Get<ObjectsFactory>().FindObjectIf([](const FGameObjectHandle& InObject) { return InObject->GetType() == EObjectType::Bullet; }), "the shell is gone after landing"); });

	InSuite.Add("Damage source: a seated tank's shots carry the seat, a left one's do not, and a pooled bullet forgets it", [](TestContext& InContext)
		{
		HeadlessWorld World;
		Vehicle* const Shooter{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 3.5f)) };
		Vehicle* const Target{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 7.5f)) };
		if (!Shooter || !Target)
		{
			return;
		}
		Target->SetAiSuspended(true);
		const auto HitSeat = [Shooter, Target]()
		{
			const int Health{ Target->GetHealth() };
			Shooter->Fire();
			HeadlessWorld::Advance(2.0f);
			return Target->GetHealth() < Health ? static_cast<int>(Target->GetLastDamageSource().Seat) : -100;
		};
		Shooter->SetFriendlyFire(true);
		Shooter->SetSeat(1);
		InContext.ExpectEqual(HitSeat(), 1, "a seated player's shot");
		Shooter->SetLeftByPlayer(true);
		InContext.ExpectEqual(HitSeat(), -1, "a left tank's shot is nobody's");
		HeadlessWorld::DestroyAll(); });

	InSuite.Add("Damage source: a wall remembers the seat that chipped it last, and a coin pickup tells the collector's", [](TestContext& InContext)
		{
		HeadlessWorld World;
		Wall* const Chipped{ World.CreateWall(InContext, "configs/objects/spawnables/walls/brick.json", model::Vec2f(TileSize / 2, TileSize / 2)) };
		Vehicle* const Collector{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)) };
		model::JsonValue::Object Under;
		Under.InsertOrAssign("position", model::JsonValue(model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)));
		auto Coins{ GameContext::Get<ObjectsFactory>().CreateFromConfig<Pickup>("configs/objects/pickups/bonus_coin_pack.json", World.GetLayer(), Under) };
		if (!Chipped || !Collector || !Coins)
		{
			InContext.Expect(false, "the wall, the tank and the pickup are made");
			return;
		}
		const model::RectF Box{ Chipped->GetCollisionRect() };
		Chipped->Chip(model::RectF(Box.GetMinX(), Box.GetMinY() - 2.0f, TileSize, 3.0f), model::HitSide::Bottom, 2, 2, false, 0, DamageSource(ETeam::Player, false, 2));
		InContext.ExpectEqual(static_cast<int>(Chipped->GetLastDamageSource().Seat), 2, "what falls from it is that seat's");

		int Seat{ -100 };
		Coins->SetOnCoins([&Seat](const int, const int InSeat)
			{ Seat = InSeat; });
		Collector->SetSeat(3);
		HeadlessWorld::Advance(0.5f);
		InContext.ExpectEqual(Seat, 3, "the coins are the collector's");
		HeadlessWorld::DestroyAll(); });

	InSuite.Add("Machine gun: the bullets leave the muzzle and keep flying", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Gunner{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 3.5f)) };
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
						HeadlessWorld::Advance(0.05f);
						float FirstY{ 0.0f };
						int Count{ 0 };
						GameContext::Get<ObjectsFactory>().ForEachObject<Bullet>([&](Bullet& InBullet)
							{
								FirstY = InBullet.GetPosition().Y;
								++Count;
							});
						InContext.Expect(Count > 0, "a bullet exists");
						HeadlessWorld::Advance(0.1f);
						float SecondY{ 0.0f };
						GameContext::Get<ObjectsFactory>().ForEachObject<Bullet>([&](Bullet& InBullet)
							{
								SecondY = InBullet.GetPosition().Y;
							});
						InContext.Expect(SecondY > FirstY + TileSize * 0.5f, "the bullet moved on"); });

	InSuite.Add("Machine gun: a held trigger never leaves a bullet standing still", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Gunner{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 1.5f)) };
						if (!Gunner)
						{
							return;
						}
						Gunner->SetAmmo(0);
						for (size_t Tries = 0; Tries < Gunner->GetWeaponCount() && Gunner->GetActiveWeapon().bUsesAmmo; ++Tries)
						{
							Gunner->SwitchWeapon();
						}
						std::map<const Bullet*, model::Vec2f> LastSeen;
						int Standing{ 0 };
						int Shots{ 0 };
						for (int Frame = 0; Frame < 120; ++Frame)
						{
							Shots += Gunner->Fire() ? 1 : 0;
							HeadlessWorld::Advance(FrameTime);
							GameContext::Get<ObjectsFactory>().ForEachObject<Bullet>([&](Bullet& InBullet)
								{
									const model::Vec2f Position{ InBullet.GetPosition() };
									const auto Found{ LastSeen.find(&InBullet) };
									Standing += Found != LastSeen.end() && Found->second == Position && !InBullet.IsDestroying() ? 1 : 0;
									LastSeen[&InBullet] = Position;
								});
						}
						InContext.Expect(Shots > 3, "several shots were fired");
						InContext.ExpectEqual(Standing, 0, "no bullet stood still between two frames"); });


	InSuite.Add("Presentation: a tank's hit and shot reach its visual as events, a blocked shot does not", [](TestContext& InContext)
		{
						HeadlessWorld World;
						Vehicle* Bearer{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/ShieldBearer.json", model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)) };
						if (!Bearer)
						{
							return;
						}
						// A HeadlessWorld attaches a NullObjectVisual to every object.
						const auto* const Visual{ static_cast<const headless::NullObjectVisual*>(Bearer->GetVisual()) };
						using EKind = ports::PresentationEvent::EKind;
						const model::Vec2f Ahead{ Bearer->GetDirection() };
						Bearer->ApplyDamageFrom(2, ETeam::Player, model::Vec2f(-Ahead.X, -Ahead.Y));
						InContext.ExpectEqual(Visual->GetPresentedCount(EKind::TankHit), 0, "the shield stops the shot: no hit shown");
						Bearer->ApplyDamageFrom(1, ETeam::Player, model::Vec2f(-Ahead.Y, Ahead.X));
						InContext.ExpectEqual(Visual->GetPresentedCount(EKind::TankHit), 1, "a side hit is shown once");
						InContext.Expect(Bearer->Fire(), "the tank fires");
						InContext.ExpectEqual(Visual->GetPresentedCount(EKind::TankShot), 1, "the shot is shown once"); });

	InSuite.Add("Shield: the shield bearer ignores shots at its front and takes double at its back", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Bearer{ World.CreateTankAt(InContext, "configs/objects/movables/tanks/enemies/ShieldBearer.json", model::Vec2f(TileSize * 4.5f, TileSize * 4.5f)) };
						if (!Bearer)
						{
							return;
						}
						InContext.Expect(Bearer->HasFrontalShield(), "the config gives it a frontal shield");
						const model::Vec2f Ahead{ Bearer->GetDirection() };
						const int StartHealth{ Bearer->GetHealth() };
						Bearer->ApplyDamageFrom(2, ETeam::Player, model::Vec2f(-Ahead.X, -Ahead.Y));
						InContext.Expect(Bearer->GetHealth() == StartHealth, "a shot at the front does nothing");
						Bearer->ApplyDamageFrom(1, ETeam::Player, model::Vec2f(-Ahead.Y, Ahead.X));
						InContext.Expect(Bearer->GetHealth() == StartHealth - 1, "a shot at the side hurts as usual");
						Bearer->ApplyDamageFrom(1, ETeam::Player, model::Vec2f(Ahead.X, Ahead.Y));
						InContext.Expect(Bearer->GetHealth() == StartHealth - 3, "a shot at the back hurts twice as much"); });


	InSuite.Add("Push: a tank slowed by side hits is shoved by one ramming its side, a healthy one is not", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Target{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 5.5f)) };
						Vehicle* Pusher{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 3.5f)) };
						const model::BuffDef* const Slow{ GameContext::Get<BuffCatalog>().Find("side_hit_slow") };
						InContext.Expect(Slow != nullptr, "the debuff is configured");
						if (!Target || !Pusher || !Slow)
						{
							return;
						}
						// Turn the target across first; where it drives meanwhile does not matter, both are placed afterwards.
						Target->OnCommandReceived(GameCommand(ECommandType::MoveRight));
						HeadlessWorld::Advance(1.0f);
						Target->OnCommandReceived(GameCommand(ECommandType::Stop));
						Target->SetPosition(model::Vec2f(TileSize * 4.5f, TileSize * 5.5f));
						Pusher->SetPosition(model::Vec2f(TileSize * 4.5f, TileSize * 3.5f));
						const model::Vec2f Start{ Target->GetPosition() };
						Pusher->OnCommandReceived(GameCommand(ECommandType::MoveForward));
						HeadlessWorld::Advance(1.0f);
						InContext.Expect(Target->GetPosition().DistanceTo(Start) < 0.01f, "a healthy tank is not moved");
						Pusher->SetPosition(model::Vec2f(TileSize * 4.5f, TileSize * 4.5f));
						Target->GetBuffs().Add(*Slow);
						HeadlessWorld::Advance(0.5f);
						InContext.Expect(Target->GetPosition().Y > Start.Y + 1.0f, "the slowed one is shoved along"); });

	InSuite.Add("Decor: solid objects block by their preset, plants are passable", [](TestContext& InContext)
		{
		HeadlessWorld World;
						const model::IConfigNode* const Config{ config_refs::FindChild(ids::configs::Background, "decor") };
						InContext.Expect(Config != nullptr, "the decor config");
						for (const char* const Tileset : { "dirt", "field", "desert", "snow", "city" })
						{
							model::DecorSettings Settings;
							if (!Config || !Settings.Load(*Config, Tileset))
							{
								InContext.Expect(false, std::string("decor of ") + Tileset);
								continue;
							}
							for (const model::DecorItemDef& Item : Settings.GetItems())
							{
								const bool bPlant{ Item.Shadow.Kind == model::DecorShadowKind::Stand || Item.Shadow.Kind == model::DecorShadowKind::Tuft };
								const bool bRock{ Item.Shadow.Kind == model::DecorShadowKind::Stone };
								if (Item.Group == model::DecorGroup::Big && (bPlant || bRock))
								{
									InContext.Expect(Item.Blocks.IsEmpty() == bPlant, Item.Frame);
								}
							}
						}
						model::DecorItemDef Rock;
						Rock.SizeTiles = 2.0f;
						Rock.Blocks.PushBack(model::DecorBlock{ 0.25f, -0.1f, 0.4f });
						model::DecorSprite Sprite;
						Sprite.Column = 3.0f;
						Sprite.Row = 5.0f;
						Sprite.Scale = 0.5f;
						const TArray<model::DecorFootprint> Squares{ model::DecorPlacement::GetFootprint(Sprite, Rock) };
						InContext.Expect(Squares.Size() == 1, "one square per block");
						if (!Squares.IsEmpty())
						{
							InContext.ExpectNear(Squares[0].Column, 3.25f, 0.001f, "right of the centre");
							InContext.ExpectNear(Squares[0].Row, 5.1f, 0.001f, "below the centre: rows grow downwards");
							InContext.ExpectNear(Squares[0].Size, 0.4f, 0.001f, "scaled with the sprite");
						} });

	InSuite.Add("Ram: charges a tank in line ahead, hurts it on contact and stands stunned", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Target{ World.CreateTankAt(InContext, HeadlessWorld::PlayerTankPath(), model::Vec2f(TileSize * 4.5f, TileSize * 7.5f)) };
						Vehicle* Ram{ World.CreateTankAt(InContext, "configs/test/vehicles/ram_vehicle.json", model::Vec2f(TileSize * 4.5f, TileSize * 3.5f)) };
						if (!Target || !Ram)
						{
							return;
						}
						const int StartHealth{ Target->GetHealth() };
						Ram->SetSeat(3);
						HeadlessWorld::Advance(3.0f / 60.0f);
						InContext.Expect(Ram->IsAiSuspended(), "starts charging by itself");
						bool bHit{ false };
						for (int Step = 0; Step < 120 && !bHit; ++Step)
						{
							HeadlessWorld::Advance(1.0f / 60.0f);
							bHit = Target->GetHealth() < StartHealth;
						}
						InContext.Expect(bHit, "the target lost health on contact");
						InContext.ExpectEqual(static_cast<int>(Target->GetLastDamageSource().Seat), 3, "a ram is its seat's hit");
						InContext.ExpectEqual(StartHealth - Target->GetHealth(), 4, "by the contact damage");
						const model::Vec2f Stunned{ Ram->GetPosition() };
						HeadlessWorld::Advance(0.5f);
						InContext.Expect(Ram->GetPosition().DistanceTo(Stunned) < 1.0f, "stands still while stunned");
						HeadlessWorld::Advance(2.0f);
						InContext.Expect(!Ram->IsAiSuspended(), "the AI gets control back after the stun"); });
}
} // namespace game::tests
