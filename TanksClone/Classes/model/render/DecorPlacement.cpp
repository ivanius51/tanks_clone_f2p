#include "model/base/Log.h"
#include "model/render/DecorPlacement.h"

#include <algorithm>
#include <cmath>

namespace game::model
{
namespace
{
	constexpr float PlaceJitter{ 0.3f };
	constexpr int MaxCompanions{ 4 };
	constexpr float LeanDegrees{ 9.0f };
	constexpr float MaxTurnDegrees{ 50.0f }; // a lying object never turns more than this to either side: nothing lies upside down or fully sideways
	constexpr float ScaleSpread{ 0.18f };

	/** A small deterministic generator (SplitMix32): the same seed gives the same decor on every platform. */
	class FDecorRandom
	{
	public:
		explicit FDecorRandom(const std::uint32_t InSeed)
			: State(InSeed)
		{
		}

		std::uint32_t Next()
		{
			State += 0x9E3779B9u;
			std::uint32_t Value{ State };
			Value = (Value ^ (Value >> 16)) * 0x85EBCA6Bu;
			Value = (Value ^ (Value >> 13)) * 0xC2B2AE35u;
			return Value ^ (Value >> 16);
		}

		float Unit() { return static_cast<float>(Next() & 0xFFFFFFu) / 16777216.0f; }
		float Range(const float InLow, const float InHigh) { return InLow + (InHigh - InLow) * Unit(); }

	private:
		std::uint32_t State;
	};

	/** Picks an item of the group by weight; -1 when the group has none. */
	int PickItem(const TArray<DecorItemDef>& InItems, const DecorGroup InGroup, FDecorRandom& InRandom, const bool bInAnchor = false)
	{
		float Total{ 0.0f };
		for (const DecorItemDef& Item : InItems)
		{
			Total += Item.Group == InGroup && !(bInAnchor && Item.bCompanion) ? std::max(0.0f, Item.Weight) : 0.0f;
		}
		if (Total <= 0.0f)
		{
			return -1;
		}
		float Roll{ InRandom.Unit() * Total };
		for (std::size_t Index = 0; Index < InItems.Size(); ++Index)
		{
			if (InItems[Index].Group != InGroup || (bInAnchor && InItems[Index].bCompanion))
			{
				continue;
			}
			Roll -= std::max(0.0f, InItems[Index].Weight);
			if (Roll <= 0.0f)
			{
				return static_cast<int>(Index);
			}
		}
		return -1;
	}

	DecorSprite MakeSprite(const TArray<DecorItemDef>& InItems, const int InItem, const float InColumn, const float InRow, FDecorRandom& InRandom)
	{
		// kept inside the map: a sprite that crossed the border would hang over the frame
		DecorSprite Sprite;
		Sprite.Item = InItem;
		Sprite.Column = InColumn;
		Sprite.Row = InRow;
		const DecorItemDef& Def{ InItems[static_cast<std::size_t>(InItem)] };
		// Big objects have their light and shadow painted in: they are neither turned nor mirrored.
		const bool bFixed{ Def.Group == DecorGroup::Big };
		Sprite.bFlip = !bFixed && (InRandom.Next() & 1u) != 0;
		Sprite.Rotation = bFixed ? 0.0f : (Def.bUpright ? InRandom.Range(-LeanDegrees, LeanDegrees) : InRandom.Range(-MaxTurnDegrees, MaxTurnDegrees));
		Sprite.Scale = 1.0f + InRandom.Range(-ScaleSpread, ScaleSpread);
		Sprite.Squash = bFixed ? 1.0f + InRandom.Range(-0.07f, 0.07f) : InRandom.Range(0.7f, 0.85f);
		return Sprite;
	}
}

bool DecorSettings::Load(const IConfigNode& InNode, const std::string& InTileset)
{
	Items.Clear();
	const IConfigNode* const Entry = InNode.FindChild(InTileset);
	if (!Entry)
	{
		return false;
	}
	Entry->TryRead("ground_per_cell", GroundPerCell);
	Entry->TryRead("feet_per_wall", FeetPerWall);
	Entry->TryRead("big_per_cell", BigPerCell);
	Entry->TryRead("patch_per_cell", PatchPerCell);
	Entry->TryRead("mood_amount", MoodAmount);
	Entry->TryRead("big_spacing", BigSpacing);
	if (const IConfigNode* const Ground = Entry->FindChild("grounding"))
	{
		Ground->TryRead("squash", Grounding.Squash);
		Ground->TryRead("contact", Grounding.Contact);
		Ground->TryRead("contact_height", Grounding.ContactHeight);
		Ground->TryRead("cast", Grounding.Cast);
		Ground->TryRead("cast_squash", Grounding.CastSquash);
		Ground->TryRead("cast_skew", Grounding.CastSkew);
		Ground->TryRead("small_darken", Grounding.SmallDarken);
		Ground->TryRead("patch_opacity", Grounding.PatchOpacity);
		TArray<int> PatchTint;
		if (Ground->TryRead("patch_color", PatchTint) && PatchTint.Size() == 3)
		{
			for (std::size_t Channel = 0; Channel < 3; ++Channel)
			{
				Grounding.PatchColor[Channel] = static_cast<std::uint8_t>(std::clamp(PatchTint[Channel], 0, 255));
			}
		}
		TArray<int> Color;
		if (Ground->TryRead("shadow_color", Color) && Color.Size() == 3)
		{
			for (std::size_t Channel = 0; Channel < 3; ++Channel)
			{
				Grounding.ShadowColor[Channel] = static_cast<std::uint8_t>(std::clamp(Color[Channel], 0, 255));
			}
		}
	}
	TArray<int> Channels;
	if (Entry->TryRead("tint", Channels) && Channels.Size() == 3)
	{
		for (std::size_t Channel = 0; Channel < 3; ++Channel)
		{
			Tint[Channel] = static_cast<std::uint8_t>(std::clamp(Channels[Channel], 0, 255));
		}
	}
	if (const IConfigNode* const Node = InNode.FindChild("bend"))
	{
		Node->TryRead("skew_degrees", Bend.SkewDegrees);
		Node->TryRead("squash", Bend.Squash);
		Node->TryRead("reach_tiles", Bend.ReachTiles);
		Node->TryRead("rate", Bend.Rate);
		Bend.Squash = std::clamp(Bend.Squash, 0.0f, 0.9f);
		Bend.ReachTiles = std::max(0.0f, Bend.ReachTiles);
		Bend.Rate = std::max(0.0f, Bend.Rate);
	}
	if (const IConfigNode* const List = Entry->FindChild("items"))
	{
		for (std::size_t Index = 0; Index < List->GetItemCount(); ++Index)
		{
			const IConfigNode* const Node = List->GetItem(Index);
			DecorItemDef Item;
			std::string Group;
			if (!Node->TryRead("frame", Item.Frame) || Item.Frame.empty())
			{
				continue;
			}
			Node->TryRead("group", Group);
			Item.Group = Group == "feet" ? DecorGroup::Feet : Group == "big" ? DecorGroup::Big
														  : Group == "patch" ? DecorGroup::Patch
														  : Group == "prep"	 ? DecorGroup::Prep
																			 : DecorGroup::Ground;
			Node->TryRead("weight", Item.Weight);
			Node->TryRead("size", Item.SizeTiles);
			Node->TryRead("upright", Item.bUpright);
			Node->TryRead("tinted", Item.bTinted);
			Node->TryRead("under", Item.Under);
			Node->TryRead("prep", Item.Prep);
			Node->TryRead("companion", Item.bCompanion);
			Node->TryRead("cast_squash", Item.CastSquash);
			Node->TryRead("cast_shift", Item.CastShift);
			Node->TryRead("cast_scale", Item.CastScale);
			Node->TryRead("cast_rotation", Item.CastRotation);
			Node->TryRead("cast_lift", Item.CastLift);
			Node->TryRead("contact_scale", Item.ContactScale);
			Node->TryRead("contact_width", Item.ContactWidth);
			Node->TryRead("bed", Item.Bed);
			Node->TryRead("name", Item.Name);
			Node->TryRead("lift", Item.Lift);
			Node->TryRead("contact_squash", Item.ContactSquash);
			Node->TryRead("contact_lift", Item.ContactLift);
			Node->TryRead("sink", Item.Sink);
			if (const IConfigNode* const Shadow = Node->FindChild("shadow"))
			{
				std::string Kind;
				Shadow->TryRead("kind", Kind);
				Item.Shadow.Kind = Kind == "stand" ? DecorShadowKind::Stand : Kind == "tuft" ? DecorShadowKind::Tuft
																		  : Kind == "stone"	 ? DecorShadowKind::Stone
																		  : Kind == "lying"	 ? DecorShadowKind::Lying
																							 : DecorShadowKind::None;
				Shadow->TryRead("x", Item.Shadow.X);
				Shadow->TryRead("ground", Item.Shadow.Ground);
				Shadow->TryRead("foot", Item.Shadow.Foot);
				Shadow->TryRead("width", Item.Shadow.Width);
				Shadow->TryRead("flat", Item.Shadow.Flat);
				Shadow->TryRead("tall", Item.Shadow.Tall);
				Shadow->TryRead("thick", Item.Shadow.Thick);
				Shadow->TryRead("reach", Item.Shadow.Reach);
			}
			TArray<int> OwnColor;
			if (Node->TryRead("shadow_color", OwnColor) && OwnColor.Size() == 3)
			{
				for (std::size_t Channel = 0; Channel < 3; ++Channel)
				{
					Item.ShadowColor[Channel] = static_cast<std::uint8_t>(std::clamp(OwnColor[Channel], 0, 255));
				}
				Item.bShadowColor = true;
			}
			std::string Preset;
			if (Node->TryRead("collision", Preset))
			{
				const IConfigNode* const Presets{ InNode.FindChild("collision_presets") };
				const IConfigNode* const Squares{ Presets ? Presets->FindChild(Preset) : nullptr };
				if (!Squares)
				{
					Log::Error("decor %s: unknown collision preset '%s'", Item.Frame.c_str(), Preset.c_str());
				}
				for (std::size_t Square = 0; Squares && Square < Squares->GetItemCount(); ++Square)
				{
					const IConfigNode* const Source{ Squares->GetItem(Square) };
					DecorBlock Block;
					Source->TryRead("x", Block.X);
					Source->TryRead("y", Block.Y);
					Source->TryRead("size", Block.Size);
					Item.Blocks.PushBack(Block);
				}
			}
			Items.PushBack(std::move(Item));
		}
	}
	for (DecorItemDef& Item : Items)
	{
		for (std::size_t Index = 0; Index < Items.Size() && !Item.Prep.empty(); ++Index)
		{
			if (Items[Index].Group == DecorGroup::Prep && Items[Index].Frame == Item.Prep)
			{
				Item.PrepItem = static_cast<int>(Index);
			}
		}
	}
	return !Items.IsEmpty();
}

TArray<DecorFootprint> DecorPlacement::GetFootprint(const DecorSprite& InSprite, const DecorItemDef& InItem)
{
	const float Width{ InItem.SizeTiles * InSprite.Scale };
	TArray<DecorFootprint> Result;
	for (const DecorBlock& Block : InItem.Blocks)
	{
		Result.PushBack(DecorFootprint{ InSprite.Column + Block.X * Width, InSprite.Row - Block.Y * Width, Block.Size * Width });
	}
	return Result;
}

TArray<DecorSprite> DecorPlacement::Place(const int InColumns, const int InRows, const TArray<std::uint8_t>& InBlocked, const TArray<std::uint8_t>& InWalls, const TArray<std::uint8_t>& InFloor, const unsigned InSeed, const DecorSettings& InSettings)
{
	TArray<DecorSprite> Sprites;
	const std::size_t CellCount{ static_cast<std::size_t>(InColumns) * static_cast<std::size_t>(InRows) };
	if (InColumns <= 0 || InRows <= 0 || InSettings.IsEmpty())
	{
		return Sprites;
	}
	const TArray<DecorItemDef>& Items{ InSettings.GetItems() };
	const auto Inside = [&](const int InColumn, const int InRow)
	{
		return InColumn >= 0 && InRow >= 0 && InColumn < InColumns && InRow < InRows;
	};
	const auto Flag = [&](const TArray<std::uint8_t>& InMask, const int InColumn, const int InRow)
	{
		return InMask.Size() >= CellCount && Inside(InColumn, InRow) && InMask[static_cast<std::size_t>(InRow) * static_cast<std::size_t>(InColumns) + static_cast<std::size_t>(InColumn)] != 0;
	};
	const auto IsOpen = [&](const int InColumn, const int InRow)
	{
		return Inside(InColumn, InRow) && !Flag(InBlocked, InColumn, InRow) && !Flag(InWalls, InColumn, InRow) && !Flag(InFloor, InColumn, InRow);
	};

	FDecorRandom Random(InSeed * 2654435761u + 17u);
	TArray<std::uint8_t> BigTaken;
	BigTaken.Resize(CellCount, 0);
	const int Spacing{ std::max(1, InSettings.GetBigSpacing()) };

	for (int Row = 0; Row < InRows; ++Row)
	{
		for (int Column = 0; Column < InColumns; ++Column)
		{
			if (Flag(InWalls, Column, Row) && Inside(Column, Row + 1) && IsOpen(Column, Row + 1) && Random.Unit() < InSettings.GetFeetPerWall())
			{
				// Tufts at the foot of the wall: their base is the wall's lower edge, so they lap over the wall base.
				const int Count{ 1 + static_cast<int>(Random.Next() % 2u) };
				for (int Tuft = 0; Tuft < Count; ++Tuft)
				{
					const int Item{ PickItem(Items, DecorGroup::Feet, Random) };
					if (Item >= 0)
					{
						Sprites.PushBack(MakeSprite(Items, Item, static_cast<float>(Column) + Random.Range(0.1f, 0.9f), static_cast<float>(Row + 1) + Random.Range(0.12f, 0.45f), Random));
					}
				}
			}
			if (!IsOpen(Column, Row))
			{
				continue;
			}
			if (Random.Unit() < InSettings.GetGroundPerCell())
			{
				// A group: an anchor and a few companions close by, so the objects stand in places and are not sprinkled evenly.
				const int Anchor{ PickItem(Items, DecorGroup::Ground, Random, true) };
				if (Anchor >= 0)
				{
					int PrepItem{ Items[static_cast<std::size_t>(Anchor)].PrepItem };
					const float CenterColumn{ static_cast<float>(Column) + Random.Range(0.15f, 0.85f) };
					const float CenterRow{ static_cast<float>(Row) + Random.Range(0.25f, 0.95f) };
					Sprites.PushBack(MakeSprite(Items, Anchor, CenterColumn, CenterRow, Random));
					const int Companions{ static_cast<int>(Random.Next() % static_cast<std::uint32_t>(MaxCompanions + 1)) };
					for (int Companion = 0; Companion < Companions; ++Companion)
					{
						const int Item{ PickItem(Items, DecorGroup::Ground, Random) };
						if (Item >= 0)
						{
							Sprites.PushBack(MakeSprite(Items, Item, CenterColumn + Random.Range(-PlaceJitter, PlaceJitter), CenterRow + Random.Range(-PlaceJitter, PlaceJitter), Random));
							PrepItem = PrepItem >= 0 ? PrepItem : Items[static_cast<std::size_t>(Item)].PrepItem;
						}
					}
					if (PrepItem >= 0)
					{
						// the ground under the cluster is a little changed: darker turf under grass and flowers
						DecorSprite Prepared{ MakeSprite(Items, PrepItem, CenterColumn, CenterRow, Random) };
						Prepared.Scale = Random.Range(0.85f, 1.25f);
						Sprites.PushBack(Prepared);
					}
				}
			}
			if (Random.Unit() < InSettings.GetPatchPerCell())
			{
				const int Item{ PickItem(Items, DecorGroup::Patch, Random) };
				if (Item >= 0)
				{
					DecorSprite Patch{ MakeSprite(Items, Item, static_cast<float>(Column) + Random.Range(0.0f, 1.0f), static_cast<float>(Row) + Random.Range(0.0f, 1.0f), Random) };
					Patch.Scale = Random.Range(0.8f, 1.5f);
					Sprites.PushBack(Patch);
				}
			}
			if (Random.Unit() < InSettings.GetBigPerCell() && IsOpen(Column + 1, Row) && IsOpen(Column - 1, Row) && IsOpen(Column, Row + 1) && IsOpen(Column, Row - 1))
			{
				bool bClear{ true };
				for (int NearRow = Row - Spacing; NearRow <= Row + Spacing && bClear; ++NearRow)
				{
					for (int NearColumn = Column - Spacing; NearColumn <= Column + Spacing; ++NearColumn)
					{
						bClear = !Flag(BigTaken, NearColumn, NearRow);
						if (!bClear)
						{
							break;
						}
					}
				}
				const int Item{ bClear ? PickItem(Items, DecorGroup::Big, Random) : -1 };
				// A solid footprint needs the corners open too, so that it never narrows a passage.
				const bool bCorners{ IsOpen(Column - 1, Row - 1) && IsOpen(Column + 1, Row - 1) && IsOpen(Column - 1, Row + 1) && IsOpen(Column + 1, Row + 1) };
				if (Item >= 0 && (bCorners || Items[static_cast<std::size_t>(Item)].Blocks.IsEmpty()))
				{
					BigTaken[static_cast<std::size_t>(Row) * static_cast<std::size_t>(InColumns) + static_cast<std::size_t>(Column)] = 1;
					const DecorItemDef& Def{ Items[static_cast<std::size_t>(Item)] };
					const float BaseRow{ static_cast<float>(Row) + (Def.bUpright ? 0.8f : 0.55f) };
					if (Def.PrepItem >= 0)
					{
						// bare, trampled soil under a bush or a rock
						DecorSprite Prepared{ MakeSprite(Items, Def.PrepItem, static_cast<float>(Column) + 0.5f, static_cast<float>(Row) + 0.6f, Random) };
						Prepared.Scale = Random.Range(0.9f, 1.2f);
						Sprites.PushBack(Prepared);
					}
					Sprites.PushBack(MakeSprite(Items, Item, static_cast<float>(Column) + 0.5f, BaseRow, Random));
				}
			}
		}
	}
	// Big objects stand on their own: nothing small lies on or right next to them (their prepared soil stays).
	TArray<DecorSprite> Result;
	for (const DecorSprite& Sprite : Sprites)
	{
		bool bNearBig{ false };
		const DecorGroup Group{ Items[static_cast<std::size_t>(Sprite.Item)].Group };
		if (Group == DecorGroup::Ground || Group == DecorGroup::Feet)
		{
			for (const DecorSprite& Other : Sprites)
			{
				if (Items[static_cast<std::size_t>(Other.Item)].Group == DecorGroup::Big && std::abs(Other.Column - Sprite.Column) < 1.3f && std::abs(Other.Row - Sprite.Row) < 1.3f)
				{
					bNearBig = true;
					break;
				}
			}
		}
		if (!bNearBig)
		{
			Result.PushBack(Sprite);
		}
	}
	return Result;
}
} // namespace game::model
