#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <optional>
#include <utility>

#include "ports/IAudioOutput.h"
#include "ports/IStorage.h"
#include "templates/TFunction.h"
#include "templates/TStoredString.h"
#include "game/LevelLoader.h"
#include "templates/TContainers.h"

namespace game
{
class Tank;
class Wall;
namespace model
{
	class ResourceId;
	enum class ResourceKind;
}
}

namespace cocos2d
{
class Vec2;
class Rect;
}

namespace game::tests
{

TArray<int> GLifetimeLog;

template <int TId>
class LoggedManager
{
public:
	LoggedManager()
	{
		GLifetimeLog.PushBack(TId);
	}

	~LoggedManager()
	{
		GLifetimeLog.PushBack(-TId);
	}
};

// The example of docs/DATA_DRIVEN_PLAN.md, section 3.2, plus the error cases.
constexpr const char* TestInputConfig = R"({
	"contexts": {
		"menu": { "ui_up": [ { "key": "w" } ], "ui_back": [ { "key": "escape" } ], "ui_confirm": [ { "key": "space" } ] },
		"gameplay": {
			"move_up": [ { "key": "up" }, { "key": "W" } ],
			"fire": [ { "key": "space" }, { "pad": "a" } ],
			"ability_1": [ { "key": "e" } ],
			"switch_weapon": [ { "key": "e" }, { "key": "q" } ],
			"pause": [ { "key": "escape" }, { "pad": "start", "player": 2 } ],
			"jump": [ { "key": "j" } ],
			"move_down": [ { "key": "nonsense" }, { "key": "s" } ]
		}
	},
	"debug": { "toggle_stats": [ { "key": "f3" } ] }
})";

model::InputButton KeyButton(const model::Key InKey)
{
	return model::InputButton::FromKey(InKey);
}
/** An audio port that only records what it is asked to do. */
class FakeAudioOutput final : public ports::IAudioOutput
{
public:
	void Play(const std::string& InPath, const float InVolume) override { Played.EmplaceBack(InPath, InVolume); }
	void StopAll() override { ++StopCount; }
	void Preload(const std::string& InPath, const TFunction<void(bool)>& InDone) override
	{
		Preloaded.PushBack(InPath);
		if (InDone)
		{
			InDone(true);
		}
	}
	void Unload(const std::string& InPath) override { Unloaded.PushBack(InPath); }

	TArray<std::pair<std::string, float>> Played;
	TArray<std::string> Preloaded;
	TArray<std::string> Unloaded;
	int StopCount = 0;
};

/** A storage port that keeps its files in memory. */
class FakeStorage final : public ports::IStorage
{
public:
	bool Exists(const std::string& InName) const override { return Files.Find(InName) != nullptr; }
	std::optional<std::string> ReadText(const std::string& InName) const override
	{
		auto* const FileIt = Files.Find(InName);
		return FileIt ? std::optional<std::string>(*FileIt) : std::nullopt;
	}
	bool WriteText(const std::string& InName, const std::string& InText) override
	{
		Files[InName] = InText;
		return true;
	}

	TMap<FPersistentString, std::string> Files;
};

/** A small data type that reads itself, for the IConfigNode tests. */
struct TestWaveDef
{
	int Count = 0;
	float Delay = 0.0f;

	bool FromConfig(const model::IConfigNode& InNode)
	{
		Count = InNode.GetInt("count");
		Delay = InNode.GetValueOr("delay", 0.0f);
		return true;
	}
};

std::string PathOf(const model::ResourceId& InId, model::ResourceKind InKind);
std::string PlayerTankPath();
Tank* CreateTank(TestContext& InContext, const std::string& InConfig);
Tank* CreateTankAt(TestContext& InContext, const std::string& InConfig, const cocos2d::Vec2& InPosition);
Wall* CreateWall(TestContext& InContext, const std::string& InConfig, const cocos2d::Vec2& InPosition);
cocos2d::Rect CellsRect(const Wall& InWall, const float InLeft, const float InBottom, const float InRight, const float InTop);
float OverlapArea(const Tank& InFirst, const Tank& InSecond);
void CheckChippedWallCells(TestContext& InContext);
void Advance(float InSeconds);
int CountBullets();
Tank* CreateArmedPlayer(TestContext& InContext, std::string_view InWeaponId);

BuffDef MakeBuff(std::string_view InId, float InDuration);
LevelData ValidLevel();

bool HasFrame(const std::string& InFrame);
bool Contains(const TArray<std::string>& InList, std::string_view InItem);
TArray<std::string> FramesOf(const std::string& InConfigId);
void ExpectFrames(TestContext& InContext, const TArray<std::string>& InFrames, const std::string& InWhere);
} // namespace game::tests
