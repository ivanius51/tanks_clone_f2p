#include "ui/Background.h"

#include <algorithm>
#include <numeric>
#include <random>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/ConfigNode.h"
#include "model/Log.h"
#include "services/ConfigRefs.h"
#include "services/DepthLook.h"
#include "services/SpriteLight.h"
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
		if ( PerTileset )
		{
			PerTileset->TryRead(InTileset, Read);
		}
		if ( Read.IsEmpty() )
		{
			Config.TryRead("ground_variant_weights", Read);
		}
		if ( Read.IsEmpty() )
		{
			model::Log::Error("Background: \"ground_variant_weights\" is missing in %s", std::string(BackgroundConfig().View()).c_str());
			Read.PushBack(1);
		}
		return Read;
	}

	int PickGroundVariant(std::mt19937& InRandom, const TArray<int>& Weights)
	{
		int Roll = static_cast<int>(InRandom() % static_cast<unsigned>(std::max(1, std::accumulate(Weights.begin(), Weights.end(), 0))));
		int Variant = 1;
		for ( int Weight : Weights )
		{
			if ( Roll < Weight )
			{
				return Variant;
			}
			Roll -= Weight;
			++Variant;
		}
		return 1;
	}

	/** Neighbouring ground tiles overlap by this much, so a fractional camera zoom never shows a gap or a line at a joint. */
	constexpr float GroundOverlap = 1.0f;

	cocos2d::Node* CreateGroundTile(const std::string& InTileset, const int InRow, const int InColumn, const int InSubdivision, const int InSubRow, const int InSubColumn, std::mt19937& InRandom, const TArray<int>& InWeights, const model::GroundEntry* const InGround, const bool bInMergedFloor)
	{
		const bool bIsMerged = bInMergedFloor && InGround && !InGround->Merge.empty();
		const bool bHasFloorFrame = InGround && !InGround->Frame.empty() && !bIsMerged;
		const std::string CurrentFrame = bHasFloorFrame ? InGround->Frame + "_" + std::to_string(1 + static_cast<int>(InRandom() % FloorVariants))
			: "ground_" + std::to_string(PickGroundVariant(InRandom, InWeights));
		auto CurrentSprite = widgets::CreateFrameSprite(ResourceManifest::GetTilesetFrame(InTileset, CurrentFrame));
		if ( !CurrentSprite )
		{
			auto Plain = cocos2d::DrawNode::create();
			Plain->drawSolidRect(cocos2d::Vec2::ZERO, cocos2d::Vec2(TileSize, TileSize), (InRow + InColumn) % 2 ? FloorA : FloorB);
			Plain->setPosition(InColumn * TileSize, InRow * TileSize);
			return Plain;
		}
		CurrentSprite->setScale((TileSize / InSubdivision + GroundOverlap) / CurrentSprite->getContentSize().width);
		if ( InGround && !bHasFloorFrame && !bIsMerged )
		{
			CurrentSprite->setColor(cocos2d::Color3B(InGround->Tint.R, InGround->Tint.G, InGround->Tint.B));
		}
		CurrentSprite->setPosition((InColumn + (InSubColumn + 0.5f) / InSubdivision) * TileSize, (InRow + (InSubRow + 0.5f) / InSubdivision) * TileSize);
		GameContext::Get<SpriteLight>().Apply(*CurrentSprite, 0.0f, model::LitClass::Floor);
		return CurrentSprite;
	}
}

cocos2d::Node* CreateBackground(const unsigned InSeed, const std::string& InTileset, const int InColumns, const int InRows, const TArray<std::string>& InGround, const model::LevelLegend& InLegend, const bool bInMergedFloor)
{
	auto CurrentRoot = cocos2d::Node::create();
	std::mt19937 Random(InSeed);
	const TArray<int> Weights = GroundVariantWeights(InTileset);
	const int Subdivision = GameContext::Get<DepthLook>().GetSettings().GetGroundSubdivision();

	for ( int Row = 0; Row < InRows; ++Row )
	{
		for ( int Column = 0; Column < InColumns; ++Column )
		{
			const int TopRow = InRows - 1 - Row;
			const model::GroundEntry* Ground = nullptr;
			if ( TopRow < static_cast<int>(InGround.Size()) && Column < static_cast<int>(InGround[TopRow].size()) )
			{
				Ground = InLegend.FindGround(InGround[TopRow][Column]);
			}
			for ( int SubRow = 0; SubRow < Subdivision; ++SubRow )
			{
				for ( int SubColumn = 0; SubColumn < Subdivision; ++SubColumn )
				{
					CurrentRoot->addChild(CreateGroundTile(InTileset, Row, Column, Subdivision, SubRow, SubColumn, Random, Weights, Ground, bInMergedFloor));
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
