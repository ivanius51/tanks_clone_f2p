#include "tests/unit/HeadlessOnly.h"
#include "tests/unit/ContainerTests.h"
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
void AddContainerTests(TestSuite& InSuite)
{
	InSuite.Add("TSet: unique insertion, lookup without interning, removal, and iteration", [](TestContext& InContext)
		{
						FStoredString::ClearTransientStrings();
						const std::size_t PersistentBefore = FPersistentString::GetStringCount();

						TSet<FPersistentString> Set;
						InContext.Expect(Set.Insert(FPersistentString("armor")), "first insert returns true");
						InContext.Expect(!Set.Insert(FPersistentString("armor")), "duplicate insert returns false");
						InContext.Expect(Set.Insert(FPersistentString("shield")), "second distinct insert returns true");
						InContext.ExpectEqual(Set.Size(), std::size_t(2), "set size is 2");

						InContext.Expect(Set.Contains("armor"), "Contains finds existing key by literal");
						InContext.Expect(!Set.Contains("unknown_tag"), "Contains returns false for unknown key");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentBefore + 2, "Contains never interns unknown strings");

						InContext.Expect(Set.Remove(FPersistentString("armor")), "Remove returns true when element exists");
						InContext.Expect(!Set.Remove(FPersistentString("armor")), "second Remove returns false");
						InContext.ExpectEqual(Set.Size(), std::size_t(1), "size decrements after Remove"); });

	InSuite.Add("TSmallArray: inline storage, heap spill above capacity, and move/copy semantics", [](TestContext& InContext)
		{
						TSmallArray<int, 4> Arr;
						InContext.Expect(Arr.IsEmpty(), "starts empty");
						Arr.PushBack(10);
						Arr.PushBack(20);
						Arr.PushBack(30);
						Arr.PushBack(40);
						InContext.ExpectEqual(Arr.Size(), std::size_t(4), "holds 4 elements inline");

						// Spill past inline capacity (4 -> 6)
						Arr.PushBack(50);
						Arr.PushBack(60);
						InContext.ExpectEqual(Arr.Size(), std::size_t(6), "spills cleanly past inline capacity");
						InContext.Expect(Arr[0] == 10 && Arr[3] == 40 && Arr[5] == 60, "values preserved across inline-to-heap growth");

						TSmallArray<int, 4> Copy = Arr;
						InContext.ExpectEqual(Copy.Size(), std::size_t(6), "copy preserves spilled size");
						Copy[0] = 999;
						InContext.ExpectEqual(Arr[0], 10, "copy does not alias original storage");

						TSmallArray<int, 4> Moved = std::move(Copy);
						InContext.ExpectEqual(Moved.Size(), std::size_t(6), "move transfers spilled storage");
						InContext.ExpectEqual(Moved[0], 999, "moved values intact"); });

	InSuite.Add("THandle: intrusive ref-counting, copy, move, upcast, and reset", [](TestContext& InContext)
		{
						struct TrackedObject final : public TRefCounted
						{
							explicit TrackedObject(int& OutAliveCount) : AliveCount(OutAliveCount) { ++AliveCount; }
							~TrackedObject() override { --AliveCount; }
							int& AliveCount;
						};

						int Alive = 0;
						{
							THandle<TrackedObject> First(new TrackedObject(Alive));
							InContext.ExpectEqual(Alive, 1, "object alive while held by one handle");
							InContext.Expect(static_cast<bool>(First), "handle is valid");

							{
								THandle<TrackedObject> Second = First;
								InContext.ExpectEqual(Alive, 1, "copying handle shares ownership");
								InContext.ExpectEqual(First, Second, "handles to same object compare equal");
							}
							InContext.ExpectEqual(Alive, 1, "destroying second handle keeps object alive");

							THandle<TrackedObject> Moved = std::move(First);
							InContext.Expect(!First && static_cast<bool>(Moved), "moving transfers ownership and clears source");
							InContext.ExpectEqual(Alive, 1, "move keeps refcount at 1");

							THandle<TRefCounted> BaseHandle = Moved;
							Moved.Reset();
							InContext.ExpectEqual(Alive, 1, "base THandle<TRefCounted> keeps derived object alive");
						}
						InContext.ExpectEqual(Alive, 0, "object destroyed when last handle goes out of scope"); });
}
} // namespace game::tests
