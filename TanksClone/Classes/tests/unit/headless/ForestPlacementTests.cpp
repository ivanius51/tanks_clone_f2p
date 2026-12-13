#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/ForestPlacementTests.h"

#include <cmath>

#include "model/tilemerge/ForestPlacement.h"
#include "tests/framework/TestFramework.h"

namespace game::tests
{
namespace
{
	TArray<std::uint8_t> Block(const int InColumns, const int InRows, const int InFirst, const int InEnd)
	{
		TArray<std::uint8_t> Forest;
		Forest.Resize(static_cast<std::size_t>(InColumns) * static_cast<std::size_t>(InRows), 0);
		for (int Row = InFirst; Row < InEnd; ++Row)
		{
			for (int Column = InFirst; Column < InEnd; ++Column)
			{
				Forest[static_cast<std::size_t>(Row) * static_cast<std::size_t>(InColumns) + static_cast<std::size_t>(Column)] = 1;
			}
		}
		return Forest;
	}
}

void AddForestPlacementTests(TestSuite& InSuite)
{
	InSuite.Add("ForestPlacement: clumps stand on the south edge of a forest and repeat for the same seed", [](TestContext& InContext)
		{
			const TArray<std::uint8_t> Forest{ Block(12, 12, 3, 9) };
			const TArray<model::ForestSprite> First{ model::ForestPlacement::Place(12, 12, Forest, {}, 5u, 6, 1.0f) };
			const TArray<model::ForestSprite> Again{ model::ForestPlacement::Place(12, 12, Forest, {}, 5u, 6, 1.0f) };
			const TArray<model::ForestSprite> Other{ model::ForestPlacement::Place(12, 12, Forest, {}, 6u, 6, 1.0f) };
			InContext.ExpectEqual(static_cast<int>(First.Size()), 6, "every cell on the south edge of a 6x6 forest gets a clump at full density");
			InContext.ExpectEqual(static_cast<int>(Again.Size()), static_cast<int>(First.Size()), "the same seed gives the same count");
			bool bSame{ First.Size() == Again.Size() };
			bool bDiffers{ false };
			for (std::size_t Index = 0; Index < First.Size() && bSame; ++Index)
			{
				bSame = First[Index].Column == Again[Index].Column && First[Index].Row == Again[Index].Row && First[Index].Variant == Again[Index].Variant;
			}
			for (std::size_t Index = 0; Index < First.Size() && Index < Other.Size(); ++Index)
			{
				bDiffers = bDiffers || First[Index].Column != Other[Index].Column || First[Index].Variant != Other[Index].Variant;
			}
			InContext.Expect(bSame, "the same seed gives the same clumps");
			InContext.Expect(bDiffers, "another seed gives other clumps");
			for (const model::ForestSprite& Sprite : First)
			{
				InContext.Expect(Sprite.Column >= 3.0f && Sprite.Column <= 9.0f, "a clump stands within the width of the forest");
				InContext.Expect(Sprite.Row >= 8.0f && Sprite.Row <= 9.0f, "the base of a clump stands on the last forest row, not on the open ground");
				InContext.Expect(Sprite.Variant >= 0 && Sprite.Variant < 6, "the picture index is in range");
			} });

	InSuite.Add("ForestPlacement: clumps keep away from walls and other objects", [](TestContext& InContext)
		{
			TArray<std::uint8_t> Blocked;
			Blocked.Resize(144, 0);
			Blocked[static_cast<std::size_t>(7) * 12 + 5] = 1;
			const TArray<model::ForestSprite> Placed{ model::ForestPlacement::Place(12, 12, Block(12, 12, 3, 9), Blocked, 5u, 6, 1.0f) };
			InContext.ExpectEqual(static_cast<int>(Placed.Size()), 3, "a wall one row above the edge removes the clumps in its three columns");
			for (const model::ForestSprite& Sprite : Placed)
			{
				InContext.Expect(Sprite.Column < 4.0f || Sprite.Column > 7.0f, "no clump stands under the wall");
			} });

	InSuite.Add("ForestPlacement: the map border is not an edge, and no density means no clumps", [](TestContext& InContext)
		{
			TArray<std::uint8_t> Whole;
			Whole.Resize(16, 1);
			InContext.ExpectEqual(static_cast<int>(model::ForestPlacement::Place(4, 4, Whole, {}, 1u, 3, 1.0f).Size()), 0, "a forest filling the map has no edge");
			InContext.ExpectEqual(static_cast<int>(model::ForestPlacement::Place(12, 12, Block(12, 12, 3, 9), {}, 1u, 3, 0.0f).Size()), 0, "zero density places nothing");
			InContext.ExpectEqual(static_cast<int>(model::ForestPlacement::Place(12, 12, Block(12, 12, 3, 9), {}, 1u, 0, 1.0f).Size()), 0, "no pictures places nothing"); });
}
} // namespace game::tests
