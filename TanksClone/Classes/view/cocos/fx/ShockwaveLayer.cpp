#include "view/cocos/fx/ShockwaveLayer.h"

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "model/base/SimulationClock.h"

namespace game::view::cocos
{
namespace
{
	ShockwaveLayer* GCurrentWaves{ nullptr };

	const char* const WaveVertex = R"(
attribute vec4 a_position;
void main()
{
	gl_Position = a_position;
}
)";

	const char* const WaveFragment = R"(
#ifdef GL_ES
precision mediump float;
#endif
uniform sampler2D u_screen;
uniform vec4 u_view;
uniform vec4 u_wave;
uniform float u_push;
void main()
{
	vec2 Pixel = gl_FragCoord.xy;
	vec2 From = Pixel - u_wave.xy;
	float Distance = length(From);
	float Across = (Distance - u_wave.z) / u_wave.w;
	if (abs(Across) >= 1.0 || Distance < 1.0)
	{
		discard;
	}
	float Shape = 1.0 - Across * Across;
	vec2 Sample = Pixel - From / Distance * (u_push * Shape * Shape);
	Sample = clamp(Sample, u_view.xy + 0.5, u_view.xy + u_view.zw - 0.5);
	vec3 Color = texture2D(u_screen, (Sample - u_view.xy) / u_view.zw).rgb;
	gl_FragColor = vec4(Color * (1.0 + 0.12 * Shape * min(u_push / 8.0, 1.0)), 1.0);
}
)";
}

ShockwaveLayer* ShockwaveLayer::Create()
{
	auto* const Layer = new ShockwaveLayer();
	Layer->init();
	Layer->autorelease();
	return Layer;
}

ShockwaveLayer* ShockwaveLayer::GetCurrent()
{
	return GCurrentWaves;
}

bool ShockwaveLayer::init()
{
	scheduleUpdate();
	return cocos2d::Node::init();
}

ShockwaveLayer::~ShockwaveLayer()
{
	CC_SAFE_RELEASE(Program);
	if (Copy != 0)
	{
		cocos2d::GL::deleteTexture(Copy);
	}
}

void ShockwaveLayer::onEnter()
{
	cocos2d::Node::onEnter();
	GCurrentWaves = this;
}

void ShockwaveLayer::onExit()
{
	if (GCurrentWaves == this)
	{
		GCurrentWaves = nullptr;
	}
	cocos2d::Node::onExit();
}

void ShockwaveLayer::Spawn(const model::ShockwaveDef& InDef, const cocos2d::Vec2& InPosition)
{
	Waves.Spawn(InDef, model::Vec2f(InPosition.x, InPosition.y));
}

void ShockwaveLayer::update(const float InDelta)
{
	// Rings run in game time: they crawl in slow motion.
	Waves.Tick(InDelta * static_cast<float>(GameContext::Get<model::SimulationClock>().GetTimeScale()));
}

void ShockwaveLayer::draw(cocos2d::Renderer* const InRenderer, const cocos2d::Mat4& InTransform, const uint32_t)
{
	if (Waves.GetCount() == 0)
	{
		return;
	}
	ToClip = cocos2d::Director::getInstance()->getMatrix(cocos2d::MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION) * InTransform;
	Command.init(_globalZOrder);
	Command.func = [this]()
	{ Render(); };
	InRenderer->addCommand(&Command);
}

void ShockwaveLayer::Render()
{
	if (!Program)
	{
		Program = cocos2d::GLProgram::createWithByteArrays(WaveVertex, WaveFragment);
		if (!Program)
		{
			return;
		}
		Program->retain();
	}
	GLint View[4];
	glGetIntegerv(GL_VIEWPORT, View);
	if (View[2] <= 0 || View[3] <= 0)
	{
		return;
	}
	if (Copy == 0)
	{
		glGenTextures(1, &Copy);
	}
	cocos2d::GL::bindTexture2D(Copy);
	if (CopyWidth != View[2] || CopyHeight != View[3])
	{
		CopyWidth = View[2];
		CopyHeight = View[3];
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, CopyWidth, CopyHeight, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
	}
	glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, View[0], View[1], View[2], View[3]);

	const auto ToPixel = [this, &View](const float InX, const float InY)
	{
		cocos2d::Vec4 Clip(InX, InY, 0.0f, 1.0f);
		ToClip.transformVector(&Clip);
		return cocos2d::Vec2(View[0] + (Clip.x / Clip.w * 0.5f + 0.5f) * View[2], View[1] + (Clip.y / Clip.w * 0.5f + 0.5f) * View[3]);
	};

	Program->use();
	const GLuint Id{ Program->getProgram() };
	glUniform1i(glGetUniformLocation(Id, "u_screen"), 0);
	glUniform4f(glGetUniformLocation(Id, "u_view"), static_cast<float>(View[0]), static_cast<float>(View[1]), static_cast<float>(View[2]), static_cast<float>(View[3]));
	cocos2d::GL::blendFunc(GL_ONE, GL_ZERO);
	static const GLfloat Screen[] = { -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f };
	cocos2d::GL::enableVertexAttribs(cocos2d::GL::VERTEX_ATTRIB_FLAG_POSITION);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glVertexAttribPointer(cocos2d::GLProgram::VERTEX_ATTRIB_POSITION, 2, GL_FLOAT, GL_FALSE, 0, Screen);
	for (int Index = 0; Index < Waves.GetCount(); ++Index)
	{
		const model::Shockwaves::FWave& Wave{ Waves.Get(Index) };
		const cocos2d::Vec2 Centre{ ToPixel(Wave.Position.X, Wave.Position.Y) };
		const float Tile{ ToPixel(Wave.Position.X + TileSize, Wave.Position.Y).distance(Centre) };
		glUniform4f(glGetUniformLocation(Id, "u_wave"), Centre.x, Centre.y, Wave.GetRadiusTiles() * Tile, std::max(1.0f, Wave.Def.WidthTiles * Tile * 0.5f));
		glUniform1f(glGetUniformLocation(Id, "u_push"), Wave.GetPushTiles() * Tile);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		CC_INCREMENT_GL_DRAWN_BATCHES_AND_VERTICES(1, 4);
	}
}
} // namespace game::view::cocos
