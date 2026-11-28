#include "model/DepthLookSettings.h"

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

Vec2f DepthLookSettings::GetScreenShadow(const float InHeight) const
{
	return Camera.ProjectGround(Light.GetShadowOffset(InHeight));
}
} // namespace game::model
