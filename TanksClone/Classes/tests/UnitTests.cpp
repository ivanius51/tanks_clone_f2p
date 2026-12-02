#include "ports/ILogSink.h"
#include "tests/UnitTests.h"

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#endif

#include "tests/unit/CocosConvertTests.h"
#include "tests/unit/MathTests.h"
#include "tests/unit/AiTests.h"
#include "tests/unit/ObjectCastTests.h"
#include "tests/unit/StatsTests.h"
#include "tests/unit/BuffTests.h"
#include "tests/unit/MovementHeadlessTests.h"
#include "tests/unit/DataHeadlessTests.h"
#include "tests/unit/InputActionHeadlessTests.h"
#include "tests/unit/DepthLookHeadlessTests.h"
#include "tests/unit/ResourceIdHeadlessTests.h"
#include "tests/unit/TankHeadlessTests.h"
#include "tests/unit/TurnHeadlessTests.h"
#include "tests/unit/WidgetLayoutHeadlessTests.h"
#include "tests/unit/DataTests.h"
#include "tests/unit/TankTests.h"
#include "tests/unit/ContainerTests.h"
#include "tests/unit/ResourceTests.h"
#include "tests/unit/WallTests.h"
#include "tests/unit/WeaponTests.h"
#include "tests/unit/UpgradeTreeTests.h"
#include "tests/unit/TurnTests.h"
#include "tests/unit/DepthLookTests.h"
#include "tests/unit/NewWeaponTests.h"
#include "tests/unit/MovementTests.h"
#include "tests/unit/EditorTests.h"
#include "tests/unit/InputActionTests.h"
#include "tests/unit/WidgetLayoutTests.h"
#include "tests/unit/UiStyleTests.h"
#include "tests/unit/ResourceIdTests.h"
#include "tests/unit/GameContextTests.h"
#include "tests/unit/PortTests.h"

#include "tests/TileMergeTests.h"
#include "tests/CollisionTests.h"
#include "tests/EditorHistoryTests.h"
#include "tests/EditorLayoutTests.h"
#include "tests/EditorLibraryTests.h"
#include "tests/EditorToolsTests.h"

//PRAGMA_DISABLE_OPTIMIZATION

namespace game
{
namespace tests
{
	TestSuite CreateHeadlessTests()
	{
		TestSuite Suite;

		AddMathTests(Suite);
		AddBuffTests(Suite);
		AddContainerTests(Suite);
		AddGameContextTests(Suite);
		AddStatsTests(Suite);
		AddUiStyleTests(Suite);
		AddUpgradeTreeTests(Suite);

		AddAiTests(Suite);
		AddMovementHeadlessTests(Suite);
		AddDataHeadlessTests(Suite);
		AddInputActionHeadlessTests(Suite);
		AddDepthLookHeadlessTests(Suite);
		AddResourceIdHeadlessTests(Suite);
		AddTankHeadlessTests(Suite);
		AddTurnHeadlessTests(Suite);
		AddWidgetLayoutHeadlessTests(Suite);

		return Suite;
	}

	TestSuite CreateUnitTests()
	{
		TestSuite Suite;

		AddDataTests(Suite);
		AddResourceTests(Suite);

		AddTankTests(Suite);
		AddWallTests(Suite);
		AddWeaponTests(Suite);
		AddMovementTests(Suite);
		AddTurnTests(Suite);

		AddNewWeaponTests(Suite);
		AddDepthLookTests(Suite);

		AddCocosConvertTests(Suite);
		AddObjectCastTests(Suite);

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

//PRAGMA_ENABLE_OPTIMIZATION