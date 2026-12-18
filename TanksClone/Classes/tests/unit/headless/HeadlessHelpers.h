#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "game/level/LevelLoader.h"
#include "game/components/Buff.h"
#include "model/base/ConfigNode.h"
#include "model/input/InputTypes.h"
#include "ports/IAudioOutput.h"
#include "ports/IStorage.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "templates/TStoredString.h"

namespace game::tests
{

inline TArray<int> GLifetimeLog;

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

// An input config like Resources/configs/input/input.json, plus the error cases.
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

inline model::InputButton KeyButton(const model::Key InKey)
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
	int StopCount{ 0 };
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
	int Count{ 0 };
	float Delay{ 0.0f };

	bool FromConfig(const model::IConfigNode& InNode)
	{
		Count = InNode.GetInt("count");
		Delay = InNode.GetValueOr("delay", 0.0f);
		return true;
	}
};

model::BuffDef MakeBuff(std::string_view InId, float InDuration);
LevelData ValidLevel();
bool Contains(const TArray<std::string>& InList, std::string_view InItem);
} // namespace game::tests
