#pragma once

#include <map>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "templates/TFunction.h"
#include "Structs/PixelPoint.h"
#include "templates/TContainers.h"
#include "templates/TTemplateHelper.h"
#include "model/player/SeatLoadout.h"
#include "model/progression/RunPayout.h"
#include "model/render/TankColors.h"

namespace game::ports
{
class IStorage;
}

namespace game
{
// Forward declarations
enum class EWindowMode;
namespace model
{
	enum class ETextSize;
}
enum class EProfileProvider
{
	Steam,
	Epic,
	Other
};

struct ProfileLink
{
	EProfileProvider Provider{ EProfileProvider::Other };
	std::string Id;
};

/** Machine-wide settings, independent from the local players' progression. */
struct DeviceSettings
{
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

	DeviceSettings();
	void ResetToDefaults();
};

/** Progression and appearance of one local player; provider links are metadata until online sync is implemented. */
struct PlayerProfile
{
	FPersistentString Id;
	std::string Name;
	TArray<ProfileLink> Links;
	int32 Coins{ 0 };
	int32 BestScore{ 0 };
	TMap<FPersistentString, int32> BestScores;
	int32 LevelsCompleted{ 0 };
	TMap<FPersistentString, int32> Upgrades;
	TMap<FPersistentString, int32> Counters;
	TSet<FPersistentString> Achievements;
	std::string Difficulty{ "normal" };
	int32 DamageSteps{ 0 };
	model::TankSlotColors Colors;

	PlayerProfile() = default;
	void ResetToDefaults();
};

/** Loads and saves the player profile (the file "profiles.json" of the storage port). */
class ProfileManager
{
public:
	/** Keeps the files in InStorage; without one, in the game's storage. */
	explicit ProfileManager(ports::IStorage* InStorage = nullptr);
	~ProfileManager() = default;
	ProfileManager(const ProfileManager&) = delete;
	ProfileManager& operator=(const ProfileManager&) = delete;

	DeviceSettings& GetSettings() { return Settings; }
	const DeviceSettings& GetSettings() const { return Settings; }
	PlayerProfile& GetOwner();
	const PlayerProfile& GetOwner() const;
	PlayerProfile* Find(std::string_view InId);
	const PlayerProfile* Find(std::string_view InId) const;
	PlayerProfile& Create();
	PlayerProfile& EnsureSeatProfile(std::size_t InSeat);
	PlayerProfile& GetForSeat(std::size_t InSeat);
	const PlayerProfile& GetForSeat(std::size_t InSeat) const;
	bool AssignSeat(std::size_t InSeat, std::string_view InProfileId);
	std::string_view GetSeatProfileId(std::size_t InSeat) const;
	std::size_t GetProfileCount() const { return Profiles.Size(); }
	PlayerProfile& GetProfileAt(std::size_t InIndex) { return Profiles[InIndex]; }
	const PlayerProfile& GetProfileAt(std::size_t InIndex) const { return Profiles[InIndex]; }
	/** One more damage step for the profile, up to the penalty's floor. */
	void RecordDeath(std::string_view InProfileId);
	/** Keeps the score as the profile's best, overall and on the difficulty, if it beats it. Does not save. */
	void RecordScore(std::string_view InProfileId, std::string_view InDifficulty, int InScore);
	/** Puts each seat's coins in its profile's wallet; a seat with no profile is paid to the owner. Does not save. */
	void PayRun(const FPersistentString (&InSeatProfiles)[model::MaxPlayerSlots], const model::RunPayout& InPayout);
	/**
	 * The next profile for a guest seat: through the guests nobody else sits with, then a new one (none is made while the
	 * current one is still unused). The new choice is saved.
	 */
	const PlayerProfile& CycleSeatProfile(std::size_t InSeat);
	/** The next (1) or previous (-1) guest profile nobody else sits with. Saves; false when there is no other. */
	bool StepSeatProfile(std::size_t InSeat, int InDirection);
	/** False while the seat's guest is untouched, so blank profiles do not pile up. */
	bool CanCreateSeatProfile(std::size_t InSeat) const;
	bool CreateSeatProfile(std::size_t InSeat);
	/** Keeps the name as CleanName gives it and saves; false for an unknown profile or an empty result. */
	bool Rename(std::string_view InProfileId, std::string_view InName);
	/**
	 * A name as profiles keep it: trimmed, at most MaxNameLength characters, without control characters, braces
	 * (captions read "{icon:...}"), Cyrillic, characters outside the basic plane or broken UTF-8.
	 */
	static std::string CleanName(std::string_view InName);
	static constexpr std::size_t MaxNameLength{ 16 };
	/** Saves; false for an unknown profile. */
	bool SetColors(std::string_view InProfileId, const model::TankSlotColors& InColors);
	/** What the seat's profile gives its tank. */
	model::SeatLoadout MakeLoadout(std::size_t InSeat) const;

	void Load();
	void Save() const;
	/** Writes the device settings alone. */
	void SaveSettings() const;

	/**
	 * A replay plays with the difficulty, upgrades and deaths it was recorded with. Save() keeps writing the player's own
	 * until the last EndOverride puts them back.
	 */
	void BeginOverride(const std::string& InDifficulty, const TArray<std::pair<std::string, int>>& InUpgrades, int InDamageSteps);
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
	ports::IStorage& GetStorage() const;

	ports::IStorage* CustomStorage{ nullptr };
	TFunction<bool()> TexturesInUse;
	DeviceSettings Settings;
	TArray<PlayerProfile> Profiles;
	FPersistentString SeatProfileIds[4];
	TArray<PlayerProfile> Own;
	int Overrides{ 0 };
};
} // namespace game
