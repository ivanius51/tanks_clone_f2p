#include "ports/ILogSink.h"
#include "tests/UnitTests.h"

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#endif

#include "tests/unit/engine/CocosConvertTests.h"
#include "tests/unit/headless/ForestPlacementTests.h"
#include "tests/unit/headless/MathTests.h"
#include "tests/unit/headless/MotionTests.h"
#include "tests/unit/headless/ReplayTests.h"
#include "tests/unit/headless/AiTests.h"
#include "tests/unit/headless/UtilityTableTests.h"
#include "tests/unit/headless/OverlapTests.h"
#include "tests/unit/headless/AttachmentTests.h"
#include "tests/unit/headless/TimeTests.h"
#include "tests/unit/engine/ObjectCastTests.h"
#include "tests/unit/headless/ObjectsFactoryTests.h"
#include "tests/unit/engine/ReplayLevelTests.h"
#include "tests/unit/headless/StatsTests.h"
#include "tests/unit/headless/BuffTests.h"
#include "tests/unit/headless/MovementHeadlessTests.h"
#include "tests/unit/headless/DataHeadlessTests.h"
#include "tests/unit/headless/InputActionHeadlessTests.h"
#include "tests/unit/headless/DeviceRoutingHeadlessTests.h"
#include "tests/unit/headless/SdlPadHeadlessTests.h"
#include "tests/unit/headless/DepthLookHeadlessTests.h"
#include "tests/unit/headless/ResourceIdHeadlessTests.h"
#include "tests/unit/headless/TankHeadlessTests.h"
#include "tests/unit/headless/TurnHeadlessTests.h"
#include "tests/unit/headless/ObjectCastHeadlessTests.h"
#include "tests/unit/headless/EditorHeadlessTests.h"
#include "tests/unit/headless/NewWeaponHeadlessTests.h"
#include "tests/unit/headless/TankObjectHeadlessTests.h"
#include "tests/unit/headless/WeaponHeadlessTests.h"
#include "tests/unit/headless/WallHeadlessTests.h"
#include "tests/unit/headless/TurnTankHeadlessTests.h"
#include "tests/unit/headless/MovementTankHeadlessTests.h"
#include "tests/unit/headless/ReplayLevelHeadlessTests.h"
#include "tests/unit/headless/WidgetLayoutHeadlessTests.h"
#include "tests/unit/engine/DataTests.h"
#include "tests/unit/engine/TankTests.h"
#include "tests/unit/headless/ContainerTests.h"
#include "tests/unit/engine/ResourceTests.h"
#include "tests/unit/engine/WallTests.h"
#include "tests/unit/headless/UpgradeTreeTests.h"
#include "tests/unit/engine/TurnTests.h"
#include "tests/unit/engine/DepthLookTests.h"
#include "tests/unit/engine/NewWeaponTests.h"
#include "tests/unit/engine/MovementTests.h"
#include "tests/unit/engine/EditorTests.h"
#include "tests/unit/engine/InputActionTests.h"
#include "tests/unit/engine/WidgetLayoutTests.h"
#include "tests/unit/headless/UiStyleTests.h"
#include "tests/unit/engine/ResourceIdTests.h"
#include "tests/unit/headless/GameContextTests.h"
#include "tests/unit/engine/PortTests.h"

#include "tests/world/TileMergeTests.h"
#include "tests/world/CollisionTests.h"
#include "tests/editor/EditorHistoryTests.h"
#include "tests/editor/EditorLayoutTests.h"
#include "tests/editor/EditorLibraryTests.h"
#include "tests/editor/EditorToolsTests.h"

// PRAGMA_DISABLE_OPTIMIZATION

namespace game
{
namespace tests
{
	TestSuite CreateHeadlessTests()
	{
		TestSuite Suite;

		AddMathTests(Suite);
		AddReplayTests(Suite);
		AddMotionTests(Suite);
		AddForestPlacementTests(Suite);
		AddBuffTests(Suite);
		AddContainerTests(Suite);
		AddGameContextTests(Suite);
		AddStatsTests(Suite);
		AddUiStyleTests(Suite);
		AddUpgradeTreeTests(Suite);

		AddAiTests(Suite);
		AddUtilityTableTests(Suite);
		AddTimeTests(Suite);
		AddAttachmentTests(Suite);
		AddOverlapTests(Suite);
		AddMovementHeadlessTests(Suite);
		AddDataHeadlessTests(Suite);
		AddInputActionHeadlessTests(Suite);
		AddDeviceRoutingHeadlessTests(Suite);
		AddSdlPadHeadlessTests(Suite);
		AddDepthLookHeadlessTests(Suite);
		AddResourceIdHeadlessTests(Suite);
		AddTankHeadlessTests(Suite);
		AddTurnHeadlessTests(Suite);
		AddWidgetLayoutHeadlessTests(Suite);
		AddReplayLevelHeadlessTests(Suite);
		AddMovementTankHeadlessTests(Suite);
		AddObjectCastHeadlessTests(Suite);
		AddObjectsFactoryTests(Suite);
		AddEditorHeadlessTests(Suite);
		AddNewWeaponHeadlessTests(Suite);
		AddTankObjectHeadlessTests(Suite);
		AddWeaponHeadlessTests(Suite);
		AddWallHeadlessTests(Suite);
		AddTurnTankHeadlessTests(Suite);

		return Suite;
	}

	TestSuite CreateUnitTests()
	{
		TestSuite Suite;

		AddDataTests(Suite);
		AddResourceTests(Suite);

		AddTankTests(Suite);
		AddWallTests(Suite);
		AddMovementTests(Suite);
		AddTurnTests(Suite);

		AddNewWeaponTests(Suite);
		AddDepthLookTests(Suite);

		AddCocosConvertTests(Suite);
		AddObjectCastTests(Suite);
		AddReplayLevelTests(Suite);

		AddInputActionTests(Suite);
		AddWidgetLayoutTests(Suite);

		AddResourceIdTests(Suite);
		AddPortTests(Suite);

		AddTileMergeTests(Suite);
		AddCollisionTests(Suite);

		AddEditorTests(Suite);
		AddEditorHistoryTests(Suite);
		AddEditorLayoutTests(Suite);
		AddEditorLibraryTests(Suite);
		AddEditorToolsTests(Suite);

		return Suite;
	}

} // namespace tests
} // namespace game

// PRAGMA_ENABLE_OPTIMIZATION