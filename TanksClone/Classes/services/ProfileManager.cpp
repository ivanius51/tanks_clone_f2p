#include "services/ArtStyle.h"
#include "services/ProfileManager.h"

#include "scenes/TypedScene.h"

#include "core/GameContext.h"
#include "core/JsonConfigNode.h"
#include "model/base/Log.h"
#include "ports/IStorage.h"
#include "services/AudioManager.h"
#include "services/MusicManager.h"
#include "services/ProfileSerializer.h"
#include "services/ResourceManager.h"
#include "model/render/TextSize.h"
#include "services/DisplaySettings.h"

namespace game
{

namespace
{
	constexpr const char* ProfileFile = "profile.json";
}

PlayerProfile& ProfileManager::Get()
{
	return Profile;
}

const PlayerProfile& ProfileManager::Get() const
{
	return Profile;
}

void ProfileManager::Load()
{
	Profile = PlayerProfile();

	const std::optional<std::string> Text = GameContext::Get().GetStorage().ReadText(ProfileFile);
	if (!Text)
	{
		return;
	}
	bool bOk = false;
	const auto Root{ JsonConfigNode::Parse(*Text, ProfileFile, &bOk) };
	if (bOk)
	{
		Profile = ProfileSerializer::FromJson(*Root);
	}
}

void ProfileManager::BeginOverride(const std::string& InDifficulty, const TArray<std::pair<std::string, int>>& InUpgrades, const int InLevel, const int InDeaths)
{
	if (Overrides++ == 0)
	{
		Own = Profile;
	}
	Profile.Difficulty = InDifficulty;
	Profile.Upgrades.Clear();
	for (const auto& Upgrade : InUpgrades)
	{
		Profile.Upgrades[Upgrade.first] = Upgrade.second;
	}
	Profile.LevelDeaths.Remove(InLevel);
	if (InDeaths > 0)
	{
		Profile.LevelDeaths[InLevel] = InDeaths;
	}
}

void ProfileManager::EndOverride()
{
	if (Overrides > 0 && --Overrides == 0)
	{
		Profile.Difficulty = Own.Difficulty;
		Profile.Upgrades = Own.Upgrades;
		Profile.LevelDeaths = Own.LevelDeaths;
	}
}

void ProfileManager::Save() const
{
	PlayerProfile Written = Profile;
	if (Overrides > 0)
	{
		Written.Difficulty = Own.Difficulty;
		Written.Upgrades = Own.Upgrades;
		Written.LevelDeaths = Own.LevelDeaths;
	}
	if (!GameContext::Get().GetStorage().WriteText(ProfileFile, ProfileSerializer::ToJson(Written)))
	{
		model::Log::Error("ProfileManager: could not save %s", ProfileFile);
	}
}

void ProfileManager::ResetProgress()
{
	PlayerProfile Fresh;
	Fresh.CurrentLanguage = Profile.CurrentLanguage;
	Fresh.bSoundEnabled = Profile.bSoundEnabled;
	Fresh.FpsLimit = Profile.FpsLimit;
	Fresh.bVerticalSync = Profile.bVerticalSync;
	Fresh.CurrentWindowMode = Profile.CurrentWindowMode;
	Fresh.MapScale = Profile.MapScale;
	Fresh.ArtStyle = Profile.ArtStyle;
	Fresh.GraphicsQualityLevel = Profile.GraphicsQualityLevel;
	Fresh.bBumpMapping = Profile.bBumpMapping;
	Fresh.WindowPosition = Profile.WindowPosition;
	Fresh.EffectsVolume = Profile.EffectsVolume;
	Fresh.MusicVolume = Profile.MusicVolume;
	Fresh.AudioDevice = Profile.AudioDevice;
	Profile = Fresh;
}

bool ProfileManager::HasProgress() const
{
	return Profile.LevelsCompleted > 0 || Profile.Coins > 0 || !Profile.Upgrades.IsEmpty() || !Profile.Counters.IsEmpty();
}

void ProfileManager::ApplySettings() const
{
	GameContext::Get<StringsManager>().SetLanguage(Profile.CurrentLanguage);
	GameContext::Get<AudioManager>().SetEnabled(Profile.bSoundEnabled);
	GameContext::Get<AudioManager>().SetVolume(Profile.EffectsVolume / 100.0f);
	GameContext::Get<AudioManager>().SetDevice(Profile.AudioDevice);
	GameContext::Get<MusicManager>().SetVolume(Profile.MusicVolume / 100.0f);
	SetVerticalSyncEnabled(Profile.bVerticalSync);
	GameContext::Get<ResourceManager>().SetSmoothPixels(GetArtStyleDef(Profile.ArtStyle).bSmooth);
	ApplyTextureSettings();
}

void ProfileManager::ApplyTextureSettings() const
{
	// Sprites made before a swap keep the old frame offsets, so the set never changes while a level or the editor is open.
	const cocos2d::Scene* const Running = cocos2d::Director::getInstance()->getRunningScene();
	using view::cocos::SceneKind;
	if (Running && (Running->getTag() == view::cocos::TypedScene<SceneKind::Game>::SceneTag(SceneKind::Game)
		|| Running->getTag() == view::cocos::TypedScene<SceneKind::Editor>::SceneTag(SceneKind::Editor)))
	{
		return;
	}
	ApplyTextureQualitySetting(static_cast<int>(GetArtStyleDef(Profile.ArtStyle).Textures));
}

void ProfileManager::ApplyWindowSettings() const
{
	ApplyWindowMode(Profile.CurrentWindowMode, Profile.WindowPosition);
}

void ProfileManager::RememberWindowMoves()
{
	WatchWindowMoves([this](const PixelPoint InPosition)
	{
		if (Profile.CurrentWindowMode != EWindowMode::Windowed)
		{
			return;
		}
		Profile.WindowPosition = InPosition;
		Save();
	});
}

PlayerProfile::PlayerProfile()
{
	ResetToDefaults();
}

void PlayerProfile::ResetToDefaults()
{
	Coins = 0;
	BestScore = 0;
	BestScores.Clear();
	LevelsCompleted = 0;
	Upgrades.Clear();
	Counters.Clear();
	Achievements.Clear();
	Difficulty = "normal";
	LevelDeaths.Clear();
	CurrentLanguage = std::string(GameContext::Get<StringsManager>().GetDefaultLanguageId().View());
	bSoundEnabled = true;
	FpsLimit = 60;
	bVerticalSync = true;
	CurrentWindowMode = EWindowMode::Windowed;
	MapScale = 100;
	WindowPosition.Reset();
	ArtStyle = static_cast<int32>(EArtStyle::Look3D);
	GraphicsQualityLevel = -1;
	bBumpMapping = true;
	EffectsVolume = 100;
	MusicVolume = 60;
	AudioDevice.clear();
	CurrentTextSize = model::ETextSize::Small;
}

} // namespace game
