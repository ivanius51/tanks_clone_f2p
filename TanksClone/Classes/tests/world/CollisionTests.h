#pragma once

namespace game::tests
{
class TestSuite;
}

namespace game
{
namespace tests
{

	// Unit tests of the engine-free collision math and the wall body.
	void AddCollisionTests(TestSuite& InSuite);

} // namespace tests
} // namespace game
