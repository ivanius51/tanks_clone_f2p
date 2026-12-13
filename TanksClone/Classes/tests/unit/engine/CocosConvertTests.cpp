#include "tests/unit/engine/CocosConvertTests.h"

#include "cocos2d.h"

#include "model/base/MathTypes.h"
#include "tests/framework/TestFramework.h"
#include "ui/CocosConvert.h"

namespace game::tests
{
using namespace model;

void AddCocosConvertTests(TestSuite& InSuite)
{
	InSuite.Add("CocosConvert: model types round-trip through cocos2d types", [](TestContext& InContext)
		{
			const Vec2f Point(12.5f, -3.0f);
			InContext.Expect(view::cocos::FromCocos(view::cocos::ToCocos(Point)) == Point, "Vec2f");
			const RectF Box(1.0f, 2.0f, 3.0f, 4.0f);
			InContext.Expect(view::cocos::FromCocos(view::cocos::ToCocos(Box)) == Box, "RectF");
			const cocos2d::Rect CocosBox{ view::cocos::ToCocos(Box) };
			InContext.Expect(CocosBox.containsPoint(cocos2d::Vec2(4.0f, 6.0f)) == Box.Contains(Vec2f(4.0f, 6.0f)), "same edge rule as cocos2d");
			const Color Tint(10, 20, 30, 40);
			InContext.Expect(view::cocos::FromCocos(view::cocos::ToCocos(Tint)) == Tint, "Color"); });
}
} // namespace game::tests
