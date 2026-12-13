#pragma once

namespace game::tests
{
class TestSuite;
}

namespace game
{
namespace tests
{

	// Unit tests of the editor document, commands and undo/redo history (engine-free model).
	void AddEditorHistoryTests(TestSuite& InSuite);

} // namespace tests
} // namespace game
