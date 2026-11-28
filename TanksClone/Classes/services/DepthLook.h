#pragma once

#include <cstdint>

#include "model/DepthLookSettings.h"
#include "model/GraphicsQuality.h"

namespace game
{
struct ArtStyleDef;

/**
 * The one place the fake 3D look is read from: camera, light, heights and quality options (configs/views/depth_look.json),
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
	void SetLevelLight(const model::IConfigNode* InLight);

	const ArtStyleDef& GetArtStyle() const;
	bool IsTiltEnabled() const;
	bool IsShadowEnabled() const;
	bool IsWallSidesEnabled() const;

private:
	void EnsureLoaded();
	model::GraphicsQuality GetProfileQuality() const;

	model::DepthLookSettings Settings;
	std::uint32_t Revision = 0;
	bool bLoaded = false;
};
} // namespace game
