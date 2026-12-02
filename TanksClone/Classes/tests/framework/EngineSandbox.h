#pragma once

#include "tests/framework/TestFramework.h"

namespace cocos2d
{
class Node;
} // namespace cocos2d

namespace game::tests
{
/** The running node a test may add objects to; it is emptied after every test. */
cocos2d::Node* GetSandbox(const TestContext& InContext);

/** Runs a suite with InSandbox as the context sandbox and empties it after each test. */
TArray<TestResult> RunInSandbox(const TestSuite& InSuite, cocos2d::Node* InSandbox);
} // namespace game::tests
