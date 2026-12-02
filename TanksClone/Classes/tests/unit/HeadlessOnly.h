#pragma once

// Fails compilation immediately if any header or test references cocos2d
#if defined(__clang__) || defined(__GNUC__)
#pragma GCC poison cocos2d
#else
#define cocos2d DO_NOT_USE_COCOS2D_IN_HEADLESS_TESTS
#endif
