#include "services/ArtStyle.h"
#include "services/DepthLook.h"

#include <algorithm>

#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "services/ConfigRefs.h"
#include "model/render/DisplayTypes.h"
#include "services/ProfileManager.h"

namespace game
{
const model::DepthLookSettings& DepthLook::GetSettings()
{
	EnsureLoaded();
	return Settings;
}

model::DepthLookSettings& DepthLook::EditSettings()
{
	EnsureLoaded();
	++Revision;
	return Settings;
}

void DepthLook::Reload(const model::GraphicsQuality InQuality)
{
	Settings = model::DepthLookSettings();
	const model::IConfigNode& Root{ config_refs::GetConfig(ids::configs::DepthLook) };
	Settings.Load(Root);
	Settings.ApplyQuality(Root, InQuality);
	Settings.SetBumpMapping(GameContext::Get<ProfileManager>().GetSettings().bBumpMapping);
	Settings.SetTileset(LevelTileset);
	Settings.SetGradeOverride(LevelGrade);
	bLoaded = true;
	ApplyPinnedTuning();
	++Revision;
}

void DepthLook::PinTuning()
{
	EnsureLoaded();
	Pinned = Settings;
}

void DepthLook::ClearPinnedTuning()
{
	Pinned.reset();
}

void DepthLook::ApplyPinnedTuning()
{
	if (Pinned)
	{
		Settings.CopyTuning(*Pinned);
	}
}

void DepthLook::SetLevelLight(const model::IConfigNode* const InLight)
{
	Reload(GetProfileQuality());
	if (InLight)
	{
		Settings.ApplyLevelLight(*InLight);
	}
	ApplyPinnedTuning();
}

void DepthLook::SetLevelTileset(const std::string_view InTileset, const std::optional<model::Color>& InGrade)
{
	LevelTileset = InTileset;
	LevelGrade = InGrade;
	Reload(GetProfileQuality());
}

model::Color DepthLook::GetWorldGrade()
{
	return IsTiltEnabled() ? GetSettings().GetWorldGrade() : model::Color{ 255, 255, 255 };
}

const ArtStyleDef& DepthLook::GetArtStyle() const
{
	return GetActiveArtStyle();
}

bool DepthLook::IsTiltEnabled() const
{
	return GetArtStyle().bTilt;
}

bool DepthLook::IsShadowEnabled() const
{
	return GetArtStyle().bShadows;
}

bool DepthLook::IsTankShadowEnabled() const
{
	return GetArtStyle().bShadows || GetArtStyle().bTankShadow;
}

void DepthLook::EnsureLoaded()
{
	if (!bLoaded)
	{
		Reload(GetProfileQuality());
	}
}

model::GraphicsQuality DepthLook::GetProfileQuality() const
{
	const int Level{ GameContext::Get<ProfileManager>().GetSettings().GraphicsQualityLevel };
	return static_cast<model::GraphicsQuality>(std::clamp(Level < 0 ? static_cast<int>(model::GraphicsQuality::Middle) : Level, 0, model::GraphicsQualityCount - 1));
}
} // namespace game
