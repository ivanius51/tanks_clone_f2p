#include "tests/unit/HeadlessOnly.h"
#include "tests/unit/BuffTests.h"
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
void AddBuffTests(TestSuite& InSuite)
{
	InSuite.Add("Buffs: a timed buff runs out", [](TestContext& InContext)
		{
						BuffSet CurrentBuffs;
						CurrentBuffs.Add(MakeBuff("a", 1.0f));
						InContext.Expect(!CurrentBuffs.Update(0.5f), "still active after 0.5 s");
						InContext.ExpectEqual(CurrentBuffs.GetActive().Size(), static_cast<size_t>(1), "one active buff");
						InContext.Expect(CurrentBuffs.Update(0.6f), "reports that a buff ran out");
						InContext.Expect(CurrentBuffs.GetActive().IsEmpty(), "nothing active afterwards"); });

	InSuite.Add("Buffs: Has finds an active buff by id", [](TestContext& InContext)
		{
						BuffSet CurrentBuffs;
						InContext.Expect(!CurrentBuffs.Has("a"), "no buff yet");
						CurrentBuffs.Add(MakeBuff("a", 1.0f));
						InContext.Expect(CurrentBuffs.Has("a") && !CurrentBuffs.Has("b"), "only the added buff is found"); });

	InSuite.Add("Buffs: adding the same buff again restarts its timer", [](TestContext& InContext)
		{
						BuffSet CurrentBuffs;
						CurrentBuffs.Add(MakeBuff("a", 1.0f));
						CurrentBuffs.Update(0.8f);
						CurrentBuffs.Add(MakeBuff("a", 1.0f));
						InContext.ExpectEqual(CurrentBuffs.GetActive().Size(), static_cast<size_t>(1), "still one buff");
						InContext.Expect(!CurrentBuffs.Update(0.5f), "alive: the timer was restarted"); });

	InSuite.Add("Buffs: a permanent buff never runs out", [](TestContext& InContext)
		{
						BuffSet CurrentBuffs;
						CurrentBuffs.Add(MakeBuff("perm", -1.0f));
						InContext.Expect(!CurrentBuffs.Update(1000.0f), "nothing expires");
						InContext.ExpectEqual(CurrentBuffs.GetActive().Size(), static_cast<size_t>(1), "still active"); });

	InSuite.Add("Buffs: invulnerability and modifiers are reported", [](TestContext& InContext)
		{
						BuffSet CurrentBuffs;
						InContext.Expect(!CurrentBuffs.IsInvulnerable(), "not invulnerable at first");

						BuffDef Shield = MakeBuff("shield", 2.0f);
						Shield.bInvulnerable = true;
						BuffDef Fast = MakeBuff("fast", 2.0f);
						Fast.Modifiers.PushBack({ StatType::Speed, 0.0f, 2.0f });
						CurrentBuffs.Add(Shield);
						CurrentBuffs.Add(Fast);

						InContext.Expect(CurrentBuffs.IsInvulnerable(), "shield makes invulnerable");
						InContext.ExpectEqual(CurrentBuffs.CollectModifiers().Size(), static_cast<size_t>(1), "one modifier collected");
						CurrentBuffs.Remove("shield");
						InContext.Expect(!CurrentBuffs.IsInvulnerable(), "removing the shield ends it"); });
}
} // namespace game::tests
