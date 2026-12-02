#pragma once

#include "tests/framework/TestFramework.h"

namespace game
{
namespace tests
{
	// Pure C++ model, math, and container tests: require no Cocos window, OpenGL context, or running scene.
	TestSuite CreateHeadlessTests();
	// Tests of single parts of the game: stats, buffs, enemy and level data, tanks, upgrades.
	// They need the game data to be loaded (loadGameData) and run inside a running scene.
	TestSuite CreateUnitTests();

} // namespace tests
} // namespace game
