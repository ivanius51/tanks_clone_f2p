#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "model/render/DepthLookSettings.h"
#include "model/render/GraphicsQuality.h"

namespace game
{
struct ArtStyleDef;

/**
 * The one place the fake 3D look is read from: camera, light, heights and quality options (configs/looks/depth_look.json),
 * the level's own light, and the art-style switches. Every change bumps the revision, so the tilt, the shadows and the
 * wall bakers can tell when to redraw.
 */
class DepthLook
{
public:
	const model::DepthLookSettings& GetSettings();
	model::DepthLookSettings& EditSettings();
	std::uint32_t GetRevision() const { return Revision; }

	void Reload(model::GraphicsQuality InQuality);
	/** Keeps the current camera, light and class profiles through level loads until cleared (the lighting editor). */
	void PinTuning();
	void ClearPinnedTuning();
	void SetLevelLight(const model::IConfigNode* InLight);
	/** Takes the level's tileset: its grade tints the world and the lit sprites. */
	void SetLevelTileset(std::string_view InTileset, const std::optional<model::Color>& InGrade);
	/** The grade the world layer is multiplied by now (neutral outside the 3D look). */
	model::Color GetWorldGrade();

	/** The tileset of the level on screen (empty before a level). */
	const std::string& GetLevelTileset() const { return LevelTileset; }

	const ArtStyleDef& GetArtStyle() const;
	bool IsTiltEnabled() const;
	bool IsShadowEnabled() const;
	/** The tanks cast a shadow: with the full shadow pass, or alone in the classic look. */
	bool IsTankShadowEnabled() const;

private:
	void EnsureLoaded();
	model::GraphicsQuality GetProfileQuality() const;

	void ApplyPinnedTuning();

	model::DepthLookSettings Settings;
	std::optional<model::DepthLookSettings> Pinned;
	std::string LevelTileset;
	std::optional<model::Color> LevelGrade;
	std::uint32_t Revision{ 0 };
	bool bLoaded{ false };
};
} // namespace game
