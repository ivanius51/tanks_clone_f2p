#include "model/DepthLookSettings.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace game::model
{
namespace
{
	constexpr float MinShadowLayerScale = 0.25f;
}

void DepthLookSettings::Load(const IConfigNode& InNode)
{
	if ( const IConfigNode* const CameraNode = InNode.FindChild("camera") )
	{
		Camera.SetPitchDeg(CameraNode->GetValueOr("pitch_deg", Camera.GetPitchDeg()));
	}
	if ( const IConfigNode* const LightNode = InNode.FindChild("light") )
	{
		Light.Load(*LightNode);
	}
	if ( const IConfigNode* const HeightsNode = InNode.FindChild("heights") )
	{
		Heights.Load(*HeightsNode);
	}
	if ( const IConfigNode* const GradeNode = InNode.FindChild("grade") )
	{
		Grade.Load(*GradeNode);
		TilesetGrade = Grade.GetDefaultColor();
	}
}

void DepthLookSettings::SetTileset(const std::string_view InTileset)
{
	TilesetGrade = Grade.GetColor(InTileset);
}

void DepthLookSettings::ApplyQuality(const IConfigNode& InNode, const GraphicsQuality InQuality)
{
	const IConfigNode* const Levels = InNode.FindChild("quality");
	const IConfigNode* const Level = Levels ? Levels->FindChild(std::string(GetGraphicsQualityKey(InQuality))) : nullptr;
	if ( !Level )
	{
		return;
	}
	ShadowLayerScale = std::clamp(Level->GetValueOr("shadow_layer_scale", ShadowLayerScale), MinShadowLayerScale, 1.0f);
	bLightShader = Level->GetValueOr("light_shader", bLightShader);
	bNormalMaps = Level->GetValueOr("normal_maps", bNormalMaps);
}

void DepthLookSettings::ApplyLevelLight(const IConfigNode& InLight)
{
	Light.Load(InLight);
}

void DepthLookSettings::SetGradeOverride(const std::optional<Color>& InGrade)
{
	if ( InGrade )
	{
		TilesetGrade = *InGrade;
	}
}

Vec2f DepthLookSettings::GetScreenShadow(const float InHeight) const
{
	return Camera.ProjectGround(Light.GetShadowOffset(InHeight));
}

void DepthLookSettings::ApplyToWalls(TileMergeSettings& OutWalls) const
{
	const float WallHeight = Heights.GetWall(MergeMaterial::Brick);
	const Vec2f Shadow = GetScreenShadow(WallHeight);
	OutWalls.SetShadowOffsetPx(Shadow.X * TileMergeSettings::TexturePixelsPerTile);
	OutWalls.SetShadowLengthPx(-Shadow.Y * TileMergeSettings::TexturePixelsPerTile);
	const Vec2f TowardLight = Light.GetDirection();
	OutWalls.SetEdgeLightDir(TowardLight.X, -TowardLight.Y);
	if ( OutWalls.IsSideView() )
	{
		const float Exact = Camera.GetSideHeight(WallHeight) * TileMergeSettings::TexturePixelsPerTile;
		const float Layer = TileMergeSettings::LayerPx / OutWalls.GetPatternScale();
		OutWalls.SetSideFacePx(Exact > 0.0f ? std::max(Layer, std::round(Exact / Layer) * Layer) : 0.0f);
	}
}
} // namespace game::model
