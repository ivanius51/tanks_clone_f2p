#pragma once

namespace game::tests
{
class TestSuite;
}

namespace game
{
namespace tests
{

	// Unit tests of the editor dock layout and the map viewport (engine-free model).
	void AddEditorLayoutTests(TestSuite& InSuite);

} // namespace tests
} // namespace game
