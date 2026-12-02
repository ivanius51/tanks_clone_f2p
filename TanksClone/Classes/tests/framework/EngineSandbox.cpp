#include "tests/framework/EngineSandbox.h"

#include "cocos2d.h"

namespace game::tests
{
cocos2d::Node* GetSandbox(const TestContext& InContext)
{
	return static_cast<cocos2d::Node*>(InContext.GetSandboxHandle());
}

TArray<TestResult> RunInSandbox(const TestSuite& InSuite, cocos2d::Node* const InSandbox)
{
	return InSuite.Run(InSandbox, [InSandbox]()
		{
			InSandbox->removeAllChildren();
		});
}
} // namespace game::tests
