#include "model/render/DepthLookSettings.h"

#include <algorithm>
#include <string>

namespace game::model
{
namespace
{
	constexpr float MinShadowLayerScale = 0.25f;
}

void DepthLookSettings::Load(const IConfigNode& InNode)
{
	if (const IConfigNode* const CameraNode = InNode.FindChild("camera"))
	{
		Camera.SetPitchDeg(CameraNode->GetValueOr("pitch_deg", Camera.GetPitchDeg()));
	}
	if (const IConfigNode* const LightNode = InNode.FindChild("light"))
	{
		Light.Load(*LightNode);
	}
	if (const IConfigNode* const HeightsNode = InNode.FindChild("heights"))
	{
		Heights.Load(*HeightsNode);
	}
	if (const IConfigNode* const Classes = InNode.FindChild("lit_classes"))
	{
		constexpr std::array<std::string_view, LitClassCount> Keys{ "tank", "wall", "floor" };
		for (size_t Index = 0; Index < Keys.size(); ++Index)
		{
			if (const IConfigNode* const ClassNode = Classes->FindChild(std::string(Keys[Index])))
			{
				ClassFeatures[Index].Load(*ClassNode);
			}
		}
	}
	if (const IConfigNode* const GradeNode = InNode.FindChild("grade"))
	{
		Grade.Load(*GradeNode);
		TilesetGrade = Grade.GetDefaultColor();
	}
}

void DepthLookSettings::SetTileset(const std::string_view InTileset)
{
	TilesetGrade = Grade.GetColor(InTileset);
}

void DepthLookSettings::CopyTuning(const DepthLookSettings& InOther)
{
	Camera = InOther.Camera;
	Light = InOther.Light;
	ClassFeatures = InOther.ClassFeatures;
}

void DepthLookSettings::SetBumpMapping(const bool bInEnabled)
{
	if (bInEnabled)
	{
		return;
	}
	QualityFeatures.bBump = false;
	QualityFeatures.bNormalMap = false;
	QualityFeatures.bTileNormals = false;
}

void DepthLookSettings::ApplyQuality(const IConfigNode& InNode, const GraphicsQuality InQuality)
{
	const IConfigNode* const Levels = InNode.FindChild("quality");
	const IConfigNode* const Level = Levels ? Levels->FindChild(std::string(GetGraphicsQualityKey(InQuality))) : nullptr;
	if (!Level)
	{
		return;
	}
	ShadowLayerScale = std::clamp(Level->GetValueOr("shadow_layer_scale", ShadowLayerScale), MinShadowLayerScale, 1.0f);
	bLightShader = Level->GetValueOr("light_shader", bLightShader);
	GroundSubdivision = std::clamp(Level->GetValueOr("ground_subdivision", GroundSubdivision), 1, MaxGroundSubdivision);
	if (const IConfigNode* const Features = Level->FindChild("features"))
	{
		QualityFeatures.Load(*Features);
	}
}

void DepthLookSettings::ApplyLevelLight(const IConfigNode& InLight)
{
	Light.Load(InLight);
}

void DepthLookSettings::SetGradeOverride(const std::optional<Color>& InGrade)
{
	if (InGrade)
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
	OutWalls.SetEdgeLightPx(Light.GetRimPx());
	const LightFeatures Wall = GetFeatures(LitClass::Wall);
	OutWalls.SetEdgeLight(Wall.Highlight(Light.GetHighlightStrength()));
	OutWalls.SetEdgeDark(Wall.DarkEdge(Light.GetEdgeDark()));
	OutWalls.SetWallBump(Wall.Bump(Light.GetBumpStrength()));
	const LightFeatures Floor = GetFeatures(LitClass::Floor);
	OutWalls.SetFloorLight(Floor.Highlight(Light.GetHighlightStrength()), Floor.DarkEdge(Light.GetEdgeDark()), Floor.Bump(Light.GetBumpStrength()));
	if (OutWalls.AreSidesAllowed())
	{
		const float Face = Camera.GetSideHeight(WallHeight) * TileMergeSettings::TexturePixelsPerTile;
		OutWalls.SetSideFacePx(Face);
		OutWalls.SetViewSquash(Camera.GetSquash(), Camera.GetSideHeight(1.0f));
		// what the front and the shortened top of one tile need beyond that tile
		OutWalls.SetRisePx(OutWalls.IsRiseAllowed() ? Face + (Camera.GetSquash() - 1.0f) * TileMergeSettings::TexturePixelsPerTile : 0.0f);
	}
}
} // namespace game::model
