#include "ui/TileMergeGpu.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "core/GameConstants.h"
#include "ui/TileMergeShaders.h"
#include "model/tilemerge/TileMergeField.h"

namespace game::view::cocos
{
namespace
{
	/** A picture the shader tiles (wrapping), retained; null for an empty or missing path. */
	cocos2d::Texture2D* LoadRepeating(const std::string& InPath)
	{
		if (InPath.empty() || !cocos2d::FileUtils::getInstance()->isFileExist(InPath))
		{
			return nullptr;
		}
		cocos2d::Texture2D* const Texture = cocos2d::Director::getInstance()->getTextureCache()->addImage(InPath);
		if (Texture)
		{
			Texture->retain();
			Texture->setTexParameters({ GL_LINEAR, GL_LINEAR, GL_REPEAT, GL_REPEAT });
		}
		return Texture;
	}

	constexpr unsigned SeedPeriod{ 1009 };
	constexpr float SeedScale{ 0.37f };
	constexpr float SeedSecondScale{ 0.61f };

	cocos2d::GLProgramState* MakeState(const std::string& InFragment)
	{
		cocos2d::GLProgram* const Program = cocos2d::GLProgram::createWithByteArrays(cocos2d::ccPositionTextureColor_noMVP_vert, InFragment.c_str());
		if (!Program)
		{
			return nullptr;
		}
		GLint Linked{ GL_FALSE };
		glGetProgramiv(Program->getProgram(), GL_LINK_STATUS, &Linked);
		if (Linked != GL_TRUE)
		{
			cocos2d::log("GPUMERGE shader failed: %s | %s", Program->getFragmentShaderLog().c_str(), Program->getProgramLog().c_str());
			return nullptr;
		}
		cocos2d::GLProgramState* const State = cocos2d::GLProgramState::create(Program);
		State->retain();
		return State;
	}

	cocos2d::Texture2D* MakeTexture(const std::vector<std::uint8_t>& InPixels, const int InWidth, const int InHeight)
	{
		cocos2d::Texture2D* const Texture = new cocos2d::Texture2D();
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		Texture->initWithData(InPixels.data(), static_cast<ssize_t>(InPixels.size()), cocos2d::Texture2D::PixelFormat::RGBA8888, InWidth, InHeight, cocos2d::Size(static_cast<float>(InWidth), static_cast<float>(InHeight)));
		const cocos2d::Texture2D::TexParams Params{ GL_NEAREST, GL_NEAREST, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE };
		Texture->setTexParameters(Params);
		return Texture;
	}
}

TileMergeGpu* TileMergeGpu::Create(const model::TileMergeSettings& InSettings, const unsigned InSeed, const int InSubdivision, const int InFieldColumns, const int InFieldRows, cocos2d::Node* const InColorParent)
{
	TileMergeGpu* const Gpu = new TileMergeGpu(InSeed, InSubdivision, InFieldColumns, InFieldRows);
	if (!Gpu->Build(InSettings, InColorParent))
	{
		delete Gpu;
		return nullptr;
	}
	return Gpu;
}

float TileMergeGpu::MeasureFrameMs(const model::TileMergeSettings& InSettings)
{
	constexpr int Columns{ 128 };
	constexpr int Rows{ 88 };
	constexpr int MeasureSubdivision{ 8 };
	constexpr int TargetWidth{ 1024 };
	constexpr int TargetHeight{ 704 };
	constexpr int Frames{ 3 };
	cocos2d::Node* const Holder = cocos2d::Node::create();
	Holder->retain();
	float Result{ -1.0f };
	{
		const std::unique_ptr<TileMergeGpu> Gpu(Create(InSettings, 1, MeasureSubdivision, Columns, Rows, Holder));
		cocos2d::RenderTexture* const Target = Gpu ? cocos2d::RenderTexture::create(TargetWidth, TargetHeight) : nullptr;
		if (Target)
		{
			Target->retain();
			model::TileMergeField Field;
			Field.Resize(Columns, Rows);
			for (int Row = 0; Row < Rows; ++Row)
			{
				for (int Column = 0; Column < Columns / 2; ++Column)
				{
					Field.SetCellInstant(Column, Row, model::EMergeMaterial::Brick);
				}
			}
			cocos2d::Renderer* const Renderer = cocos2d::Director::getInstance()->getRenderer();
			const auto DrawFrame = [&]()
			{
				Target->beginWithClear(0.0f, 0.0f, 0.0f, 0.0f);
				Holder->visit();
				Target->end();
				Renderer->render();
			};
			Gpu->Upload(Field);
			DrawFrame();
			glFinish();
			const auto Start{ std::chrono::steady_clock::now() };
			for (int Frame = 0; Frame < Frames; ++Frame)
			{
				DrawFrame();
			}
			glFinish();
			Result = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - Start).count() / static_cast<float>(Frames);
			Target->release();
		}
	}
	Holder->release();
	return Result;
}

TileMergeGpu::TileMergeGpu(const unsigned InSeed, const int InSubdivision, const int InFieldColumns, const int InFieldRows)
	: Seed(InSeed)
	, Subdivision(InSubdivision)
	, Columns(InFieldColumns)
	, Rows(InFieldRows)
{
}

TileMergeGpu::~TileMergeGpu()
{
	for (const Layer& Current : Layers)
	{
		if (Current.Quad)
		{
			Current.Quad->removeFromParent();
			Current.Quad->release();
		}
		if (Current.State)
		{
			Current.State->release();
		}
	}
	for (cocos2d::Texture2D* const Texture : { FieldA, FieldB, White, Materials, Canopy, Walls, WallDetail, WallMasks })
	{
		if (Texture)
		{
			Texture->release();
		}
	}
}

bool TileMergeGpu::Build(const model::TileMergeSettings& InSettings, cocos2d::Node* const InColorParent)
{
	Settings = InSettings;
	const std::vector<std::uint8_t> Zero(static_cast<size_t>(Columns) * static_cast<size_t>(Rows) * 4, 0);
	FieldA = MakeTexture(Zero, Columns, Rows);
	FieldB = MakeTexture(Zero, Columns, Rows);
	White = MakeTexture(std::vector<std::uint8_t>(16, 255), 2, 2);
	if (Settings.GetTextureMix() > 0.0f)
	{
		Materials = cocos2d::Director::getInstance()->getTextureCache()->addImage(Settings.GetTexturePath());
		if (Materials)
		{
			Materials->retain();
			Materials->setTexParameters({ GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE });
		}
	}
	WallDetail = LoadRepeating(Settings.GetWallDetailPath());
	WallMasks = LoadRepeating(Settings.GetWallMasksPath());
	return ShowLayer(ELayer::Color, std::string(TileMergeGlslHeader) + TileMergeGlslMaterials + TileMergeGlslColorMain, InColorParent);
}

bool TileMergeGpu::ShowLayer(const ELayer InLayer, const std::string& InFragment, cocos2d::Node* const InParent)
{
	HideLayer(InLayer);
	Layer& Target{ GetLayer(InLayer) };
	if (!Target.State)
	{
		Target.State = MakeState(InFragment);
	}
	if (!Target.State)
	{
		return false;
	}
	const bool bCanopy{ InLayer == ELayer::Canopy || InLayer == ELayer::CanopyShadow };
	Target.State->setUniformTexture("u_field0", FieldA);
	Target.State->setUniformTexture("u_field1", FieldB);
	if (InLayer != ELayer::Shadow)
	{
		Target.State->setUniformTexture("u_materials", Materials && !bCanopy ? Materials : White);
		Target.State->setUniformTexture("u_canopy", bCanopy ? Canopy : White);
		Target.State->setUniformTexture("u_wallDetail", WallDetail && !bCanopy ? WallDetail : White);
		Target.State->setUniformFloat("u_wallDetailMix", WallDetail && !bCanopy ? Settings.GetWallDetailMix() : 0.0f);
		Target.State->setUniformTexture("u_wallMasks", WallMasks && !bCanopy ? WallMasks : White);
		Target.State->setUniformFloat("u_wallMasksOn", WallMasks && !bCanopy ? 1.0f : 0.0f);
	}
	if (bCanopy)
	{
		Target.State->setUniformTexture("u_walls", Walls);
	}
	SetCommonUniforms(Target.State, Settings);

	Target.Quad = cocos2d::Sprite::createWithTexture(White);
	Target.Quad->setAnchorPoint(cocos2d::Vec2::ZERO);
	const float FieldCellSize{ TileSize / static_cast<float>(Subdivision) };
	const cocos2d::Size Points{ Target.Quad->getContentSize() };
	Target.Quad->setScale(static_cast<float>(Columns) * FieldCellSize / Points.width, static_cast<float>(Rows) * FieldCellSize / Points.height);
	Target.Quad->setPosition(0.0f, 0.0f);
	Target.Quad->setBlendFunc(cocos2d::BlendFunc::ALPHA_NON_PREMULTIPLIED);
	Target.Quad->setGLProgramState(Target.State);
	InParent->addChild(Target.Quad);
	// Held here too: when the scene tears down, the parent can be freed before this object, and the quad must outlive that.
	Target.Quad->retain();
	return true;
}

void TileMergeGpu::HideLayer(const ELayer InLayer)
{
	if (cocos2d::Sprite*& Quad = GetLayer(InLayer).Quad)
	{
		Quad->removeFromParent();
		Quad->release();
		Quad = nullptr;
	}
}

void TileMergeGpu::SetCommonUniforms(cocos2d::GLProgramState* const InState, const model::TileMergeSettings& InSettings) const
{
	InState->setUniformVec3("u_texture", cocos2d::Vec3(Materials ? InSettings.GetTextureMix() : 0.0f, InSettings.GetTextureTiles(), InSettings.GetForestTextureTiles()));
	const float SeedPart{ static_cast<float>(Seed % SeedPeriod) * SeedScale };
	InState->setUniformVec4("u_view", cocos2d::Vec4(InSettings.GetTopSquash(), InSettings.GetFrontSquash(), InSettings.GetRisePx(), InSettings.GetBrickTopRows()));
	InState->setUniformFloat("u_groundArt", InSettings.HasGroundArt() ? 1.0f : 0.0f);
	InState->setUniformFloat("u_canopyTiles", InSettings.GetCanopyTextureTiles());
	InState->setUniformFloat("u_patternScale", InSettings.GetPatternScale());
	InState->setUniformVec2("u_cells", cocos2d::Vec2(static_cast<float>(Columns), static_cast<float>(Rows)));
	InState->setUniformVec2("u_seedOffset", cocos2d::Vec2(SeedPart, SeedPart * SeedSecondScale));
	InState->setUniformVec4("u_params0", cocos2d::Vec4(0.0f, static_cast<float>(Subdivision), InSettings.ResolveThreshold(Seed), InSettings.GetThreshold()));
	InState->setUniformVec4("u_params1", cocos2d::Vec4(InSettings.GetRoundness(), InSettings.GetFloorHardBorder(), InSettings.GetHardBorder(), InSettings.GetEdgeLight()));
	InState->setUniformVec4("u_edge", cocos2d::Vec4(InSettings.GetEdgeLightDirX(), InSettings.GetEdgeLightDirY(), InSettings.GetEdgeDark(), InSettings.GetWallBump()));
	InState->setUniformVec4("u_floorLight", cocos2d::Vec4(InSettings.GetFloorEdgeLight(), InSettings.GetFloorEdgeDark(), InSettings.GetFloorBump(), InSettings.GetEdgeLightPx()));
	const model::TileMergeSettings::ShoreLook& Shore{ InSettings.GetShore() };
	InState->setUniformVec4("u_shore0", cocos2d::Vec4(Shore.Width, Shore.Ragged, Shore.Wet, Shore.Halo));
	InState->setUniformVec4("u_shore1", cocos2d::Vec4(Shore.Foam, Shore.Lip, Shore.Puddles, Shore.Splatter));
	InState->setUniformVec4("u_shore2", cocos2d::Vec4(Shore.Soft, Shore.HaloWidth, Shore.HaloCrisp, Shore.HaloColor[0] >= 0.0f ? 1.0f : 0.0f));
	InState->setUniformVec3("u_shore3", cocos2d::Vec3(Shore.HaloColor[0], Shore.HaloColor[1], Shore.HaloColor[2]));
	InState->setUniformVec4("u_shore4", cocos2d::Vec4(Shore.FoamColor[0], Shore.FoamColor[1], Shore.FoamColor[2], Shore.RoadBump));
	InState->setUniformVec4("u_shore5", cocos2d::Vec4(Shore.SandColor[0], Shore.SandColor[1], Shore.SandColor[2], Shore.Sand));
	InState->setUniformVec4("u_params2", cocos2d::Vec4(InSettings.GetSideFacePx(), InSettings.GetPlaster(), InSettings.GetCracks(), InSettings.GetOverlayAmount()));
	const std::array<std::uint8_t, 3>& Overlay{ InSettings.GetOverlayColor() };
	for (int Slot = 0; Slot < 4; ++Slot)
	{
		const model::FloorSeasonTint& Tint{ InSettings.GetSeasonTint(static_cast<model::EMergeMaterial>(static_cast<int>(model::EMergeMaterial::Water) + Slot)) };
		const std::string Index{ std::to_string(Slot) };
		InState->setUniformVec3("u_seasonMul" + Index, cocos2d::Vec3(Tint.Mul[0] / 255.0f, Tint.Mul[1] / 255.0f, Tint.Mul[2] / 255.0f));
		InState->setUniformVec4("u_seasonMix" + Index, cocos2d::Vec4(Tint.Mix[0] / 255.0f, Tint.Mix[1] / 255.0f, Tint.Mix[2] / 255.0f, Tint.Amount));
	}
	InState->setUniformVec3("u_overlayColor", cocos2d::Vec3(static_cast<float>(Overlay[0]) / 255.0f, static_cast<float>(Overlay[1]) / 255.0f, static_cast<float>(Overlay[2]) / 255.0f));
	std::array<float, 8> Hard{};
	std::array<float, 8> Sharp{};
	for (int Index = 0; Index < model::MergeMaterialCount; ++Index)
	{
		const model::EMergeMaterial Kind{ static_cast<model::EMergeMaterial>(Index) };
		Hard[static_cast<size_t>(Index)] = model::IsFloorMaterial(Kind) ? InSettings.GetFloorHardBorder() : (InSettings.GetMaterial(Kind).bHardBorder ? InSettings.GetHardBorder() : 0.0f);
		Sharp[static_cast<size_t>(Index)] = InSettings.GetMaterial(Kind).CornerSharpness;
	}
	InState->setUniformVec4("u_hardA", cocos2d::Vec4(Hard[0], Hard[1], Hard[2], Hard[3]));
	InState->setUniformVec4("u_hardB", cocos2d::Vec4(Hard[4], Hard[5], Hard[6], 0.0f));
	InState->setUniformVec4("u_sharpA", cocos2d::Vec4(Sharp[0], Sharp[1], Sharp[2], Sharp[3]));
	InState->setUniformVec4("u_sharpB", cocos2d::Vec4(Sharp[4], Sharp[5], Sharp[6], 0.0f));
}

void TileMergeGpu::SetShadowParent(cocos2d::Node* const InParent)
{
	HideLayer(ELayer::Shadow);
	if (InParent && Settings.IsShadowEnabled() && ShowLayer(ELayer::Shadow, std::string(TileMergeGlslHeader) + TileMergeGlslShadowMain, InParent))
	{
		ApplyShadowSettings(Settings);
	}
}

void TileMergeGpu::SetOverhangParent(cocos2d::Node* const InParent)
{
	HideLayer(ELayer::Overhang);
	if (InParent && Settings.GetRisePx() > 0.0f)
	{
		ShowLayer(ELayer::Overhang, std::string("#define OVERHANG 1\n") + TileMergeGlslHeader + TileMergeGlslMaterials + TileMergeGlslColorMain, InParent);
	}
}

void TileMergeGpu::SetCanopyShadow(const cocos2d::Vec2& InOffset, const float InOpacity)
{
	CanopyShadowOffset = InOffset;
	CanopyShadowOpacity = InOpacity;
}

void TileMergeGpu::SetCanopyParent(cocos2d::Node* const InParent)
{
	HideLayer(ELayer::CanopyShadow);
	HideLayer(ELayer::Canopy);
	if (!InParent || Settings.GetCanopyTexturePath().empty())
	{
		return;
	}
	if (!Canopy)
	{
		Canopy = cocos2d::Director::getInstance()->getTextureCache()->addImage(Settings.GetCanopyTexturePath());
		if (!Canopy)
		{
			return;
		}
		Canopy->retain();
		Canopy->setTexParameters({ GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE });
	}
	if (!Walls)
	{
		SetCanopyWalls({});
	}
	const std::string Body{ std::string(TileMergeGlslHeader) + TileMergeGlslMaterials + TileMergeGlslColorMain };
	if (!ShowLayer(ELayer::Canopy, "#define CANOPY 1\n" + Body, InParent) || CanopyShadowOpacity <= 0.0f
		|| !ShowLayer(ELayer::CanopyShadow, "#define CANOPY 1\n#define CANOPY_SHADOW 1\n" + Body, InParent))
	{
		return;
	}
	const Layer& Shade{ GetLayer(ELayer::CanopyShadow) };
	Shade.State->setUniformVec4("u_shadow", cocos2d::Vec4(0.0f, 0.0f, 0.0f, CanopyShadowOpacity));
	Shade.Quad->setPosition(CanopyShadowOffset);
	Shade.Quad->setLocalZOrder(-1);
}

void TileMergeGpu::SetCanopyWalls(const TArray<std::uint8_t>& InWalls)
{
	std::vector<std::uint8_t> Pixels(static_cast<size_t>(Columns) * static_cast<size_t>(Rows) * 4, 0);
	for (size_t Cell = 0; Cell < InWalls.Size() && Cell * 4 < Pixels.size(); ++Cell)
	{
		Pixels[Cell * 4] = InWalls[Cell] ? 255 : 0;
	}
	if (!Walls)
	{
		Walls = MakeTexture(Pixels, Columns, Rows);
		Walls->setTexParameters({ GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE });
	}
	else
	{
		Walls->updateWithData(Pixels.data(), 0, 0, Columns, Rows);
	}
	for (const ELayer Which : { ELayer::Canopy, ELayer::CanopyShadow })
	{
		if (cocos2d::GLProgramState* const State = GetLayer(Which).State)
		{
			State->setUniformTexture("u_walls", Walls);
		}
	}
}

void TileMergeGpu::ApplyShadowSettings(const model::TileMergeSettings& InSettings)
{
	cocos2d::GLProgramState* const State = GetLayer(ELayer::Shadow).State;
	if (!State)
	{
		return;
	}
	const float ToField{ static_cast<float>(Subdivision) / 64.0f };
	State->setUniformVec4("u_shadow", cocos2d::Vec4(InSettings.GetShadowOffsetPx() * ToField, InSettings.GetShadowLengthPx() * ToField, InSettings.GetShadowSoft(), InSettings.GetShadowOpacity()));
}

void TileMergeGpu::ApplySettings(const model::TileMergeSettings& InSettings)
{
	Settings = InSettings;
	for (const Layer& Current : Layers)
	{
		if (Current.State)
		{
			SetCommonUniforms(Current.State, Settings);
		}
	}
	ApplyShadowSettings(Settings);
}

void TileMergeGpu::Upload(const model::TileMergeField& InField)
{
	const size_t Count{ static_cast<size_t>(Columns) * static_cast<size_t>(Rows) };
	std::vector<std::uint8_t> First(Count * 4);
	std::vector<std::uint8_t> Second(Count * 4);
	const auto Pack = [](const float InValue)
	{ return static_cast<std::uint8_t>(std::clamp(InValue, 0.0f, 1.0f) * 255.0f + 0.5f); };
	for (int Row = 0; Row < Rows; ++Row)
	{
		for (int Column = 0; Column < Columns; ++Column)
		{
			const size_t Texel{ (static_cast<size_t>(Row) * static_cast<size_t>(Columns) + static_cast<size_t>(Column)) * 4 };
			for (int Material = 0; Material < model::MergeMaterialCount; ++Material)
			{
				const std::uint8_t Value{ Pack(InField.GetValue(static_cast<model::EMergeMaterial>(Material), Column, Row)) };
				std::vector<std::uint8_t>& Target{ Material < 4 ? First : Second };
				Target[Texel + static_cast<size_t>(Material % 4)] = Value;
			}
		}
	}
	// The pitch of a 3-texel row is not a multiple of 8; the unpack alignment left by other uploads would read past the rows.
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	FieldA->updateWithData(First.data(), 0, 0, Columns, Rows);
	FieldB->updateWithData(Second.data(), 0, 0, Columns, Rows);
}
} // namespace game::view::cocos
