#pragma once

#include <array>
#include <optional>

#include "model/base/ConfigNode.h"
#include "model/render/DepthHeights.h"
#include "model/render/GraphicsQuality.h"
#include "model/editor/LightFeatures.h"
#include "model/render/SceneLight.h"
#include "model/render/ViewCamera.h"
#include "model/render/WorldGrade.h"

namespace game::model
{
/**
 * Everything the fake 3D look is drawn from (configs/looks/depth_look.json): the camera, the light, the heights and
 * the per-quality options. A level may override the light.
 */
class DepthLookSettings
{
public:
	void Load(const IConfigNode& InNode);
	void ApplyQuality(const IConfigNode& InNode, GraphicsQuality InQuality);
	void ApplyLevelLight(const IConfigNode& InLight);

	const ViewCamera& GetCamera() const { return Camera; }
	ViewCamera& GetCamera() { return Camera; }
	const SceneLight& GetLight() const { return Light; }
	SceneLight& GetLight() { return Light; }
	const DepthHeights& GetHeights() const { return Heights; }
	DepthHeights& GetHeights() { return Heights; }

	void SetTileset(std::string_view InTileset);
	/** A level's own grade replaces the tileset's; an empty value keeps it. */
	void SetGradeOverride(const std::optional<Color>& InGrade);
	/** The scene ambient times the tileset's grade: what the ground and walls are multiplied by and what lit sprites take as ambient. */
	Color GetWorldGrade() const { return WorldGrade::Multiply(Light.GetAmbient(), TilesetGrade); }

	Vec2f GetScreenShadow(float InHeight) const;
	/** The same for a moving sprite, shortened by the light's sprite shadow length. */
	Vec2f GetSpriteShadow(float InHeight) const { return GetScreenShadow(InHeight) * Light.GetSpriteShadowLength(); }
	/** Points the merged walls' shadow and side faces at this camera and light (the walls share one height: brick's). */
	void ApplyToWalls(TileMergeSettings& OutWalls) const;

	static constexpr int MaxGroundSubdivision = 4;
	float GetShadowLayerScale() const { return ShadowLayerScale; }
	/** Ground texture tiles per side of a map tile: 2 draws four smaller tiles in each cell. */
	int GetGroundSubdivision() const { return GroundSubdivision; }
	bool IsLightShaderEnabled() const { return bLightShader; }
	/** The terms an object class takes now: what its profile allows and the graphics quality allows. */
	LightFeatures GetFeatures(LitClass InClass) const { return ClassFeatures[static_cast<size_t>(InClass)] & QualityFeatures; }
	/** Takes the camera, the light and the class profiles of another settings object (the lighting editor keeps its edits across levels). */
	void CopyTuning(const DepthLookSettings& InOther);
	/** False takes the bump out of every class: the player turned it off in the graphics menu. */
	void SetBumpMapping(bool bInEnabled);
	LightFeatures& EditClassFeatures(LitClass InClass) { return ClassFeatures[static_cast<size_t>(InClass)]; }
	/** The class profile alone, before the graphics quality limits it. */
	const LightFeatures& GetClassFeatures(LitClass InClass) const { return ClassFeatures[static_cast<size_t>(InClass)]; }

private:
	ViewCamera Camera;
	SceneLight Light;
	DepthHeights Heights;
	WorldGrade Grade;
	Color TilesetGrade{ 255, 255, 255 };
	float ShadowLayerScale{ 1.0f };
	int GroundSubdivision{ 1 };
	bool bLightShader{ false };
	LightFeatures QualityFeatures;
	std::array<LightFeatures, LitClassCount> ClassFeatures;
};
} // namespace game::model
