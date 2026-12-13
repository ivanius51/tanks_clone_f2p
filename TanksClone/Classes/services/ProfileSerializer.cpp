#include "services/ArtStyle.h"
#include "services/ProfileSerializer.h"

#include <algorithm>

#include "model/render/GraphicsQuality.h"
#include "model/base/JsonValue.h"
#include "model/render/TextSize.h"
#include "model/render/DisplayTypes.h"

namespace game
{

std::string ProfileSerializer::ToJson(const PlayerProfile& InProfile)
{
	model::JsonValue::Object Root;
	Root.InsertOrAssign("id", model::JsonValue(InProfile.Id.ToString()));
	Root.InsertOrAssign("name", model::JsonValue(InProfile.Name));
	Root.InsertOrAssign("coins", model::JsonValue(InProfile.Coins));
	Root.InsertOrAssign("best_score", model::JsonValue(InProfile.BestScore));
	Root.InsertOrAssign("levels_completed", model::JsonValue(InProfile.LevelsCompleted));
	Root.InsertOrAssign("difficulty", model::JsonValue(InProfile.Difficulty));
	Root.InsertOrAssign("damage_steps", model::JsonValue(InProfile.DamageSteps));

	model::JsonValue::Array Links;
	for (const ProfileLink& Link : InProfile.Links)
	{
		model::JsonValue::Object Item;
		Item.InsertOrAssign("provider", model::JsonValue(static_cast<int>(Link.Provider)));
		Item.InsertOrAssign("id", model::JsonValue(Link.Id));
		Links.PushBack(model::JsonValue(std::move(Item)));
	}
	Root.InsertOrAssign("links", model::JsonValue(std::move(Links)));

	model::JsonValue::Object Colors;
	if (InProfile.Colors.bHull)
	{
		model::JsonValue::Array Channels;
		Channels.PushBack(model::JsonValue(static_cast<int>(InProfile.Colors.Hull.R)));
		Channels.PushBack(model::JsonValue(static_cast<int>(InProfile.Colors.Hull.G)));
		Channels.PushBack(model::JsonValue(static_cast<int>(InProfile.Colors.Hull.B)));
		Colors.InsertOrAssign("hull", model::JsonValue(std::move(Channels)));
	}
	if (InProfile.Colors.bTurret)
	{
		model::JsonValue::Array Channels;
		Channels.PushBack(model::JsonValue(static_cast<int>(InProfile.Colors.Turret.R)));
		Channels.PushBack(model::JsonValue(static_cast<int>(InProfile.Colors.Turret.G)));
		Channels.PushBack(model::JsonValue(static_cast<int>(InProfile.Colors.Turret.B)));
		Colors.InsertOrAssign("turret", model::JsonValue(std::move(Channels)));
	}
	Root.InsertOrAssign("colors", model::JsonValue(std::move(Colors)));

	model::JsonValue::Object Upgrades;
	for (const auto& Upgrade : InProfile.Upgrades)
	{
		Upgrades.InsertOrAssign(Upgrade.Key.View(), model::JsonValue(Upgrade.Value));
	}
	Root.InsertOrAssign("upgrades", model::JsonValue(std::move(Upgrades)));
	model::JsonValue::Object BestScores;
	for (const auto& Best : InProfile.BestScores)
	{
		BestScores.InsertOrAssign(Best.Key.View(), model::JsonValue(Best.Value));
	}
	Root.InsertOrAssign("best_scores", model::JsonValue(std::move(BestScores)));

	model::JsonValue::Object Counters;
	for (const auto& Counter : InProfile.Counters)
	{
		Counters.InsertOrAssign(Counter.Key.View(), model::JsonValue(Counter.Value));
	}
	Root.InsertOrAssign("counters", model::JsonValue(std::move(Counters)));

	model::JsonValue::Object Achievements;
	for (const FPersistentString Id : InProfile.Achievements)
	{
		Achievements.InsertOrAssign(Id.View(), model::JsonValue(true));
	}
	Root.InsertOrAssign("achievements", model::JsonValue(std::move(Achievements)));
	Root.InsertOrAssign("difficulty", model::JsonValue(InProfile.Difficulty));

	return model::JsonValue(std::move(Root)).ToString();
}

PlayerProfile ProfileSerializer::FromJson(const model::IConfigNode& InNode, DeviceSettings* const OutSettings, const int InLevelCount)
{
	PlayerProfile Profile;
	Profile.Id = FPersistentString{ InNode.GetValueOr("id", std::string()) };
	Profile.Name = InNode.GetValueOr("name", std::string());
	Profile.Coins = InNode.GetValueOr("coins", Profile.Coins);
	Profile.BestScore = InNode.GetValueOr("best_score", Profile.BestScore);
	Profile.LevelsCompleted = InNode.GetValueOr("levels_completed", Profile.LevelsCompleted);
	Profile.Difficulty = InNode.GetValueOr("difficulty", Profile.Difficulty.c_str());
	Profile.DamageSteps = std::max(0, InNode.GetValueOr("damage_steps", 0));
	DeviceSettings LegacySettings;
	LegacySettings.bSoundEnabled = InNode.GetValueOr("sound", LegacySettings.bSoundEnabled);
	LegacySettings.FpsLimit = InNode.GetValueOr("fps", LegacySettings.FpsLimit);
	LegacySettings.bVerticalSync = InNode.GetValueOr("vsync", LegacySettings.bVerticalSync);
	const int WindowMode{ InNode.GetValueOr("window_mode", 0) };
	LegacySettings.CurrentWindowMode = WindowMode > 0 && WindowMode < static_cast<int>(EWindowMode::Count) ? static_cast<EWindowMode>(WindowMode) : EWindowMode::Windowed;
	LegacySettings.MapScale = InNode.GetValueOr("map_scale", LegacySettings.MapScale);
	LegacySettings.SquadHudMode = std::clamp(InNode.GetValueOr("squad_hud", LegacySettings.SquadHudMode), 0, 2);
	LegacySettings.JoinDuringPlay = std::clamp(InNode.GetValueOr("join_during_play", LegacySettings.JoinDuringPlay), 0, 1);
	if (InNode.Has("graphics_quality") && !InNode.Has("quality"))
	{
		// The old list started with Very Low, which is gone.
		const int OldLevel{ InNode.GetValueOr("graphics_quality", LegacySettings.GraphicsQualityLevel) };
		LegacySettings.GraphicsQualityLevel = OldLevel < 0 ? OldLevel : std::max(OldLevel - 1, 0);
	}
	LegacySettings.bBumpMapping = InNode.GetValueOr("bump_mapping", LegacySettings.bBumpMapping);
	LegacySettings.GraphicsQualityLevel = std::min(InNode.GetValueOr("quality", LegacySettings.GraphicsQualityLevel), model::GraphicsQualityCount - 1);
	if (!InNode.Has("art_style") && InNode.GetValueOr("texture_quality", 1) == 0)
	{
		LegacySettings.ArtStyle = static_cast<int32>(EArtStyle::PixelArt);
	}
	LegacySettings.ArtStyle = std::clamp(InNode.GetValueOr("art_style", LegacySettings.ArtStyle), 0, ArtStyleCount - 1);
	if (InNode.Has("window_x") && InNode.Has("window_y"))
	{
		LegacySettings.WindowPosition = PixelPoint{ InNode.GetValueOr("window_x", 0), InNode.GetValueOr("window_y", 0) };
	}
	LegacySettings.EffectsVolume = InNode.GetValueOr("effects_volume", LegacySettings.EffectsVolume);
	LegacySettings.MusicVolume = InNode.GetValueOr("music_volume", LegacySettings.MusicVolume);
	LegacySettings.AudioDevice = InNode.GetValueOr("audio_device", LegacySettings.AudioDevice);
	LegacySettings.CurrentTextSize = model::TextScales::FromIndex(InNode.GetValueOr("text_size", static_cast<int>(LegacySettings.CurrentTextSize)));

	if (!InNode.TryRead("language", LegacySettings.CurrentLanguage))
	{
		// Old profiles stored the language as a number (1 Russian, 3 Ukrainian).
		const int LegacyLanguage{ InNode.GetValueOr("language", 0) };
		LegacySettings.CurrentLanguage = LegacyLanguage == 1 ? "ru" : (LegacyLanguage == 3 ? "uk" : "");
	}
	if (OutSettings)
	{
		*OutSettings = LegacySettings;
	}

	if (const model::IConfigNode* const BestScores = InNode.FindChild("best_scores"))
	{
		for (const std::string& Id : BestScores->GetKeys())
		{
			Profile.BestScores[Id] = BestScores->GetValueOr(Id, 0);
		}
	}
	if (const model::IConfigNode* const Upgrades = InNode.FindChild("upgrades"))
	{
		for (const std::string& Id : Upgrades->GetKeys())
		{
			Profile.Upgrades[Id] = Upgrades->GetValueOr(Id, 0);
		}
	}
	if (const model::IConfigNode* const Counters = InNode.FindChild("counters"))
	{
		for (const std::string& Id : Counters->GetKeys())
		{
			Profile.Counters[Id] = Counters->GetValueOr(Id, 0);
		}
	}
	if (const model::IConfigNode* const Achievements = InNode.FindChild("achievements"))
	{
		for (const std::string& Id : Achievements->GetKeys())
		{
			Profile.Achievements.Insert(Id);
		}
	}
	Profile.Difficulty = InNode.GetValueOr("difficulty", Profile.Difficulty.c_str());
	if (const model::IConfigNode* const LevelDeaths = InNode.FindChild("level_deaths"))
	{
		// With the campaign finished the game went on playing its last level.
		const int NextLevel{ InLevelCount > 0 ? std::min(Profile.LevelsCompleted, InLevelCount - 1) : Profile.LevelsCompleted };
		const int LegacyDamage{ LevelDeaths->GetValueOr(std::to_string(NextLevel), 0) };
		Profile.DamageSteps = std::max(Profile.DamageSteps, LegacyDamage);
	}
	if (const model::IConfigNode* const Links = InNode.FindChild("links"))
	{
		for (std::size_t Index = 0; Index < Links->GetItemCount(); ++Index)
		{
			const model::IConfigNode* const LinkNode = Links->GetItem(Index);
			if (!LinkNode)
			{
				continue;
			}
			ProfileLink Link;
			const int Provider{ LinkNode->GetValueOr("provider", static_cast<int>(EProfileProvider::Other)) };
			if (Provider >= 0 && Provider <= static_cast<int>(EProfileProvider::Other))
			{
				Link.Provider = static_cast<EProfileProvider>(Provider);
			}
			Link.Id = LinkNode->GetValueOr("id", std::string());
			if (!Link.Id.empty())
			{
				Profile.Links.PushBack(std::move(Link));
			}
		}
	}
	if (const model::IConfigNode* const Colors = InNode.FindChild("colors"))
	{
		const auto ReadColor = [Colors](const char* const InName, model::Color& OutColor)
		{
			const model::IConfigNode* const Values = Colors->FindChild(InName);
			if (!Values || Values->GetItemCount() < 3)
			{
				return false;
			}
			const auto Channel = [Values](const std::size_t InIndex)
			{
				const model::IConfigNode* const Item = Values->GetItem(InIndex);
				const std::optional<double> Value{ Item ? Item->ReadNumber() : std::nullopt };
				return static_cast<std::uint8_t>(Value ? std::clamp(*Value, 0.0, 255.0) : 0.0);
			};
			OutColor = model::Color(Channel(0), Channel(1), Channel(2));
			return true;
		};
		Profile.Colors.bHull = ReadColor("hull", Profile.Colors.Hull);
		Profile.Colors.bTurret = ReadColor("turret", Profile.Colors.Turret);
	}
	return Profile;
}

std::string ProfileSerializer::SettingsToJson(const DeviceSettings& InSettings)
{
	model::JsonValue::Object Root;
	Root.InsertOrAssign("sound", model::JsonValue(InSettings.bSoundEnabled));
	Root.InsertOrAssign("fps", model::JsonValue(InSettings.FpsLimit));
	Root.InsertOrAssign("language", model::JsonValue(InSettings.CurrentLanguage));
	Root.InsertOrAssign("vsync", model::JsonValue(InSettings.bVerticalSync));
	Root.InsertOrAssign("window_mode", model::JsonValue(static_cast<int>(InSettings.CurrentWindowMode)));
	Root.InsertOrAssign("map_scale", model::JsonValue(InSettings.MapScale));
	Root.InsertOrAssign("squad_hud", model::JsonValue(InSettings.SquadHudMode));
	Root.InsertOrAssign("join_during_play", model::JsonValue(InSettings.JoinDuringPlay));
	Root.InsertOrAssign("art_style", model::JsonValue(InSettings.ArtStyle));
	Root.InsertOrAssign("quality", model::JsonValue(InSettings.GraphicsQualityLevel));
	Root.InsertOrAssign("bump_mapping", model::JsonValue(InSettings.bBumpMapping));
	if (InSettings.WindowPosition)
	{
		Root.InsertOrAssign("window_x", model::JsonValue(InSettings.WindowPosition.Get().X));
		Root.InsertOrAssign("window_y", model::JsonValue(InSettings.WindowPosition.Get().Y));
	}
	Root.InsertOrAssign("effects_volume", model::JsonValue(InSettings.EffectsVolume));
	Root.InsertOrAssign("music_volume", model::JsonValue(InSettings.MusicVolume));
	Root.InsertOrAssign("audio_device", model::JsonValue(InSettings.AudioDevice));
	Root.InsertOrAssign("text_size", model::JsonValue(static_cast<int>(InSettings.CurrentTextSize)));
	return model::JsonValue(std::move(Root)).ToString();
}

DeviceSettings ProfileSerializer::SettingsFromJson(const model::IConfigNode& InNode)
{
	DeviceSettings Result;
	ProfileSerializer::FromJson(InNode, &Result);
	return Result;
}

} // namespace game
