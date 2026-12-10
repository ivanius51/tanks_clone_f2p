#include "ui/Background.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <numeric>
#include <random>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/base/ConfigNode.h"
#include "model/base/Log.h"
#include "services/ConfigRefs.h"
#include "services/DepthLook.h"
#include "view/cocos/fx/SpriteLight.h"
#include "game/ResourceManifest.h"
#include "ui/Widgets.h"
#include "templates/TContainers.h"

namespace game::view::cocos
{

namespace
{
	const cocos2d::Color4F FloorA(0.13f, 0.15f, 0.12f, 1.0f);
	const cocos2d::Color4F FloorB(0.15f, 0.17f, 0.14f, 1.0f);
	constexpr unsigned FloorVariants = 2;
	const cocos2d::Color4F FrameColor(0.4f, 0.45f, 0.52f, 1.0f);

	FPersistentString BackgroundConfig()
	{
		static const FPersistentString Path = config_refs::ResolveId(ids::configs::Background);
		return Path;
	}

	TArray<int> GroundVariantWeights(const std::string& InTileset)
	{
		TArray<int> Read;
		const model::IConfigNode& Config = GameContext::Get<ConfigReader>().GetConfig(BackgroundConfig());
		const model::IConfigNode* const PerTileset = Config.FindChild("tileset_variant_weights");
		if (PerTileset)
		{
			PerTileset->TryRead(InTileset, Read);
		}
		if (Read.IsEmpty())
		{
			Config.TryRead("ground_variant_weights", Read);
		}
		if (Read.IsEmpty())
		{
			model::Log::Error("Background: \"ground_variant_weights\" is missing in %s", std::string(BackgroundConfig().View()).c_str());
			Read.PushBack(1);
		}
		return Read;
	}

	/** The highest variant that may be turned and mirrored per tile ("rotating_variants" per tileset; 0 = never): the clear tiles, whose light is even. */
	int RotatingVariants(const std::string& InTileset)
	{
		const model::IConfigNode& Config = GameContext::Get<ConfigReader>().GetConfig(BackgroundConfig());
		const model::IConfigNode* const PerTileset = Config.FindChild("rotating_variants");
		int Count = 0;
		if (PerTileset)
		{
			PerTileset->TryRead(InTileset, Count);
		}
		return Count;
	}

	/** Grid of the variants already placed, to keep the same tile (an object, a place) from repeating close by. */
	struct FPlacedGround
	{
		int Width = 0;
		TArray<int> Variants;

		bool IsNear(const int InRow, const int InColumn, const int InVariant, const int Radius) const
		{
			const int Height = Width > 0 ? static_cast<int>(Variants.Size()) / Width : 0;
			for (int Row = std::max(0, InRow - Radius); Row <= std::min(Height - 1, InRow + Radius); ++Row)
			{
				for (int Column = std::max(0, InColumn - Radius); Column <= std::min(Width - 1, InColumn + Radius); ++Column)
				{
					if (Variants[Row * Width + Column] == InVariant)
					{
						return true;
					}
				}
			}
			return false;
		}
	};

	int PickGroundVariant(std::mt19937& InRandom, const TArray<int>& Weights)
	{
		int Roll = static_cast<int>(InRandom() % static_cast<unsigned>(std::max(1, std::accumulate(Weights.begin(), Weights.end(), 0))));
		int Variant = 1;
		for (int Weight : Weights)
		{
			if (Roll < Weight)
			{
				return Variant;
			}
			Roll -= Weight;
			++Variant;
		}
		return 1;
	}

	// ---- the splat ground: one picture of the whole map, a few seamless grounds mixed by smooth noise ----
	float SplatHash(const int InX, const int InY, const unsigned InSeed)
	{
		unsigned Value = static_cast<unsigned>(InX) * 374761393u + static_cast<unsigned>(InY) * 668265263u + InSeed * 2246822519u;
		Value = (Value ^ (Value >> 13)) * 1274126177u;
		return static_cast<float>((Value ^ (Value >> 16)) & 0xFFFFu) / 65535.0f;
	}

	float SplatNoise(const float InX, const float InY, const unsigned InSeed)
	{
		const int CellX = static_cast<int>(std::floor(InX));
		const int CellY = static_cast<int>(std::floor(InY));
		float FractionX = InX - static_cast<float>(CellX);
		float FractionY = InY - static_cast<float>(CellY);
		FractionX = FractionX * FractionX * (3.0f - 2.0f * FractionX);
		FractionY = FractionY * FractionY * (3.0f - 2.0f * FractionY);
		const float Top = SplatHash(CellX, CellY, InSeed) + (SplatHash(CellX + 1, CellY, InSeed) - SplatHash(CellX, CellY, InSeed)) * FractionX;
		const float Bottom = SplatHash(CellX, CellY + 1, InSeed) + (SplatHash(CellX + 1, CellY + 1, InSeed) - SplatHash(CellX, CellY + 1, InSeed)) * FractionX;
		return Top + (Bottom - Top) * FractionY;
	}

	/** Three octaves of value noise, about 0.5 in the middle. */
	float SplatField(const float InX, const float InY, const unsigned InSeed)
	{
		return SplatNoise(InX, InY, InSeed) * 0.6f + SplatNoise(InX * 2.1f + 5.2f, InY * 2.1f + 1.3f, InSeed + 1u) * 0.28f + SplatNoise(InX * 4.3f + 9.1f, InY * 4.3f + 7.7f, InSeed + 2u) * 0.12f;
	}

	float SplatSmooth(const float InLow, const float InHigh, const float InValue)
	{
		const float T = std::clamp((InValue - InLow) / std::max(InHigh - InLow, 0.0001f), 0.0f, 1.0f);
		return T * T * (3.0f - 2.0f * T);
	}

	cocos2d::Sprite* CreateSplatSprite(const unsigned InSeed, const int InColumns, const int InRows, const model::TileMergeSettings::SplatLook& InSplat)
	{
		cocos2d::Image Strip;
		const std::string FullPath = cocos2d::FileUtils::getInstance()->fullPathForFilename(InSplat.Texture);
		if (FullPath.empty() || !Strip.initWithImageFile(FullPath))
		{
			return nullptr;
		}
		const int Size = Strip.getHeight();
		const int Count = std::min(InSplat.Count, Strip.getWidth() / std::max(Size, 1));
		const size_t Stride = Strip.getRenderFormat() == cocos2d::Texture2D::PixelFormat::RGBA8888 ? 4 : (Strip.getRenderFormat() == cocos2d::Texture2D::PixelFormat::RGB888 ? 3 : 0);
		if (Size <= 0 || Count < 2 || Stride == 0 || InColumns <= 0 || InRows <= 0)
		{
			return nullptr;
		}
		const unsigned char* const Source = Strip.getData();
		const int StripWidth = Strip.getWidth();
		const int PixelsPerTile = std::max(8, std::min({ 64, 4096 / InColumns, 4096 / InRows }));
		const int Width = InColumns * PixelsPerTile;
		const int Height = InRows * PixelsPerTile;

		// bilinear read of picture `InIndex` at the world position (in tiles)
		const auto Sample = [&](const int InIndex, const float InTileX, const float InTileY, float* const OutColor)
		{
			float U = InTileX / InSplat.TextureTiles;
			float V = InTileY / InSplat.TextureTiles;
			U = (U - std::floor(U)) * static_cast<float>(Size) - 0.5f;
			V = (V - std::floor(V)) * static_cast<float>(Size) - 0.5f;
			const int X0 = static_cast<int>(std::floor(U));
			const int Y0 = static_cast<int>(std::floor(V));
			const float FractionX = U - static_cast<float>(X0);
			const float FractionY = V - static_cast<float>(Y0);
			for (int Channel = 0; Channel < 3; ++Channel)
			{
				float Value[2][2];
				for (int OffsetY = 0; OffsetY < 2; ++OffsetY)
				{
					for (int OffsetX = 0; OffsetX < 2; ++OffsetX)
					{
						const int X = ((X0 + OffsetX) % Size + Size) % Size + InIndex * Size;
						const int Y = ((Y0 + OffsetY) % Size + Size) % Size;
						Value[OffsetY][OffsetX] = static_cast<float>(Source[(static_cast<size_t>(Y) * static_cast<size_t>(StripWidth) + static_cast<size_t>(X)) * Stride + static_cast<size_t>(Channel)]);
					}
				}
				const float Upper = Value[0][0] + (Value[0][1] - Value[0][0]) * FractionX;
				const float Lower = Value[1][0] + (Value[1][1] - Value[1][0]) * FractionX;
				OutColor[Channel] = Upper + (Lower - Upper) * FractionY;
			}
		};

		TArray<unsigned char> Pixels;
		Pixels.Resize(static_cast<size_t>(Width) * static_cast<size_t>(Height) * 4, 255);
		TArray<float> Height2D;
		Height2D.Resize(static_cast<size_t>(Width) * static_cast<size_t>(Height), 0.0f);
		const float PatchScale = 1.0f / InSplat.PatchTiles;
		for (int Y = 0; Y < Height; ++Y)
		{
			// the picture's first row is the top of the map
			const float TileY = static_cast<float>(InRows) - (static_cast<float>(Y) + 0.5f) / static_cast<float>(PixelsPerTile);
			for (int X = 0; X < Width; ++X)
			{
				const float TileX = (static_cast<float>(X) + 0.5f) / static_cast<float>(PixelsPerTile);
				float Color[3];
				Sample(0, TileX, TileY, Color);
				float Brightness = (Color[0] * 0.299f + Color[1] * 0.587f + Color[2] * 0.114f) / 255.0f;
				for (int Layer = 1; Layer < Count; ++Layer)
				{
					const float Coverage = InSplat.Coverage[Layer - 1];
					if (Coverage <= 0.0f)
					{
						continue;
					}
					float Other[3];
					Sample(Layer, TileX, TileY, Other);
					const float OtherBrightness = (Other[0] * 0.299f + Other[1] * 0.587f + Other[2] * 0.114f) / 255.0f;
					const float Threshold = 0.5f - (Coverage - 0.5f) * 0.4f;
					const float Field = SplatField(TileX * PatchScale + 31.0f * static_cast<float>(Layer), TileY * PatchScale + 17.0f * static_cast<float>(Layer), InSeed * 7u + static_cast<unsigned>(Layer));
					const float Mix = SplatSmooth(Threshold - InSplat.Sharp, Threshold + InSplat.Sharp, Field + (OtherBrightness - Brightness) * InSplat.Detail * 0.5f);
					for (int Channel = 0; Channel < 3; ++Channel)
					{
						Color[Channel] += (Other[Channel] - Color[Channel]) * Mix;
					}
					Brightness += (OtherBrightness - Brightness) * Mix;
				}
				unsigned char* const Out = &Pixels[(static_cast<size_t>(Y) * static_cast<size_t>(Width) + static_cast<size_t>(X)) * 4];
				for (int Channel = 0; Channel < 3; ++Channel)
				{
					Out[Channel] = static_cast<unsigned char>(std::clamp(Color[Channel], 0.0f, 255.0f));
				}
				Height2D[static_cast<size_t>(Y) * static_cast<size_t>(Width) + static_cast<size_t>(X)] = Brightness;
			}
		}
		if (InSplat.Bump > 0.0f)
		{
			// relief: the brightness of the ground is its height; a slope facing the sun (up-left on screen) is lit, the far side darkened
			const auto HeightAt = [&](const int InX, const int InY) { return Height2D[static_cast<size_t>(std::clamp(InY, 0, Height - 1)) * static_cast<size_t>(Width) + static_cast<size_t>(std::clamp(InX, 0, Width - 1))]; };
			for (int Y = 0; Y < Height; ++Y)
			{
				for (int X = 0; X < Width; ++X)
				{
					const float Lit = HeightAt(X + 1, Y + 1) - HeightAt(X - 1, Y - 1);
					const float Gain = std::clamp(1.0f + Lit * InSplat.Bump * 2.5f, 0.6f, 1.5f);
					unsigned char* const Out = &Pixels[(static_cast<size_t>(Y) * static_cast<size_t>(Width) + static_cast<size_t>(X)) * 4];
					for (int Channel = 0; Channel < 3; ++Channel)
					{
						Out[Channel] = static_cast<unsigned char>(std::clamp(static_cast<float>(Out[Channel]) * Gain, 0.0f, 255.0f));
					}
				}
			}
		}
		auto Texture = new (std::nothrow) cocos2d::Texture2D();
		if (!Texture || !Texture->initWithData(Pixels.GetData(), static_cast<ssize_t>(Pixels.Size()), cocos2d::Texture2D::PixelFormat::RGBA8888, Width, Height, cocos2d::Size(static_cast<float>(Width), static_cast<float>(Height))))
		{
			delete Texture;
			return nullptr;
		}
		Texture->autorelease();
		cocos2d::Sprite* const Splat = cocos2d::Sprite::createWithTexture(Texture);
		if (!Splat)
		{
			return nullptr;
		}
		Splat->setAnchorPoint(cocos2d::Vec2::ZERO);
		Splat->setPosition(cocos2d::Vec2::ZERO);
		// the engine divides the pixels by its content scale (HD resources): size by what the sprite reports
		Splat->setScale(static_cast<float>(InColumns) * TileSize / Splat->getContentSize().width);
		// the world grade of the light (the lit shader of the tiles needs normal maps and shows this picture black)
		const model::Color Grade = GameContext::Get<DepthLook>().GetSettings().GetWorldGrade();
		Splat->setColor(cocos2d::Color3B(static_cast<GLubyte>(std::clamp<int>(Grade.R, 0, 255)), static_cast<GLubyte>(std::clamp<int>(Grade.G, 0, 255)), static_cast<GLubyte>(std::clamp<int>(Grade.B, 0, 255))));
		return Splat;
	}

	cocos2d::Node* CreateGroundTile(const std::string& InTileset, const int InRow, const int InColumn, const int InSubdivision, const int InSubRow, const int InSubColumn, std::mt19937& InRandom, const TArray<int>& InWeights, FPlacedGround& InPlaced, const int InRotating, const model::GroundEntry* const InGround, const bool bInMergedFloor, const std::string_view InCovered)
	{
		const bool bIsMerged = InGround && !InGround->Merge.empty() && (bInMergedFloor || InCovered.find(InGround->Merge) != std::string_view::npos);
		const bool bHasFloorFrame = InGround && !InGround->Frame.empty() && !bIsMerged;
		int GroundVariant = 0;
		if (!bHasFloorFrame)
		{
			const int GridRow = InRow * InSubdivision + InSubRow;
			const int GridColumn = InColumn * InSubdivision + InSubColumn;
			constexpr int Attempts = 8;
			for (int Attempt = 0; Attempt < Attempts; ++Attempt)
			{
				GroundVariant = PickGroundVariant(InRandom, InWeights);
				// Common tiles only avoid their direct neighbours; rare ones (objects, places) keep a few tiles apart.
				const bool bRare = GroundVariant <= static_cast<int>(InWeights.Size()) && InWeights[GroundVariant - 1] < 3;
				if (!InPlaced.IsNear(GridRow, GridColumn, GroundVariant, bRare ? 3 : 1))
				{
					break;
				}
			}
			InPlaced.Variants[GridRow * InPlaced.Width + GridColumn] = GroundVariant;
		}
		const std::string CurrentFrame = bHasFloorFrame ? InGround->Frame + "_" + std::to_string(1 + static_cast<int>(InRandom() % FloorVariants))
														: "ground_" + std::to_string(GroundVariant);
		auto CurrentSprite = widgets::CreateFrameSprite(ResourceManifest::GetTilesetFrame(InTileset, CurrentFrame));
		if (!CurrentSprite)
		{
			auto Plain = cocos2d::DrawNode::create();
			Plain->drawSolidRect(cocos2d::Vec2::ZERO, cocos2d::Vec2(TileSize, TileSize), (InRow + InColumn) % 2 ? FloorA : FloorB);
			Plain->setPosition(InColumn * TileSize, InRow * TileSize);
			return Plain;
		}
		if (GroundVariant > 0 && GroundVariant <= InRotating)
		{
			CurrentSprite->setRotation(90.0f * static_cast<float>(InRandom() % 4));
			CurrentSprite->setFlippedX((InRandom() & 1u) != 0);
		}
		CurrentSprite->setScale((TileSize / InSubdivision) / CurrentSprite->getContentSize().width);
		if (InGround && !bHasFloorFrame && !bIsMerged)
		{
			CurrentSprite->setColor(cocos2d::Color3B(InGround->Tint.R, InGround->Tint.G, InGround->Tint.B));
		}
		CurrentSprite->setPosition((InColumn + (InSubColumn + 0.5f) / InSubdivision) * TileSize, (InRow + (InSubRow + 0.5f) / InSubdivision) * TileSize);
		GameContext::Get<SpriteLight>().Apply(*CurrentSprite, 0.0f, model::LitClass::Floor);
		return CurrentSprite;
	}
}

cocos2d::Node* CreateBackground(const unsigned InSeed, const std::string& InTileset, const int InColumns, const int InRows, const TArray<std::string>& InGround, const model::LevelLegend& InLegend, const bool bInMergedFloor, const std::string_view InCovered, const model::TileMergeSettings::SplatLook* const InSplat)
{
	auto CurrentRoot = cocos2d::Node::create();
	std::mt19937 Random(InSeed);
	const TArray<int> Weights = GroundVariantWeights(InTileset);
	const int Subdivision = GameContext::Get<DepthLook>().GetSettings().GetGroundSubdivision();
	const int Rotating = RotatingVariants(InTileset);
	FPlacedGround Placed;
	Placed.Width = InColumns * Subdivision;
	Placed.Variants.Resize(static_cast<size_t>(Placed.Width) * static_cast<size_t>(InRows * Subdivision), 0);

	bool bSplat = false;
	if (InSplat && InSplat->IsEnabled())
	{
		if (cocos2d::Sprite* const Splat = CreateSplatSprite(InSeed, InColumns, InRows, *InSplat))
		{
			CurrentRoot->addChild(Splat);
			bSplat = true;
		}
	}

	for (int Row = 0; Row < InRows; ++Row)
	{
		for (int Column = 0; Column < InColumns; ++Column)
		{
			const int TopRow = InRows - 1 - Row;
			const model::GroundEntry* Ground = nullptr;
			if (TopRow < static_cast<int>(InGround.Size()) && Column < static_cast<int>(InGround[TopRow].size()))
			{
				Ground = InLegend.FindGround(InGround[TopRow][Column]);
			}
			for (int SubRow = 0; SubRow < Subdivision; ++SubRow)
			{
				for (int SubColumn = 0; SubColumn < Subdivision; ++SubColumn)
				{
					// the splat picture is the ground; only cells with their own floor frame still get a tile
					if (bSplat && !(Ground && !Ground->Frame.empty() && !(Ground->Merge.empty() ? false : (bInMergedFloor || InCovered.find(Ground->Merge) != std::string_view::npos))))
					{
						continue;
					}
					CurrentRoot->addChild(CreateGroundTile(InTileset, Row, Column, Subdivision, SubRow, SubColumn, Random, Weights, Placed, Rotating, Ground, bInMergedFloor, InCovered));
				}
			}
		}
	}

	auto CurrentFrame = cocos2d::DrawNode::create();
	CurrentFrame->drawRect(cocos2d::Vec2(1, 1), cocos2d::Vec2(InColumns * TileSize - 1, InRows * TileSize - 1), FrameColor);
	CurrentRoot->addChild(CurrentFrame, 1);
	return CurrentRoot;
}

} // namespace game::view::cocos
