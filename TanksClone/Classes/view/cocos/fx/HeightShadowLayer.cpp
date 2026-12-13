#include "view/cocos/fx/HeightShadowLayer.h"

#include "core/GameContext.h"
#include "view/cocos/fx/ShadowLayer.h"
#include "core/GameConstants.h"
#include "model/tilemerge/TileMergeSettings.h"
#include "services/DepthLook.h"
#include "view/cocos/fx/GroundShadow.h"

namespace game::view::cocos
{

namespace
{
	const char* const ProgramKey = "height_shadow";

	const char* const Fragment = R"GLSL(
#ifdef GL_ES
precision mediump float;
#endif
varying vec2 v_texCoord;
uniform sampler2D u_casters;
uniform sampler2D u_buildings;
uniform vec2 u_building; // building height (tiles), the tallest height of all
uniform vec2 u_reach;      // texture offset towards the sun per tile of height
uniform vec3 u_heights;    // wall height, caster height (tiles), shadow opacity

float heightAt(vec2 uv)
{
	float wall = step(0.5, texture2D(CC_Texture0, uv).a) * u_heights.x;
	float caster = step(0.5, texture2D(u_casters, uv).a) * u_heights.y;
	vec4 block = texture2D(u_buildings, uv);
	float building = step(0.5, block.a) * block.r * u_building.x;
	return max(max(wall, caster), building);
}

void main()
{
	float own = heightAt(v_texCoord);
	float shade = 0.0;
	for (int step_ = 1; step_ <= 56; ++step_)
	{
		float rise = u_building.y * float(step_) / 56.0;
		if (heightAt(v_texCoord + u_reach * rise) >= own + rise - 0.01)
		{
			shade = u_heights.z;
			break;
		}
	}
	gl_FragColor = vec4(0.0, 0.0, 0.0, shade);
}
)GLSL";

	cocos2d::RenderTexture* MakeTarget(const cocos2d::Size& InSize)
	{
		cocos2d::RenderTexture* const Target = cocos2d::RenderTexture::create(static_cast<int>(InSize.width), static_cast<int>(InSize.height), cocos2d::Texture2D::PixelFormat::RGBA8888);
		Target->retain();
		// With the camera's own matrix and the viewport set to the texture, the texture covers exactly the window.
		Target->setKeepMatrix(true);
		return Target;
	}
}

HeightShadowLayer* HeightShadowLayer::Create(cocos2d::Node& InWalls, cocos2d::Node& InWallShadows)
{
	auto* const Layer = new HeightShadowLayer();
	if (!Layer->Setup(InWalls, InWallShadows))
	{
		delete Layer;
		return nullptr;
	}
	Layer->autorelease();
	return Layer;
}

HeightShadowLayer::~HeightShadowLayer()
{
	CC_SAFE_RELEASE(WallHeights);
	CC_SAFE_RELEASE(CasterHeights);
	CC_SAFE_RELEASE(BuildingHeights);
	CC_SAFE_RELEASE(Display);
}

bool HeightShadowLayer::Setup(cocos2d::Node& InWalls, cocos2d::Node& InWallShadows)
{
	if (!cocos2d::Node::init())
	{
		return false;
	}
	Walls = &InWalls;
	WallShadows = &InWallShadows;
	return true;
}

void HeightShadowLayer::visit(cocos2d::Renderer* const InRenderer, const cocos2d::Mat4& InParentTransform, const uint32_t InParentFlags)
{
	DepthLook& Depth{ GameContext::Get<DepthLook>() };
	const model::DepthLookSettings& Settings{ Depth.GetSettings() };
	const float Opacity{ Settings.GetLight().GetShadowOpacity() };
	const bool bOn{ Settings.GetLight().IsHeightPass() && Depth.IsShadowEnabled() && Opacity > 0.0f && getParent() };
	ShadowLayer* const Casters = ShadowLayer::GetCurrent();
	if (bOn || bWasOn)
	{
		WallShadows->setVisible(!bOn);
		if (Casters)
		{
			Casters->setVisible(!bOn);
		}
		bWasOn = bOn;
	}
	if (!bOn)
	{
		return;
	}
	const cocos2d::Size Window{ cocos2d::Director::getInstance()->getWinSize() };
	if (Display && !TargetSize.equals(Window))
	{
		// the window changed size (a resize, a bigger offscreen frame): the height textures must cover the new one
		CC_SAFE_RELEASE_NULL(WallHeights);
		CC_SAFE_RELEASE_NULL(CasterHeights);
		CC_SAFE_RELEASE_NULL(Display);
	}
	if (!Display)
	{
		cocos2d::GLProgram* Program{ cocos2d::GLProgramCache::getInstance()->getGLProgram(ProgramKey) };
		if (!Program)
		{
			Program = cocos2d::GLProgram::createWithByteArrays(cocos2d::ccPositionTextureColor_noMVP_vert, Fragment);
			if (!Program)
			{
				return;
			}
			cocos2d::GLProgramCache::getInstance()->addGLProgram(Program, ProgramKey);
		}
		TargetSize = Window;
		WallHeights = MakeTarget(Window);
		CasterHeights = MakeTarget(Window);
		BuildingHeights = MakeTarget(Window);
		Display = cocos2d::Sprite::createWithTexture(WallHeights->getSprite()->getTexture());
		Display->retain();
		Display->setFlippedY(true);
		Display->setAnchorPoint(cocos2d::Vec2::ZERO);
		Display->setBlendFunc(cocos2d::BlendFunc::ALPHA_NON_PREMULTIPLIED);
		State = cocos2d::GLProgramState::create(Program);
		State->setUniformTexture("u_casters", CasterHeights->getSprite()->getTexture());
		State->setUniformTexture("u_buildings", BuildingHeights->getSprite()->getTexture());
		Display->setGLProgramState(State);
	}

	// The play area clips with a stencil or scissor meant for the window; the off-screen passes must not be clipped by it.
	ClipOffCommand.init(getGlobalZOrder());
	ClipOffCommand.func = [this]()
	{
		bScissorWasOn = glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE;
		bStencilWasOn = glIsEnabled(GL_STENCIL_TEST) == GL_TRUE;
		glDisable(GL_SCISSOR_TEST);
		glDisable(GL_STENCIL_TEST);
	};
	InRenderer->addCommand(&ClipOffCommand);
	const cocos2d::Mat4 World{ getParent()->getNodeToWorldTransform() };
	// The main traversal's transforms, not the nodes' world ones: they differ on a wide window, and a node visited twice in a frame
	// is drawn where the last visit put it.
	const cocos2d::Mat4 FromWorld{ InParentTransform * World.getInversed() };
	WallHeights->beginWithClear(0.0f, 0.0f, 0.0f, 0.0f);
	Walls->visit(InRenderer, InParentTransform, FLAGS_TRANSFORM_DIRTY);
	WallHeights->end();
	const auto IsBuilding = [](const cocos2d::Node& InCaster)
	{
		model::EDepthCaster Kind = model::EDepthCaster::Bullet;
		return GroundShadow::GetKind(InCaster, Kind) && Kind == model::EDepthCaster::Building;
	};
	CasterHeights->beginWithClear(0.0f, 0.0f, 0.0f, 0.0f);
	if (Casters)
	{
		Casters->ForEachCaster([InRenderer, &FromWorld, &IsBuilding](cocos2d::Node& InCaster)
			{
				if (!IsBuilding(InCaster))
				{
					InCaster.visit(InRenderer, FromWorld * InCaster.getParent()->getNodeToWorldTransform(), FLAGS_TRANSFORM_DIRTY);
				} });
	}
	CasterHeights->end();
	BuildingHeights->beginWithClear(0.0f, 0.0f, 0.0f, 0.0f);
	if (Casters)
	{
		Casters->ForEachCaster([InRenderer, &FromWorld, &IsBuilding](cocos2d::Node& InCaster)
			{
				cocos2d::Sprite* const Proxy = IsBuilding(InCaster) ? GroundShadow::FindHeightProxy(InCaster) : nullptr;
				if (Proxy)
				{
					Proxy->setVisible(true);
					Proxy->visit(InRenderer, FromWorld * InCaster.getNodeToWorldTransform(), FLAGS_TRANSFORM_DIRTY);
					Proxy->setVisible(false);
				} });
	}
	BuildingHeights->end();
	ClipRestoreCommand.init(getGlobalZOrder());
	ClipRestoreCommand.func = [this]()
	{
		if (bScissorWasOn)
		{
			glEnable(GL_SCISSOR_TEST);
		}
		if (bStencilWasOn)
		{
			glEnable(GL_STENCIL_TEST);
		}
	};
	InRenderer->addCommand(&ClipRestoreCommand);

	// Where the shadow of one tile of height falls, on screen; the sun is the other way.
	const model::Vec2f Fall{ Settings.GetScreenShadow(1.0f) * (TileSize * World.m[0]) };
	const model::DepthHeights& Heights{ Settings.GetHeights() };
	const float Caster{ Heights.GetCaster(model::EDepthCaster::Hull) + Heights.GetCaster(model::EDepthCaster::Turret) };
	State->setUniformVec2("u_reach", cocos2d::Vec2(-Fall.X / Window.width, -Fall.Y / Window.height));
	const float Building{ Heights.GetCaster(model::EDepthCaster::Building) };
	State->setUniformVec2("u_building", cocos2d::Vec2(Building, std::max(Building, Heights.GetWall(model::EMergeMaterial::Brick))));
	State->setUniformVec3("u_heights", cocos2d::Vec3(Heights.GetWall(model::EMergeMaterial::Brick), Caster, Opacity));
	// The texture holds the window; the same step puts its quad over the window.
	Display->visit(InRenderer, FromWorld, FLAGS_TRANSFORM_DIRTY);
}

} // namespace game::view::cocos
