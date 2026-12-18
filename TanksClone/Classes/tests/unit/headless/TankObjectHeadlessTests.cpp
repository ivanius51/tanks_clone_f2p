#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/TankObjectHeadlessTests.h"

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
#include "model/stats/Stats.h"
#include "game/components/StatsLoader.h"
#include "game/level/EnemyCatalog.h"
#include "game/level/EnemyCatalogLoader.h"
#include "game/level/EnemySpawner.h"
#include "game/level/LevelDataLoader.h"
#include "game/level/LevelLoader.h"
#include "game/objects/Bullet.h"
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
#include "game/level/LevelSimulation.h"
#include "services/AchievementManager.h"
#include "services/DepthLook.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/headless/HeadlessWorld.h"

namespace game::tests
{
void AddTankObjectHeadlessTests(TestSuite& InSuite)
{
	InSuite.Add("Tank: armor reduces damage but a hit always hurts", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* Heavy{ World.CreateTank(InContext, "configs/objects/movables/tanks/enemies/Heavy.json") }; // armor 1
						if (!Heavy)
						{
							return;
						}
						const int Before{ Heavy->GetHealth() };
						Heavy->ApplyDamage(4, ETeam::Player);
						InContext.ExpectEqual(Heavy->GetHealth(), Before - 3, "4 damage - 1 armor");
						Heavy->ApplyDamage(1, ETeam::Player);
						InContext.ExpectEqual(Heavy->GetHealth(), Before - 4, "a weak hit still does 1"); });

	InSuite.Add("Tank: a wreck nobody breaks blows up when its time runs out", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* const Victim = World.CreateTank(InContext, "configs/objects/movables/tanks/enemies/Basic.json");
						if (!Victim)
						{
							return;
						}
						const model::Vec2f Spot{ Victim->GetPosition() };
						Victim->ApplyDamage(Victim->GetHealth(), ETeam::Player);
						Vehicle* const Neighbour = World.CreateTank(InContext, "configs/objects/movables/tanks/enemies/Basic.json");
						const auto CountWrecks = [Spot]()
							{
								int Count = 0;
								GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&Count, Spot](Wall& InWall)
									{ Count += !InWall.IsDestroying() && InWall.GetPosition().DistanceTo(Spot) < 1.0f ? 1 : 0; });
								return Count;
							};
						if (!Neighbour)
						{
							return;
						}
						Neighbour->SetPosition(Spot + model::Vec2f(TileSize, 0.0f));
						const int Health{ Neighbour->GetHealth() };
						auto& Scheduler{ GameContext::Get<model::Scheduler>() };
						auto& Clock{ GameContext::Get<model::SimulationClock>() };
						InContext.Expect(CountWrecks() == 1, "the wreck is there");
						const auto Pass = [&Clock, &Scheduler](const float InSeconds)
							{
								for (float Passed = 0.0f; Passed < InSeconds; Passed += 0.1f)
								{
									Clock.Tick(100.0f, std::chrono::microseconds::max());
									Scheduler.Tick(100.0f, std::chrono::microseconds::max());
								}
							};
						Pass(18.0f);
						InContext.Expect(CountWrecks() == 1, "it only heats up before its time");
						Pass(4.0f);
						InContext.Expect(CountWrecks() == 0, "it is gone after its lifetime");
						InContext.Expect(Neighbour->GetHealth() < Health, "and its blast hurts what stood beside it"); });

	InSuite.Add("Tank: a shield absorbs everything", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
						if (!CurrentTank)
						{
							return;
						}
						CurrentTank->GetBuffs().Add(*GameContext::Get<BuffCatalog>().Find("shield"));
						CurrentTank->RefreshStats();
						const int Before{ CurrentTank->GetHealth() };
						CurrentTank->ApplyDamage(100, ETeam::Enemy);
						InContext.ExpectEqual(CurrentTank->GetHealth(), Before, "no damage under the shield");
						InContext.Expect(!CurrentTank->IsDestroying(), "still alive"); });

	InSuite.Add("Tank: damage past the health destroys it and reports the kill", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateTank(InContext, "configs/objects/movables/tanks/enemies/Basic.json") };
						if (!CurrentTank)
						{
							return;
						}
						bool bKilled{ false };
						CurrentTank->SetOnKilledCallback([&bKilled](GameObjectState&) { bKilled = true; });
						CurrentTank->ApplyDamage(CurrentTank->GetMaxHealth() + 10, ETeam::Player);
						InContext.Expect(bKilled, "the kill callback fired");
						InContext.Expect(CurrentTank->IsDestroying(), "the tank is being removed");
						InContext.ExpectEqual(CurrentTank->GetHealth(), 0, "health is 0"); });

	InSuite.Add("Tank: firing uses ammo and needs a reload", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
						if (!CurrentTank)
						{
							return;
						}
						const int CurrentAmmo{ CurrentTank->GetAmmo() };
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
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateTank(InContext, "configs/objects/movables/tanks/enemies/Basic.json") };
						if (CurrentTank)
						{
							InContext.Expect(CurrentTank->HasUnlimitedAmmo(), "unlimited ammo");
						} });

	InSuite.Add("Tank: the shield is locked until bought, works once, then recharges", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* CurrentTank{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
						if (!CurrentTank)
						{
							return;
						}
						InContext.Expect(!CurrentTank->UseSecondaryAbility(), "locked at start");
						CurrentTank->UnlockAbility("shield");
						InContext.Expect(CurrentTank->GetAbilityCount() >= 2, "the player has a second skill");
						InContext.Expect(CurrentTank->UseSecondaryAbility(), "the shield is used");
						InContext.Expect(CurrentTank->GetBuffs().IsInvulnerable(), "the shield is up");
						InContext.Expect(!CurrentTank->UseSecondaryAbility(), "it cannot be used again at once");
						const Ability* Shield{ CurrentTank->GetAbility(1) };
						InContext.Expect(Shield && Shield->GetReadiness() < 1.0f, "it is recharging");
						InContext.Expect(Shield && Shield->GetCooldownRemaining() > 0.0f, "with time left"); });

	InSuite.Add("Tank: slow motion is locked until bought, then slows everybody but its holder", [](TestContext& InContext)
		{
		HeadlessWorld World;
			auto& CurrentProfile{ GameContext::Get<ProfileManager>().GetOwner() };
			const auto Saved{ CurrentProfile.Upgrades };
			CurrentProfile.Upgrades.Clear();

			Vehicle* Locked{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
			InContext.Expect(Locked && !Locked->UseButtonAbility("slow_motion"), "locked at start");

			CurrentProfile.Upgrades["slow_motion"] = 1;
			CurrentProfile.Upgrades["shield"] = 1;
			Vehicle* Open{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
			if (Open)
			{
				GameContext::Get<UpgradeManager>().ApplyTo(*Open, GameContext::Get<ProfileManager>().MakeLoadout(0).Upgrades);
				InContext.Expect(Open->UseSecondaryAbility() && Open->GetWorldTimeScale() == 1.0f, "the common ability button still raises the shield");
				InContext.Expect(Open->UseButtonAbility("slow_motion"), "used with its own button");
				InContext.Expect(Open->GetWorldTimeScale() < 1.0f, "the world is slower while the buff lasts");
				InContext.Expect(GameContext::Get<ObjectsFactory>().GetWorldTimeScale() < 1.0f, "for the whole level");
				InContext.Expect(!Open->UseButtonAbility("slow_motion"), "then it recharges");
				Open->GetBuffs().Remove("slow_motion");
			}
			CurrentProfile.Upgrades = Saved; });

	InSuite.Add("Damage: a damaged tank has a lower maximum, and healing and stat refreshes stop at it", [](TestContext& InContext)
		{
			HeadlessWorld World;
			Vehicle* const Plain = World.CreateTank(InContext, HeadlessWorld::PlayerTankPath());
			Vehicle* const Damaged = World.CreateTank(InContext, HeadlessWorld::PlayerTankPath());
			if (!Plain || !Damaged)
			{
				return;
			}
			model::SeatLoadout Loadout;
			Loadout.DamageSteps = 2;
			LevelSimulation::ApplyLoadout(*Damaged, Loadout);
			const int Max{ Damaged->GetMaxHealth() };
			InContext.Expect(Max < Plain->GetMaxHealth() && Damaged->GetHealth() == Max, "starts full at the lower maximum");
			InContext.Expect(Damaged->GetMaxAmmo() < Plain->GetMaxAmmo() && Damaged->GetAmmo() == Damaged->GetMaxAmmo(), "less ammo too");
			Damaged->SetHealth(1);
			Damaged->Heal(100000);
			Damaged->RefreshStats();
			InContext.ExpectEqual(Damaged->GetHealth(), Max, "a heal stops at it");
			InContext.ExpectEqual(Damaged->GetMaxHealth(), Max, "a refresh keeps it"); });

	InSuite.Add("Upgrades: bought levels change the tank's stats", [](TestContext& InContext)
		{
			HeadlessWorld World;
			auto& CurrentProfile{ GameContext::Get<ProfileManager>().GetOwner() };
			const auto Saved{ CurrentProfile.Upgrades };

			Vehicle* Plain{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
			const int CurrentAmmo{ Plain ? Plain->GetMaxAmmo() : 0 };
			const int CurrentDamage{ Plain ? Plain->GetShotDamage(Plain->GetActiveWeapon()) : 0 };
			const int Armor{ Plain ? Plain->GetArmor() : 0 };

			CurrentProfile.Upgrades["ammo_capacity"] = 2;
			CurrentProfile.Upgrades["cannon_damage"] = 1;
			CurrentProfile.Upgrades["armor"] = 3;
			Vehicle* Upgraded{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
			if (Upgraded)
			{
				GameContext::Get<UpgradeManager>().ApplyTo(*Upgraded, GameContext::Get<ProfileManager>().MakeLoadout(0).Upgrades);
				InContext.ExpectEqual(Upgraded->GetMaxAmmo(), CurrentAmmo + 10, "ammo capacity +5 x 2");
				InContext.ExpectEqual(Upgraded->GetShotDamage(Upgraded->GetActiveWeapon()), CurrentDamage + 1, "cannon damage +1");
				InContext.ExpectEqual(Upgraded->GetArmor(), Armor + 3, "armor +1 x 3");
				InContext.ExpectEqual(Upgraded->GetAmmo(), Upgraded->GetMaxAmmo(), "the tank is refilled");
			}
			CurrentProfile.Upgrades = Saved; // the profile is never saved in tests, but keep it clean
		});

	InSuite.Add("Upgrades: move speed and max health levels reach the tank", [](TestContext& InContext)
		{
		HeadlessWorld World;
						auto& CurrentProfile{ GameContext::Get<ProfileManager>().GetOwner() };
						const auto Saved{ CurrentProfile.Upgrades };

						Vehicle* Plain{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
						const float Speed{ Plain ? Plain->GetStats().Get(model::StatType::Speed) : 0.0f };
						const int MaxHealth{ Plain ? Plain->GetMaxHealth() : 0 };

						CurrentProfile.Upgrades["move_speed"] = 2;
						CurrentProfile.Upgrades["max_hp"] = 3;
						Vehicle* Upgraded{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
						if (Upgraded)
						{
							GameContext::Get<UpgradeManager>().ApplyTo(*Upgraded, GameContext::Get<ProfileManager>().MakeLoadout(0).Upgrades);
							InContext.Expect(std::fabs(Upgraded->GetStats().Get(model::StatType::Speed) - Speed * 1.21f) < 0.01f, "move speed x1.1 x 2");
							InContext.ExpectEqual(Upgraded->GetMaxHealth(), MaxHealth + 6, "max health +2 x 3");
							InContext.ExpectEqual(Upgraded->GetHealth(), Upgraded->GetMaxHealth(), "the tank is healed to the new maximum");
						}
						CurrentProfile.Upgrades = Saved; });


	InSuite.Add("Upgrades: a branch opens step by step, weapon upgrades touch only their weapon", [](TestContext& InContext)
		{
		HeadlessWorld World;
						auto& CurrentProfile{ GameContext::Get<ProfileManager>().GetOwner() };
						auto& Shop{ GameContext::Get<UpgradeManager>() };
						const auto Saved{ CurrentProfile.Upgrades };
						const int SavedCoins{ CurrentProfile.Coins };

						CurrentProfile.Upgrades.Clear();
						CurrentProfile.Coins = 100000;
						InContext.Expect(!Shop.CanBuy(CurrentProfile, "weapon_shotgun"), "the shotgun waits for the cannon reload");
						InContext.Expect(!Shop.CanBuy(CurrentProfile, "weapon_heavy_cannon"), "the heavy cannon waits for the cannon damage");
						CurrentProfile.Upgrades["cannon_reload"] = 1;
						InContext.Expect(Shop.CanBuy(CurrentProfile, "weapon_shotgun"), "the shotgun opens after one cannon reload level");
						InContext.Expect(!Shop.CanBuy(CurrentProfile, "shotgun_damage"), "shotgun damage waits for the shotgun reload");
						CurrentProfile.Upgrades["cannon_damage"] = 1;
						InContext.Expect(!Shop.CanBuy(CurrentProfile, "weapon_heavy_cannon"), "the heavy cannon needs cannon damage level 2");
						CurrentProfile.Upgrades["cannon_damage"] = 2;
						InContext.Expect(Shop.CanBuy(CurrentProfile, "weapon_heavy_cannon"), "the heavy cannon opens at cannon damage level 2");

						Vehicle* Plain{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
						CurrentProfile.Upgrades.Clear();
						CurrentProfile.Upgrades["weapon_shotgun"] = 1;
						CurrentProfile.Upgrades["shotgun_reload"] = 1;
						CurrentProfile.Upgrades["shotgun_damage"] = 2;
						Vehicle* Upgraded{ World.CreateTank(InContext, HeadlessWorld::PlayerTankPath()) };
						if (Plain && Upgraded)
						{
							Shop.ApplyTo(*Upgraded, GameContext::Get<ProfileManager>().MakeLoadout(0).Upgrades);
							InContext.ExpectEqual(Upgraded->GetShotDamage(Upgraded->GetActiveWeapon()), Plain->GetShotDamage(Plain->GetActiveWeapon()),
								"the cannon keeps its damage");
							InContext.Expect(Upgraded->SelectWeapon(Upgraded->GetWeaponCount() - 1), "the bought shotgun can be selected");
							InContext.ExpectEqual(Upgraded->GetActiveWeapon().Id, std::string("shotgun"), "the last weapon is the shotgun");
							InContext.ExpectEqual(Upgraded->GetActiveWeapon().DamageBonus, 2, "shotgun damage +1 x 2");
							InContext.Expect(std::fabs(Upgraded->GetActiveWeapon().ReloadScale - 0.85f) < 0.001f, "shotgun reload x0.85");
						}
						CurrentProfile.Upgrades = Saved;
						CurrentProfile.Coins = SavedCoins; });

	InSuite.Add("Tank: a destroyed tank leaves a wreck that blocks and breaks after two player hits", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* const Victim = World.CreateTank(InContext, "configs/objects/movables/tanks/enemies/Basic.json"); // health 6, armor 0
						if (!Victim)
						{
							return;
						}
						const model::Vec2f Spot{ Victim->GetPosition() };
						auto& Factory{ GameContext::Get<ObjectsFactory>() };
						auto FindWreck = [&Factory, Spot]()
							{
								Wall* Found = nullptr;
								Factory.ForEachObject<Wall>([&Found, Spot](Wall& InWall)
									{
										if (!InWall.IsDestroying() && InWall.GetVisual() && InWall.GetPosition().DistanceTo(Spot) < 1.0f)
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
						InContext.Expect(Wreck->Blocks(model::RectF(Spot.X - 1.0f, Spot.Y - 1.0f, 2.0f, 2.0f)), "the wreck blocks");
						const model::RectF Box{ Wreck->GetCollisionRect() };
						Wreck->Chip(Box, model::HitSide::Bottom, 1, 2, false);
						InContext.Expect(FindWreck() != nullptr, "one hit is not enough");
						Wreck->Chip(Box, model::HitSide::Bottom, 1, 2, false);
						InContext.Expect(FindWreck() == nullptr, "the second hit breaks it"); });

	InSuite.Add("Tank: a big overkill leaves a wreck with 1 health", [](TestContext& InContext)
		{
		HeadlessWorld World;
						Vehicle* const Victim = World.CreateTank(InContext, "configs/objects/movables/tanks/enemies/Basic.json");
						if (!Victim)
						{
							return;
						}
						const model::Vec2f Spot{ Victim->GetPosition() };
						Victim->ApplyDamage(Victim->GetHealth() + Victim->GetMaxHealth(), ETeam::Player);
						InContext.ExpectEqual(Victim->GetLastOverkill(), Victim->GetMaxHealth(), "overkill is the damage past zero");
						Wall* Wreck{ nullptr };
						GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&Wreck, Spot](Wall& InWall)
							{
								if (!InWall.IsDestroying() && InWall.GetVisual() && InWall.GetPosition().DistanceTo(Spot) < 1.0f)
								{
									Wreck = &InWall;
								}
							});
						InContext.Expect(Wreck != nullptr, "a wreck is left");
						if (Wreck)
						{
							InContext.ExpectEqual(Wreck->GetMask().GetCellHealth(0, 0), 1, "only 1 health left");
						} });
}
} // namespace game::tests
