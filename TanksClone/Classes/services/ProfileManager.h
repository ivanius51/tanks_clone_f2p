#pragma once

#include <map>
#include <optional>
#include <string>

#include "templates/TFunction.h"
#include "Structs/PixelPoint.h"
#include "services/StringsManager.h"
#include "templates/TContainers.h"
#include "templates/TTemplateHelper.h"

namespace game
{
// Forward declarations
enum class EWindowMode;
namespace model
{
	enum class ETextSize;
}
/** Everything that is remembered between runs. */
struct PlayerProfile
{
	int32 Coins;
	int32 BestScore;
	TMap<FPersistentString, int32> BestScores;
	int32 LevelsCompleted;
	TMap<FPersistentString, int32> Upgrades;
	TMap<FPersistentString, int32> Counters;
	TSet<FPersistentString> Achievements;
	std::string Difficulty;
	TMap<int32, int32> LevelDeaths;
	std::string CurrentLanguage;
	bool bSoundEnabled;
	int32 FpsLimit;
	bool bVerticalSync;
	EWindowMode CurrentWindowMode;
	int32 MapScale;
	/** How the allies of a team show on the battlefield: 0 bars under each tank, 1 chips in the corner, 2 off. */
	int32 SquadHudMode;
	/** Settings > Join during play: 0 off, 1 on. */
	int32 JoinDuringPlay;
	TOptional<PixelPoint> WindowPosition;
	/** EArtStyle as a number. */
	int32 ArtStyle;
	/** GraphicsQuality as a number; -1 until the first-run benchmark or the player picks one. */
	int32 GraphicsQualityLevel;
	/** False switches the bump (normal map) lighting off whatever the quality level says. */
	bool bBumpMapping;
	int32 EffectsVolume;
	int32 MusicVolume;
	std::string AudioDevice;
	model::ETextSize CurrentTextSize;

	PlayerProfile();

	void ResetToDefaults();
};

/** Loads and saves the player profile (the file "profile.json" of the storage port). */
class ProfileManager
{
public:
	ProfileManager() = default;
	~ProfileManager() = default;
	ProfileManager(const ProfileManager&) = delete;
	ProfileManager& operator=(const ProfileManager&) = delete;

	PlayerProfile& Get();
	const PlayerProfile& Get() const;

	void Load();
	void Save() const;

	/**
	 * A replay plays with the difficulty, upgrades and deaths it was recorded with. Save() keeps writing the player's own
	 * until the last EndOverride puts them back.
	 */
	void BeginOverride(const std::string& InDifficulty, const TArray<std::pair<std::string, int>>& InUpgrades, int InLevel, int InDeaths);
	void EndOverride();

	void ResetProgress();
	bool HasProgress() const;

	void ApplySettings() const;
	void ApplyTextureSettings() const;
	/** Asks the view whether sprites on screen still use the current textures; they are not swapped then. */
	void SetTexturesInUseCheck(const TFunction<bool()>& InCheck) { TexturesInUse = InCheck; }
	void ApplyWindowSettings() const;
	void RememberWindowMoves();

private:
	TFunction<bool()> TexturesInUse;
	PlayerProfile Profile;
	PlayerProfile Own;
	int Overrides = 0;
};
} // namespace game
