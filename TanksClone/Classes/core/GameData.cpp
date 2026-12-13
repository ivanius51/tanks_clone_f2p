#include "core/GameData.h"


#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "game/components/Buff.h"
#include "game/level/EnemyCatalog.h"
#include "game/ResourceManifest.h"
#include "model/render/GraphicsQuality.h"
#include "platform/cocos/LegacyProfile.h"
#include "services/MusicManager.h"
#include "services/AudioManager.h"
#include "services/InputManager.h"
#include "services/ProfileManager.h"
#include "services/ConfigRefs.h"
#include "services/ResourceManager.h"
#include "services/GlyphCoverage.h"
#include "services/StringsManager.h"
#include "services/AchievementManager.h"
#include "services/DifficultyManager.h"
#include "services/LevelLegendManager.h"
#include "services/UpgradeManager.h"

namespace game
{

void LoadGameData(const bool bInTestMode)
{
	GameContext::Get<ConfigReader>().ReadObjectConfigs(ConfigsFolder.ToString());
	GameContext::Get<ConfigReader>().SetNameResolver([](const std::string_view InName)
		{ return config_refs::ResolveName(InName); });
	GameContext::Get<StringsManager>().Init();
	GlyphCoverage::ReportAll();
	GameContext::Get<BuffCatalog>().Init();
	GameContext::Get<EnemyCatalog>().Init();
	GameContext::Get<AchievementManager>().Init();
	GameContext::Get<DifficultyManager>().Init();
	GameContext::Get<LevelLegendManager>().Init();
	GameContext::Get<UpgradeManager>().Init();
	GameContext::Get<InputManager>().Init();
	GameContext::Get<MusicManager>().Init();

	if (bInTestMode)
	{
		// A fresh profile that is never saved.
		GameContext::Get<ProfileManager>().GetOwner().ResetToDefaults();
		GameContext::Get<ProfileManager>().GetSettings().bSoundEnabled = false;
		GameContext::Get<ProfileManager>().GetSettings().FpsLimit = 0; // as fast as possible: the level tests run in fast forward
		GameContext::Get<ProfileManager>().GetSettings().bVerticalSync = false;
		GameContext::Get<ProfileManager>().GetSettings().GraphicsQualityLevel = static_cast<int>(model::GraphicsQuality::Middle);
		GameContext::Get<ProfileManager>().ApplySettings();
		GameContext::Get<ResourceManager>().KeepAtlasesLoaded(GameContext::Get<ResourceManifest>().GetGlobalAtlases());
		return;
	}

	view::cocos::MigrateLegacyProfile(GameContext::Get().GetStorage());
	GameContext::Get<ProfileManager>().Load();
	// The texture set (HD or SD) is a setting, so the atlases load after the profile.
	GameContext::Get<ProfileManager>().ApplySettings();
	GameContext::Get<ResourceManager>().KeepAtlasesLoaded(GameContext::Get<ResourceManifest>().GetGlobalAtlases());
	GameContext::Get<ProfileManager>().ApplyWindowSettings();
	GameContext::Get<ProfileManager>().RememberWindowMoves();
	GameContext::Get<AudioManager>().Preload();
}

} // namespace game
