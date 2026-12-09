#include "ui/Background.h"

#include <algorithm>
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

cocos2d::Node* CreateBackground(const unsigned InSeed, const std::string& InTileset, const int InColumns, const int InRows, const TArray<std::string>& InGround, const model::LevelLegend& InLegend, const bool bInMergedFloor, const std::string_view InCovered)
{
	auto CurrentRoot = cocos2d::Node::create();
	std::mt19937 Random(InSeed);
	const TArray<int> Weights = GroundVariantWeights(InTileset);
	const int Subdivision = GameContext::Get<DepthLook>().GetSettings().GetGroundSubdivision();
	const int Rotating = RotatingVariants(InTileset);
	FPlacedGround Placed;
	Placed.Width = InColumns * Subdivision;
	Placed.Variants.Resize(static_cast<size_t>(Placed.Width) * static_cast<size_t>(InRows * Subdivision), 0);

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
