#pragma once

#if defined(__clang__)
#define PRAGMA_DISABLE_OPTIMIZATION _Pragma("clang optimize off")
#define PRAGMA_ENABLE_OPTIMIZATION _Pragma("clang optimize on")
#elif defined(_MSC_VER)
#define PRAGMA_DISABLE_OPTIMIZATION __pragma(optimize("", off))
#define PRAGMA_ENABLE_OPTIMIZATION __pragma(optimize("", on))
#elif defined(__GNUC__)
#define PRAGMA_DISABLE_OPTIMIZATION _Pragma("GCC push_options") _Pragma("GCC optimize(\"O0\")")
#define PRAGMA_ENABLE_OPTIMIZATION _Pragma("GCC pop_options")
#else
#define PRAGMA_DISABLE_OPTIMIZATION
#define PRAGMA_ENABLE_OPTIMIZATION
#endif


#include "templates/TStoredString.h"

namespace game
{
constexpr const char* SPlayerName = "PLAYER";
constexpr const char* SAllyName = "ALLY";

constexpr const char* SResourcesConfig = "configs/resources.json";
constexpr const char* SLoadingConfig = "configs/platform/loading.json";
constexpr const char* SConfigsFolder = "configs/";

inline const FPersistentString PlayerName(SPlayerName);
inline const FPersistentString AllyName(SAllyName);
inline const FPersistentString ResourcesConfig(SResourcesConfig);
inline const FPersistentString LoadingConfig(SLoadingConfig);
inline const FPersistentString ConfigsFolder(SConfigsFolder);

constexpr float TileSize{ 64.0f };
constexpr int GridColumns{ 16 };
constexpr int GridRows{ 11 };
constexpr int MinMapSide{ 3 };
constexpr int MaxMapSide{ 256 };
constexpr float BottomHudHeight{ 112.0f };
constexpr float TopHudHeight{ 48.0f };

constexpr float DesignWidth{ TileSize * GridColumns };
constexpr float DesignHeight{ TileSize * GridRows + TopHudHeight + BottomHudHeight };

} // namespace game
