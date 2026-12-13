#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/ContainerTests.h"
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
#include "game/level/LevelLoader.h"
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
#include "ui/RenderOrder.h"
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
#include "tests/TestSelection.h"
#include "model/base/ConfigNode.h"
#include "model/base/ResourceId.h"
#include "tests/framework/TestFramework.h"

namespace game::tests
{
void AddContainerTests(TestSuite& InSuite)
{
	InSuite.Add("TSet: unique insertion, lookup without interning, removal, and iteration", [](TestContext& InContext)
		{
						FStoredString::ClearTransientStrings();

						TSet<FPersistentString> Set;
						InContext.Expect(Set.Insert(FPersistentString("armor")), "first insert returns true");
						InContext.Expect(!Set.Insert(FPersistentString("armor")), "duplicate insert returns false");
						InContext.Expect(Set.Insert(FPersistentString("shield")), "second distinct insert returns true");
						InContext.ExpectEqual(Set.Size(), std::size_t(2), "set size is 2");
						const std::size_t PersistentAfterInsert{ FPersistentString::GetStringCount() };

						InContext.Expect(Set.Contains("armor"), "Contains finds existing key by literal");
						InContext.Expect(!Set.Contains("unknown_tag"), "Contains returns false for unknown key");
						InContext.ExpectEqual(FPersistentString::GetStringCount(), PersistentAfterInsert, "Contains never interns unknown strings");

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

						TSmallArray<int, 4> Copy{ Arr };
						InContext.ExpectEqual(Copy.Size(), std::size_t(6), "copy preserves spilled size");
						Copy[0] = 999;
						InContext.ExpectEqual(Arr[0], 10, "copy does not alias original storage");

						TSmallArray<int, 4> Moved{ std::move(Copy) };
						InContext.ExpectEqual(Moved.Size(), std::size_t(6), "move transfers spilled storage");
						InContext.ExpectEqual(Moved[0], 999, "moved values intact"); });

	InSuite.Add("TOptional: copying from a non-const optional keeps the value, not its has-value flag", [](TestContext& InContext)
		{
			TOptional<int> Source(7);
			const TOptional<int> Copy(Source);
			InContext.ExpectEqual(Copy.Get(), 7, "the copy holds the value");
			InContext.Expect(Copy.Has(), "the copy is set");
			TOptional<int> Empty;
			const TOptional<int> EmptyCopy(Empty);
			InContext.Expect(!EmptyCopy.Has(), "a copy of an empty optional is empty"); });

	InSuite.Add("THandle: intrusive ref-counting, copy, move, upcast, and reset", [](TestContext& InContext)
		{
						struct TrackedObject final : public TRefCounted
						{
							explicit TrackedObject(int& OutAliveCount) : AliveCount(OutAliveCount) { ++AliveCount; }
							~TrackedObject() override { --AliveCount; }
							int& AliveCount;
						};

						int Alive{ 0 };
						{
							THandle<TrackedObject> First(new TrackedObject(Alive));
							InContext.ExpectEqual(Alive, 1, "object alive while held by one handle");
							InContext.Expect(static_cast<bool>(First), "handle is valid");

							{
								THandle<TrackedObject> Second{ First };
								InContext.ExpectEqual(Alive, 1, "copying handle shares ownership");
								InContext.Expect(First == Second, "handles to same object compare equal");
							}
							InContext.ExpectEqual(Alive, 1, "destroying second handle keeps object alive");

							THandle<TrackedObject> Moved{ std::move(First) };
							InContext.Expect(!First && static_cast<bool>(Moved), "moving transfers ownership and clears source");
							InContext.ExpectEqual(Alive, 1, "move keeps refcount at 1");

							THandle<TRefCounted> BaseHandle{ Moved };
							Moved.Reset();
							InContext.ExpectEqual(Alive, 1, "base THandle<TRefCounted> keeps derived object alive");
						}
						InContext.ExpectEqual(Alive, 0, "object destroyed when last handle goes out of scope"); });
}
} // namespace game::tests
