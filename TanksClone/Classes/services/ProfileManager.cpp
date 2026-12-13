#include "services/ArtStyle.h"
#include "services/ProfileManager.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iomanip>
#include <random>
#include <sstream>

#include "core/GameContext.h"
#include "core/JsonConfigNode.h"
#include "core/ResourceIds.h"
#include "model/base/Log.h"
#include "ports/IStorage.h"
#include "services/AudioManager.h"
#include "services/ConfigRefs.h"
#include "services/DifficultyManager.h"
#include "services/MusicManager.h"
#include "services/ProfileSerializer.h"
#include "services/ResourceManager.h"
#include "services/StringsManager.h"
#include "services/TankCondition.h"
#include "game/level/LevelLoader.h"
#include "model/render/TextSize.h"
#include "ports/IDisplay.h"

namespace game
{

namespace
{
	constexpr const char* LegacyProfileFile = "profile.json";
	constexpr const char* ProfilesFile = "profiles.json";
	constexpr const char* SettingsFile = "settings.json";
	constexpr const char* UnreadableProfilesFile = "profiles.unreadable.json";
	constexpr const char* UnreadableSettingsFile = "settings.unreadable.json";
	constexpr std::size_t MaxProfileSeats{ 4 };

	std::string GenerateProfileId()
	{
		std::random_device Random;
		std::array<std::uint8_t, 16> Bytes{};
		for (std::uint8_t& Byte : Bytes)
		{
			Byte = static_cast<std::uint8_t>(Random());
		}
		Bytes[6] = static_cast<std::uint8_t>((Bytes[6] & 0x0F) | 0x40);
		Bytes[8] = static_cast<std::uint8_t>((Bytes[8] & 0x3F) | 0x80);
		std::ostringstream Text;
		Text << std::hex << std::setfill('0');
		for (std::size_t Index = 0; Index < Bytes.size(); ++Index)
		{
			Text << std::setw(2) << static_cast<int>(Bytes[Index]);
			if (Index == 3 || Index == 5 || Index == 7 || Index == 9)
			{
				Text << '-';
			}
		}
		return Text.str();
	}

	void LoadColors(PlayerProfile& OutProfile, const std::size_t InPaletteIndex)
	{
		const model::IConfigNode* const Palette = config_refs::GetConfig(ids::configs::TankLook).FindChild("palette");
		if (!Palette || Palette->GetItemCount() == 0)
		{
			return;
		}
		const model::TankColorSettings Colors{ model::TankColorSettings::FromNode(*Palette) };
		const model::TankSlotColors& Slot{ Colors.GetSlot(static_cast<int>(InPaletteIndex)) };
		OutProfile.Colors = Slot;
	}

	constexpr std::string_view GeneratedNamePrefix{ "Player " };

	bool IsSameColors(const model::TankSlotColors& InA, const model::TankSlotColors& InB)
	{
		const auto IsSame = [](const bool bInA, const model::Color& InFirst, const bool bInB, const model::Color& InSecond)
		{
			return bInA == bInB && (!bInA || (InFirst.R == InSecond.R && InFirst.G == InSecond.G && InFirst.B == InSecond.B));
		};
		return IsSame(InA.bHull, InA.Hull, InB.bHull, InB.Hull) && IsSame(InA.bTurret, InA.Turret, InB.bTurret, InB.Turret);
	}

	/** Nothing was earned, bought, typed or painted for it. InIndex is its place in the list, which gave it its colours. */
	bool IsUntouched(const PlayerProfile& InProfile, const std::size_t InIndex)
	{
		PlayerProfile Fresh;
		LoadColors(Fresh, InIndex - 1);
		const std::string_view Name{ InProfile.Name };
		const bool bGeneratedName{ Name.starts_with(GeneratedNamePrefix) && Name.size() > GeneratedNamePrefix.size()
								   && Name.find_first_not_of("0123456789", GeneratedNamePrefix.size()) == std::string_view::npos };
		return bGeneratedName && IsSameColors(InProfile.Colors, Fresh.Colors) && InProfile.Upgrades.IsEmpty() && InProfile.DamageSteps == 0 && InProfile.BestScore == 0 && InProfile.Coins == 0;
	}

	std::string MakeProfilesJson(const TArray<PlayerProfile>& InProfiles, const FPersistentString* InSeats)
	{
		model::JsonValue::Object Root;
		model::JsonValue::Array Profiles;
		for (const PlayerProfile& Profile : InProfiles)
		{
			bool bOk{ false };
			const model::JsonValue Value{ model::JsonValue::Parse(ProfileSerializer::ToJson(Profile), &bOk) };
			if (bOk)
			{
				Profiles.PushBack(Value);
			}
		}
		Root.InsertOrAssign("profiles", model::JsonValue(std::move(Profiles)));
		model::JsonValue::Array Seats;
		for (std::size_t Seat = 0; Seat < MaxProfileSeats; ++Seat)
		{
			Seats.PushBack(model::JsonValue(InSeats[Seat].ToString()));
		}
		Root.InsertOrAssign("seats", model::JsonValue(std::move(Seats)));
		return model::JsonValue(std::move(Root)).ToString();
	}
}

ProfileManager::ProfileManager(ports::IStorage* const InStorage)
	: CustomStorage(InStorage)
{
	PlayerProfile Owner;
	Owner.Id = FPersistentString{ GenerateProfileId() };
	Owner.Name = "Player 1";
	Profiles.PushBack(std::move(Owner));
	SeatProfileIds[0] = Profiles[0].Id;
}

ports::IStorage& ProfileManager::GetStorage() const
{
	return CustomStorage ? *CustomStorage : GameContext::Get().GetStorage();
}

PlayerProfile& ProfileManager::GetOwner()
{
	return Profiles[0];
}

const PlayerProfile& ProfileManager::GetOwner() const
{
	return Profiles[0];
}

PlayerProfile* ProfileManager::Find(const std::string_view InId)
{
	// No profile has an empty id: a free seat must match nobody.
	if (InId.empty())
	{
		return nullptr;
	}
	for (PlayerProfile& Profile : Profiles)
	{
		if (Profile.Id == InId)
		{
			return &Profile;
		}
	}
	return nullptr;
}

const PlayerProfile* ProfileManager::Find(const std::string_view InId) const
{
	// No profile has an empty id: a free seat must match nobody.
	if (InId.empty())
	{
		return nullptr;
	}
	for (const PlayerProfile& Profile : Profiles)
	{
		if (Profile.Id == InId)
		{
			return &Profile;
		}
	}
	return nullptr;
}

PlayerProfile& ProfileManager::Create()
{
	PlayerProfile Profile;
	do
	{
		Profile.Id = FPersistentString{ GenerateProfileId() };
	} while (Find(Profile.Id.View()));
	Profile.Name = "Player " + std::to_string(Profiles.Size() + 1);
	// The first guest takes the first pair, the one seat 2 is drawn in while free.
	LoadColors(Profile, Profiles.Size() - 1);
	Profiles.PushBack(std::move(Profile));
	return Profiles[Profiles.Size() - 1];
}

PlayerProfile& ProfileManager::EnsureSeatProfile(const std::size_t InSeat)
{
	if (InSeat == 0 || InSeat >= MaxProfileSeats)
	{
		return GetOwner();
	}
	if (PlayerProfile* const Assigned = Find(SeatProfileIds[InSeat].View()))
	{
		return *Assigned;
	}
	PlayerProfile& Created{ Create() };
	AssignSeat(InSeat, Created.Id.View());
	return Created;
}

PlayerProfile& ProfileManager::GetForSeat(const std::size_t InSeat)
{
	if (InSeat < MaxProfileSeats)
	{
		if (PlayerProfile* const Assigned = Find(SeatProfileIds[InSeat].View()))
		{
			return *Assigned;
		}
	}
	return GetOwner();
}

const PlayerProfile& ProfileManager::GetForSeat(const std::size_t InSeat) const
{
	if (InSeat < MaxProfileSeats)
	{
		if (const PlayerProfile* const Assigned = Find(SeatProfileIds[InSeat].View()))
		{
			return *Assigned;
		}
	}
	return GetOwner();
}

bool ProfileManager::AssignSeat(const std::size_t InSeat, const std::string_view InProfileId)
{
	if (InSeat >= MaxProfileSeats || (InSeat == 0 && InProfileId != GetOwner().Id.View()) || !Find(InProfileId))
	{
		return false;
	}
	for (std::size_t Seat = 0; Seat < MaxProfileSeats; ++Seat)
	{
		if (Seat != InSeat && SeatProfileIds[Seat].View() == InProfileId)
		{
			return false;
		}
	}
	SeatProfileIds[InSeat] = FPersistentString{ InProfileId };
	Save();
	return true;
}

std::string_view ProfileManager::GetSeatProfileId(const std::size_t InSeat) const
{
	return InSeat < MaxProfileSeats ? SeatProfileIds[InSeat].View() : std::string_view();
}

const PlayerProfile& ProfileManager::CycleSeatProfile(const std::size_t InSeat)
{
	const FPersistentString Current{ EnsureSeatProfile(InSeat).Id };
	std::size_t At{ 0 };
	while (At < Profiles.Size() && Profiles[At].Id != Current)
	{
		++At;
	}
	for (std::size_t Index = At + 1; Index < Profiles.Size(); ++Index)
	{
		if (AssignSeat(InSeat, Profiles[Index].Id.View()))
		{
			return GetForSeat(InSeat);
		}
	}
	const PlayerProfile& Last{ GetForSeat(InSeat) };
	if (CanCreateSeatProfile(InSeat))
	{
		const FPersistentString Made{ Create().Id };
		AssignSeat(InSeat, Made.View());
		return GetForSeat(InSeat);
	}
	// Back to the first free guest.
	for (std::size_t Index = 1; Index < At; ++Index)
	{
		if (AssignSeat(InSeat, Profiles[Index].Id.View()))
		{
			break;
		}
	}
	return GetForSeat(InSeat);
}

bool ProfileManager::StepSeatProfile(const std::size_t InSeat, const int InDirection)
{
	if (InSeat == 0 || InSeat >= MaxProfileSeats || InDirection == 0)
	{
		return false;
	}
	const FPersistentString Current{ EnsureSeatProfile(InSeat).Id };
	std::size_t At{ 0 };
	while (At < Profiles.Size() && Profiles[At].Id != Current)
	{
		++At;
	}
	const std::size_t Count{ Profiles.Size() };
	const std::size_t Step{ InDirection > 0 ? 1 : Count - 1 };
	for (std::size_t Index = (At + Step) % Count; Index != At; Index = (Index + Step) % Count)
	{
		// Profile 0 is the owner's.
		if (Index != 0 && AssignSeat(InSeat, Profiles[Index].Id.View()))
		{
			return true;
		}
	}
	return false;
}

bool ProfileManager::CanCreateSeatProfile(const std::size_t InSeat) const
{
	if (InSeat == 0 || InSeat >= MaxProfileSeats)
	{
		return false;
	}
	// A free guest nobody touched is there to be used first.
	for (std::size_t Index = 1; Index < Profiles.Size(); ++Index)
	{
		bool bHeldElsewhere{ false };
		for (std::size_t Seat = 1; Seat < MaxProfileSeats; ++Seat)
		{
			bHeldElsewhere = bHeldElsewhere || (Seat != InSeat && SeatProfileIds[Seat] == Profiles[Index].Id);
		}
		if (!bHeldElsewhere && IsUntouched(Profiles[Index], Index))
		{
			return false;
		}
	}
	return true;
}

bool ProfileManager::CreateSeatProfile(const std::size_t InSeat)
{
	if (!CanCreateSeatProfile(InSeat))
	{
		return false;
	}
	const FPersistentString Made{ Create().Id };
	return AssignSeat(InSeat, Made.View());
}

std::string ProfileManager::CleanName(const std::string_view InName)
{
	std::string Result;
	std::size_t Characters{ 0 };
	for (std::size_t At = 0; At < InName.size() && Characters < MaxNameLength;)
	{
		const auto Lead{ static_cast<unsigned char>(InName[At]) };
		const std::size_t Length{ Lead < 0x80 ? 1u : (Lead >> 5 == 0x6 ? 2u : (Lead >> 4 == 0xE ? 3u : 0u)) };
		if (Length == 0 || At + Length > InName.size())
		{
			++At;
			continue;
		}
		std::uint32_t Code{ Length == 1 ? Lead : Lead & (0xFFu >> (Length + 1)) };
		bool bWhole{ true };
		for (std::size_t Index = 1; Index < Length; ++Index)
		{
			const auto Next{ static_cast<unsigned char>(InName[At + Index]) };
			bWhole = bWhole && (Next & 0xC0) == 0x80;
			Code = (Code << 6) | (Next & 0x3F);
		}
		const std::uint32_t Smallest{ Length == 1 ? 0u : (Length == 2 ? 0x80u : 0x800u) };
		if (!bWhole || Code < Smallest || (Code >= 0xD800 && Code < 0xE000))
		{
			++At;
			continue;
		}
		const bool bControl{ Code < 0x20 || (Code >= 0x7F && Code < 0xA0) };
		const bool bCyrillic{ (Code >= 0x400 && Code < 0x530) || (Code >= 0x1C80 && Code < 0x1C90) || (Code >= 0x2DE0 && Code < 0x2E00) || (Code >= 0xA640 && Code < 0xA6A0) };
		// Spaces and marks that draw nothing or turn the text around.
		const bool bInvisible{ Code == 0xA0 || (Code >= 0x2000 && Code < 0x2010) || (Code >= 0x2028 && Code < 0x2030) || (Code >= 0x2060 && Code < 0x2070)
							   || Code == 0x3000 || Code == 0xFEFF };
		const bool bLeadingSpace{ Code == ' ' && Result.empty() };
		if (!bControl && !bCyrillic && !bInvisible && !bLeadingSpace && Code != '{' && Code != '}')
		{
			Result.append(InName.substr(At, Length));
			++Characters;
		}
		At += Length;
	}
	while (!Result.empty() && Result.back() == ' ')
	{
		Result.pop_back();
	}
	return Result;
}

bool ProfileManager::Rename(const std::string_view InProfileId, const std::string_view InName)
{
	PlayerProfile* const Found{ Find(InProfileId) };
	std::string Name{ CleanName(InName) };
	if (!Found || Name.empty())
	{
		return false;
	}
	Found->Name = std::move(Name);
	Save();
	return true;
}

bool ProfileManager::SetColors(const std::string_view InProfileId, const model::TankSlotColors& InColors)
{
	PlayerProfile* const Found{ Find(InProfileId) };
	if (!Found)
	{
		return false;
	}
	Found->Colors = InColors;
	Save();
	return true;
}

void ProfileManager::RecordScore(const std::string_view InProfileId, const std::string_view InDifficulty, const int InScore)
{
	PlayerProfile* const Found{ Find(InProfileId) };
	if (!Found)
	{
		return;
	}
	Found->BestScore = std::max(Found->BestScore, InScore);
	int32& ModeBest{ Found->BestScores[InDifficulty] };
	ModeBest = std::max(ModeBest, InScore);
}

void ProfileManager::PayRun(const FPersistentString (&InSeatProfiles)[model::MaxPlayerSlots], const model::RunPayout& InPayout)
{
	GetOwner().Coins += InPayout.Coins[0];
	for (std::size_t Seat = 1; Seat < model::MaxPlayerSlots; ++Seat)
	{
		PlayerProfile* const Guest{ Find(InSeatProfiles[Seat].View()) };
		PlayerProfile& Receiver{ Guest ? *Guest : GetOwner() };
		Receiver.Coins += InPayout.Coins[Seat];
	}
}

void ProfileManager::RecordDeath(const std::string_view InProfileId)
{
	PlayerProfile* const Found = Find(InProfileId);
	if (!Found)
	{
		return;
	}
	PlayerProfile& Profile{ *Found };
	const model::DeathPenalty Penalty{ TankCondition::LoadPenalty() };
	const float HealthShare{ Penalty.GetHealthShare(Profile.DamageSteps) };
	const float AmmoShare{ Penalty.GetAmmoShare(Profile.DamageSteps) };
	if (Penalty.GetHealthShare(Profile.DamageSteps + 1) < HealthShare || Penalty.GetAmmoShare(Profile.DamageSteps + 1) < AmmoShare)
	{
		++Profile.DamageSteps;
		Save();
	}
}

model::SeatLoadout ProfileManager::MakeLoadout(const std::size_t InSeat) const
{
	const PlayerProfile& Profile{ GetForSeat(InSeat) };
	model::SeatLoadout Result;
	for (const auto& Upgrade : Profile.Upgrades)
	{
		Result.Upgrades.PushBack({ std::string(Upgrade.Key.View()), Upgrade.Value });
	}
	Result.DamageSteps = Profile.DamageSteps;
	Result.Colors = Profile.Colors;
	return Result;
}

void ProfileManager::Load()
{
	Settings.ResetToDefaults();
	Profiles.Clear();
	for (FPersistentString& Id : SeatProfileIds)
	{
		Id = {};
	}

	ports::IStorage& Storage{ GetStorage() };
	if (const std::optional<std::string> Text = Storage.ReadText(SettingsFile))
	{
		bool bOk{ false };
		const auto Root{ JsonConfigNode::Parse(*Text, SettingsFile, &bOk) };
		if (bOk)
		{
			Settings = ProfileSerializer::SettingsFromJson(*Root);
		}
		else
		{
			model::Log::Error("ProfileManager: %s is unreadable, kept as %s", SettingsFile, UnreadableSettingsFile);
			Storage.WriteText(UnreadableSettingsFile, *Text);
		}
	}

	if (const std::optional<std::string> Text = Storage.ReadText(ProfilesFile))
	{
		bool bOk{ false };
		const auto Root{ JsonConfigNode::Parse(*Text, ProfilesFile, &bOk) };
		if (bOk)
		{
			if (const model::IConfigNode* const List = Root->FindChild("profiles"))
			{
				for (std::size_t Index = 0; Index < List->GetItemCount(); ++Index)
				{
					const model::IConfigNode* const Node = List->GetItem(Index);
					if (Node)
					{
						PlayerProfile Profile{ ProfileSerializer::FromJson(*Node) };
						if (Profile.Id.IsEmpty() || Find(Profile.Id.View()))
						{
							Profile.Id = FPersistentString{ GenerateProfileId() };
						}
						if (Profile.Name.empty())
						{
							Profile.Name = "Player " + std::to_string(Profiles.Size() + 1);
						}
						Profiles.PushBack(std::move(Profile));
					}
				}
			}
			if (const model::IConfigNode* const Seats = Root->FindChild("seats"))
			{
				for (std::size_t Seat = 0; Seat < MaxProfileSeats && Seat < Seats->GetItemCount(); ++Seat)
				{
					if (const model::IConfigNode* const Item = Seats->GetItem(Seat))
					{
						SeatProfileIds[Seat] = FPersistentString{ Item->ReadString().value_or(std::string()) };
					}
				}
			}
		}
	}

	if (Profiles.IsEmpty() && Storage.Exists(ProfilesFile))
	{
		// The save below writes over the file: keep what was there.
		model::Log::Error("ProfileManager: no profiles in %s, kept as %s", ProfilesFile, UnreadableProfilesFile);
		Storage.WriteText(UnreadableProfilesFile, Storage.ReadText(ProfilesFile).value_or(std::string()));
	}
	// The old file is only read before the new one exists: later it is a stale backup.
	const bool bMigrate{ !Storage.Exists(ProfilesFile) };

	if (Profiles.IsEmpty())
	{
		PlayerProfile Owner;
		if (const std::optional<std::string> LegacyText = bMigrate ? Storage.ReadText(LegacyProfileFile) : std::nullopt)
		{
			bool bOk{ false };
			const auto Root{ JsonConfigNode::Parse(*LegacyText, LegacyProfileFile, &bOk) };
			if (bOk)
			{
				DeviceSettings LegacySettings;
				Owner = ProfileSerializer::FromJson(*Root, &LegacySettings, LevelLoader::GetBuiltinCount());
				if (!Storage.Exists(SettingsFile))
				{
					Settings = LegacySettings;
				}
			}
		}
		Owner.Id = FPersistentString{ GenerateProfileId() };
		Owner.Name = "Player 1";
		Profiles.PushBack(std::move(Owner));
	}
	SeatProfileIds[0] = Profiles[0].Id;
	for (std::size_t Seat = 1; Seat < MaxProfileSeats; ++Seat)
	{
		if (!Find(SeatProfileIds[Seat].View()))
		{
			SeatProfileIds[Seat] = {};
		}
	}
	Save();
}

void ProfileManager::BeginOverride(const std::string& InDifficulty, const TArray<std::pair<std::string, int>>& InUpgrades, const int InDamageSteps)
{
	if (Overrides++ == 0)
	{
		Own = Profiles;
	}
	PlayerProfile& Profile{ GetOwner() };
	Profile.Difficulty = InDifficulty;
	Profile.Upgrades.Clear();
	for (const auto& Upgrade : InUpgrades)
	{
		Profile.Upgrades[Upgrade.first] = Upgrade.second;
	}
	Profile.DamageSteps = InDamageSteps;
}

void ProfileManager::EndOverride()
{
	if (Overrides > 0 && --Overrides == 0)
	{
		Profiles = Own;
		Own.Clear();
	}
}

void ProfileManager::Save() const
{
	SaveSettings();
	const TArray<PlayerProfile>& ToWrite{ Overrides > 0 ? Own : Profiles };
	if (!GetStorage().WriteText(ProfilesFile, MakeProfilesJson(ToWrite, SeatProfileIds)))
	{
		model::Log::Error("ProfileManager: could not save %s", ProfilesFile);
	}
}

void ProfileManager::SaveSettings() const
{
	if (!GetStorage().WriteText(SettingsFile, ProfileSerializer::SettingsToJson(Settings)))
	{
		model::Log::Error("ProfileManager: could not save %s", SettingsFile);
	}
}

void ProfileManager::ResetProgress()
{
	for (PlayerProfile& Profile : Profiles)
	{
		PlayerProfile Fresh;
		Fresh.Id = Profile.Id;
		Fresh.Name = Profile.Name;
		Fresh.Links = Profile.Links;
		Fresh.Colors = Profile.Colors;
		Profile = std::move(Fresh);
	}
	Save();
}

bool ProfileManager::HasProgress() const
{
	for (const PlayerProfile& Profile : Profiles)
	{
		if (Profile.LevelsCompleted > 0 || Profile.Coins > 0 || !Profile.Upgrades.IsEmpty() || !Profile.Counters.IsEmpty())
		{
			return true;
		}
	}
	return false;
}

void ProfileManager::ApplySettings() const
{
	GameContext::Get<StringsManager>().SetLanguage(Settings.CurrentLanguage);
	GameContext::Get<AudioManager>().SetEnabled(Settings.bSoundEnabled);
	GameContext::Get<AudioManager>().SetVolume(Settings.EffectsVolume / 100.0f);
	GameContext::Get<AudioManager>().SetDevice(Settings.AudioDevice);
	GameContext::Get<MusicManager>().SetVolume(Settings.MusicVolume / 100.0f);
	GameContext::Get().GetDisplay().SetVerticalSync(Settings.bVerticalSync);
	GameContext::Get<ResourceManager>().SetSmoothPixels(GetArtStyleDef(Settings.ArtStyle).bSmooth);
	ApplyTextureSettings();
}

void ProfileManager::ApplyTextureSettings() const
{
	if (TexturesInUse && TexturesInUse())
	{
		return;
	}
	GameContext::Get().GetDisplay().ApplyTextureQuality(static_cast<int>(GetArtStyleDef(Settings.ArtStyle).Textures));
}

void ProfileManager::ApplyWindowSettings() const
{
	GameContext::Get().GetDisplay().ApplyWindowMode(Settings.CurrentWindowMode, Settings.WindowPosition);
}

void ProfileManager::RememberWindowMoves()
{
	GameContext::Get().GetDisplay().WatchWindowMoves([this](const PixelPoint InPosition)
		{
		if (Settings.CurrentWindowMode != EWindowMode::Windowed)
		{
			return;
		}
		Settings.WindowPosition = InPosition;
		SaveSettings(); });
}

DeviceSettings::DeviceSettings()
{
	ResetToDefaults();
}

void DeviceSettings::ResetToDefaults()
{
	CurrentLanguage = std::string(GameContext::Get<StringsManager>().GetDefaultLanguageId().View());
	bSoundEnabled = true;
	FpsLimit = 60;
	bVerticalSync = true;
	CurrentWindowMode = EWindowMode::Windowed;
	MapScale = 100;
	SquadHudMode = 0;
	JoinDuringPlay = 1;
	WindowPosition.Reset();
	ArtStyle = static_cast<int32>(EArtStyle::Look3D);
	GraphicsQualityLevel = -1;
	bBumpMapping = true;
	EffectsVolume = 100;
	MusicVolume = 60;
	AudioDevice.clear();
	CurrentTextSize = model::ETextSize::Small;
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
	DamageSteps = 0;
	Colors = {};
}

} // namespace game
