#include "tests/Galleries.h"
#include "ui/CocosConvert.h"
#include "tests/NodeOf.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>

#include "core/ConfigReader.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "view/cocos/fx/Effects.h"
#include "game/level/EnemyCatalog.h"
#include "game/level/LevelLoader.h"
#include "game/ObjectsFactory.h"
#include "game/ai/TankAi.h"
#include "game/components/Buff.h"
#include "game/TankStateScript.h"
#include "game/objects/Vehicle.h"
#include "model/ai/AiTactic.h"
#include "model/base/Log.h"
#include "scenes/GameScene.h"
#include "services/ConfigRefs.h"
#include "services/DepthLook.h"
#include "services/ProfileManager.h"
#include "services/StringsManager.h"
#include "ui/Widgets.h"
#include "templates/TContainers.h"

namespace game
{
namespace tests
{

	namespace
	{
		constexpr float SetUpDelay{ 1.0f };
		constexpr float DefaultEffectInterval{ 0.7f };
		constexpr float DefaultLightSeconds{ 2.5f };
		constexpr float LabelFontSize{ 11.0f };
		constexpr float LabelDrop{ 0.7f };	  // tiles under the tank or effect
		constexpr float FaceDistance{ 0.5f }; // tiles from a tile centre to its face
		constexpr int LabelZ{ 100 };
		const char* const SetUpKey = "gallery_set_up";
		const char* const EffectsKey = "gallery_effects";
		const char* const WrecksKey = "gallery_wrecks";
		const char* const LightKey = "gallery_light";
		constexpr int PickerZ{ 1000 };
		const char* const AdvanceKey = "gallery_advance";
		constexpr float DefaultLevelSeconds{ 12.0f };
		constexpr int PresetCount{ 4 };
		constexpr int PresetSaved{ -1 };
		constexpr int PresetAll{ PresetCount }; // every preset in turn
		const char* const PresetNames[PresetCount] = { "Low", "Middle", "High", "Ultra" };

		int PresetChoice{ PresetSaved };
		std::optional<int> SavedQuality; // the profile's preset before a gallery overrode it
		std::string CurrentGalleryId;	 // the gallery on screen, replayed when the preset changes
		bool bSwitching{ false };		 // one gallery scene replacing another: the preset must stay

		std::string PresetChoiceName()
		{
			return PresetChoice == PresetSaved ? "Saved" : PresetChoice == PresetAll ? "All" : PresetNames[PresetChoice];
		}

		struct GalleryEffect
		{
			std::string Label;
			std::string Effect;
			int Column{ 0 };
			int Row{ 0 };
			std::string Enemy;			 // a tank to stand on the tile, for effects that hit armor
			TArray<cocos2d::Vec2> Shots; // shot directions to replay in turn
		};

		struct Grid
		{
			int FirstColumn{ 1 };
			int FirstRow{ 1 };
			int Columns{ 7 };
			int StepTiles{ 2 };

			void Cell(const size_t InIndex, int& OutColumn, int& OutRow) const
			{
				OutColumn = FirstColumn + static_cast<int>(InIndex) % Columns * StepTiles;
				OutRow = FirstRow + static_cast<int>(InIndex) / Columns * StepTiles;
			}
		};

		struct Gallery
		{
			std::string Level;
			TArray<std::string> Levels; // shown in turn when there is more than one
			float LevelSeconds{ DefaultLevelSeconds };
			std::string Enemy;
			Grid Layout;
			TArray<TankState> States;
			bool bAllEnemies{ false };
			bool bWrecks{ false };
			float WreckInterval{ 6.0f };
			float WreckDelay{ 1.0f };
			TArray<GalleryEffect> Effects;
			float EffectInterval{ DefaultEffectInterval };
			TArray<float> LightAngles;
			float LightSeconds{ DefaultLightSeconds };
		};

		cocos2d::Vec2 ReadVec(const model::IConfigNode& InNode)
		{
			return cocos2d::Vec2(static_cast<float>(InNode.GetItem(0)->ReadNumber().value_or(0.0)), static_cast<float>(InNode.GetItem(1)->ReadNumber().value_or(0.0)));
		}

		TArray<cocos2d::Vec2> ReadVecList(const model::IConfigNode* const InList)
		{
			TArray<cocos2d::Vec2> Result;
			for (size_t Index = 0; InList && Index < InList->GetItemCount(); ++Index)
			{
				Result.PushBack(ReadVec(*InList->GetItem(Index)));
			}
			return Result;
		}

		int ReadInt(const model::IConfigNode& InNode, std::string_view InKey, const int InDefault)
		{
			return static_cast<int>(InNode.GetValueOr(InKey, static_cast<float>(InDefault)));
		}

		Gallery LoadGallery(const std::string& InPath)
		{
			Gallery Result;
			const model::IConfigNode& Root{ GameContext::Get<ConfigReader>().GetConfig(InPath) };
			Result.Level = std::string(config_refs::ResolveName(Root.GetValueOr("level", std::string())).View());
			Result.LevelSeconds = Root.GetValueOr("level_seconds", Result.LevelSeconds);
			if (const model::IConfigNode* const Levels = Root.FindChild("levels"))
			{
				for (size_t Index = 0; Index < Levels->GetItemCount(); ++Index)
				{
					Result.Levels.PushBack(std::string(config_refs::ResolveName(Levels->GetItem(Index)->ReadString().value_or(std::string())).View()));
				}
			}
			if (!Result.Levels.IsEmpty() && Result.Level.empty())
			{
				Result.Level = Result.Levels[0];
			}
			Result.Enemy = Root.GetValueOr("enemy", std::string("Basic"));
			Result.Layout.FirstColumn = ReadInt(Root, "first_column", Result.Layout.FirstColumn);
			Result.Layout.FirstRow = ReadInt(Root, "first_row", Result.Layout.FirstRow);
			Result.Layout.Columns = std::max(1, ReadInt(Root, "columns", Result.Layout.Columns));
			Result.Layout.StepTiles = ReadInt(Root, "step_tiles", Result.Layout.StepTiles);
			Result.bAllEnemies = Root.GetValueOr("all_enemies", false);
			Result.bWrecks = Root.GetValueOr("wrecks", false);
			Result.WreckInterval = Root.GetValueOr("wreck_interval", Result.WreckInterval);
			Result.WreckDelay = Root.GetValueOr("wreck_delay", Result.WreckDelay);
			Result.EffectInterval = Root.GetValueOr("effect_interval", Result.EffectInterval);
			Result.LightSeconds = Root.GetValueOr("light_seconds", Result.LightSeconds);
			if (const model::IConfigNode* const Angles = Root.FindChild("light_angles"))
			{
				for (size_t Index = 0; Index < Angles->GetItemCount(); ++Index)
				{
					Result.LightAngles.PushBack(static_cast<float>(Angles->GetItem(Index)->ReadNumber().value_or(0.0)));
				}
			}
			if (const model::IConfigNode* const States = Root.FindChild("states"))
			{
				for (size_t Index = 0; Index < States->GetItemCount(); ++Index)
				{
					const model::IConfigNode& Node{ *States->GetItem(Index) };
					TankState State{ TankStateScript::FromNode(Node) };
					Result.States.PushBack(State);
				}
			}
			if (const model::IConfigNode* const Effects = Root.FindChild("effects"))
			{
				for (size_t Index = 0; Index < Effects->GetItemCount(); ++Index)
				{
					const model::IConfigNode& Node{ *Effects->GetItem(Index) };
					GalleryEffect Effect;
					Effect.Label = Node.GetValueOr("label", std::string());
					Effect.Effect = Node.GetValueOr("effect", std::string());
					Effect.Enemy = Node.GetValueOr("enemy", std::string());
					if (const model::IConfigNode* const Tile = Node.FindChild("tile"))
					{
						const cocos2d::Vec2 TileVec{ ReadVec(*Tile) };
						Effect.Column = static_cast<int>(TileVec.x);
						Effect.Row = static_cast<int>(TileVec.y);
					}
					Effect.Shots = ReadVecList(Node.FindChild("shots"));
					if (Effect.Shots.IsEmpty())
					{
						Effect.Shots = { { 0.0f, -1.0f }, { -1.0f, 0.0f }, { 0.0f, 1.0f }, { 1.0f, 0.0f } };
					}
					Result.Effects.PushBack(Effect);
				}
			}
			return Result;
		}

		cocos2d::Vec2 TileCenter(const int InColumn, const int InRow)
		{
			return cocos2d::Vec2((InColumn + 0.5f) * TileSize, (GridRows - 1 - InRow + 0.5f) * TileSize);
		}

		cocos2d::Vec2 FindPlayerTile(const LevelData& InLevel)
		{
			for (size_t Row = 0; Row < InLevel.Rows.Size(); ++Row)
			{
				const size_t Column{ InLevel.Rows[Row].find(tiles::PlayerSpawn) };
				if (Column != std::string::npos)
				{
					return TileCenter(static_cast<int>(Column), static_cast<int>(Row));
				}
			}
			return cocos2d::Vec2::ZERO;
		}

		/** Places things on the gallery level: positions are level tiles, lined up with the map through the player tank. */
		class GalleryBuilder
		{
		public:
			GalleryBuilder(cocos2d::Node& InWorld, const cocos2d::Vec2& InOffset)
				: World(InWorld)
				, Offset(InOffset)
			{
			}

			cocos2d::Vec2 At(const int InColumn, const int InRow) const
			{
				return TileCenter(InColumn, InRow) + Offset;
			}

			Vehicle* AddTank(const std::string& InEnemyId, const cocos2d::Vec2& InPosition) const
			{
				const EnemyDef* const Enemy = GameContext::Get<EnemyCatalog>().Find(InEnemyId);
				if (!Enemy)
				{
					return nullptr;
				}
				model::JsonValue::Object Overrides;
				Overrides.InsertOrAssign("position", model::JsonValue(model::Vec2f{ InPosition.x, InPosition.y }));
				FVehicleHandle CurrentTank{ GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(Enemy->ConfigId.View(), &World, Overrides) };
				if (CurrentTank)
				{
					CurrentTank->SetFrozen(true);
				}
				return CurrentTank.Get();
			}

			void AddLabel(const std::string& InText, const cocos2d::Vec2& InPosition) const
			{
				cocos2d::Label* const Caption = cocos2d::Label::createWithSystemFont(InText, "Arial", LabelFontSize);
				Caption->setPosition(InPosition - cocos2d::Vec2(0.0f, TileSize * LabelDrop));
				World.addChild(Caption, LabelZ);
			}

			cocos2d::Node& GetWorld() const
			{
				return World;
			}

		private:
			cocos2d::Node& World;
			cocos2d::Vec2 Offset;
		};

		void AddStates(const Gallery& InGallery, const GalleryBuilder& InBuilder)
		{
			for (size_t Index = 0; Index < InGallery.States.Size(); ++Index)
			{
				int Column{ 0 };
				int Row{ 0 };
				InGallery.Layout.Cell(Index, Column, Row);
				const cocos2d::Vec2 Position{ InBuilder.At(Column, Row) };
				if (Vehicle* const CurrentTank = InBuilder.AddTank(InGallery.Enemy, Position))
				{
					TankStateScript::Apply(*CurrentTank, InGallery.States[Index]);
					InBuilder.AddLabel(InGallery.States[Index].Label, Position);
				}
			}
		}

		void AddAllEnemies(const Gallery& InGallery, const GalleryBuilder& InBuilder)
		{
			const auto& Enemies{ GameContext::Get<EnemyCatalog>().GetAll() };
			for (size_t Index = 0; Index < Enemies.Size(); ++Index)
			{
				int Column{ 0 };
				int Row{ 0 };
				InGallery.Layout.Cell(Index, Column, Row);
				const cocos2d::Vec2 Position{ InBuilder.At(Column, Row) };
				if (InBuilder.AddTank(std::string(Enemies[Index].Id.View()), Position))
				{
					InBuilder.AddLabel(std::string(Enemies[Index].Id.View()), Position);
				}
			}
		}

		// Every enemy type, killed again and again: even rows by an exact kill, odd rows by a big overkill (a 1 HP wreck).
		void AddWrecks(const Gallery& InGallery, const GalleryBuilder& InBuilder)
		{
			const auto& Enemies{ GameContext::Get<EnemyCatalog>().GetAll() };
			for (size_t Index = 0; Index < Enemies.Size(); ++Index)
			{
				int Column{ 0 };
				int Row{ 0 };
				InGallery.Layout.Cell(Index, Column, Row);
				InBuilder.AddLabel(std::string(Enemies[Index].Id.View()), InBuilder.At(Column, Row));
			}
			auto Round{ std::make_shared<int>(0) };
			auto Spawn = [InGallery, InBuilder, Round](float)
			{
				const auto& All = GameContext::Get<EnemyCatalog>().GetAll();
				for (size_t Index = 0; Index < All.Size(); ++Index)
				{
					int Column{ 0 };
					int Row{ 0 };
					InGallery.Layout.Cell(Index, Column, Row);
					Vehicle* const Victim = InBuilder.AddTank(std::string(All[Index].Id.View()), InBuilder.At(Column, Row));
					if (!Victim || !Victim->GetVisual())
					{
						continue;
					}
					const bool bOverkill{ (*Round + Row / InGallery.Layout.StepTiles) % 2 == 1 };
					tests::NodeOf(*Victim)->runAction(cocos2d::Sequence::create(cocos2d::DelayTime::create(InGallery.WreckDelay),
						cocos2d::CallFunc::create([Victim, bOverkill]()
							{
						Victim->SetHealth(1);
						Victim->ApplyDamage(1 + (bOverkill ? Victim->GetMaxHealth() : 0), ETeam::Player); }),
						nullptr));
				}
				++*Round;
			};
			Spawn(0.0f);
			InBuilder.GetWorld().schedule(Spawn, InGallery.WreckInterval, WrecksKey);
		}

		void AddEffects(const Gallery& InGallery, const GalleryBuilder& InBuilder)
		{
			if (InGallery.Effects.IsEmpty())
			{
				return;
			}
			for (const GalleryEffect& Effect : InGallery.Effects)
			{
				const cocos2d::Vec2 Position{ InBuilder.At(Effect.Column, Effect.Row) };
				if (!Effect.Enemy.empty())
				{
					InBuilder.AddTank(Effect.Enemy, Position);
				}
				InBuilder.AddLabel(Effect.Label, Position);
			}
			auto Turn{ std::make_shared<size_t>(0) };
			cocos2d::Node* const World = &InBuilder.GetWorld();
			World->schedule([InGallery, InBuilder, Turn](float)
				{
			for (const GalleryEffect& Effect : InGallery.Effects)
			{
				const cocos2d::Vec2 Shot{ Effect.Shots[*Turn % Effect.Shots.Size()] };
				const cocos2d::Vec2 Face{ InBuilder.At(Effect.Column, Effect.Row) - Shot * (TileSize * FaceDistance) };
				view::cocos::effects::Play(Effect.Effect, &InBuilder.GetWorld(), Face, Shot);
			}
			++*Turn; }, InGallery.EffectInterval, EffectsKey);
		}

		// The light turns through the listed azimuths in turn, so every tank is seen lit from each side.
		void AddLightCycle(const Gallery& InGallery, const GalleryBuilder& InBuilder)
		{
			if (InGallery.LightAngles.IsEmpty())
			{
				return;
			}
			cocos2d::Label* const Caption = cocos2d::Label::createWithSystemFont("", "Arial", LabelFontSize);
			Caption->setPosition(InBuilder.At(InGallery.Layout.FirstColumn, InGallery.Layout.FirstRow) + cocos2d::Vec2(0.0f, TileSize));
			InBuilder.GetWorld().addChild(Caption, LabelZ);
			auto Turn{ std::make_shared<size_t>(0) };
			const auto TurnLight = [Angles = InGallery.LightAngles, Caption, Turn](float)
			{
				const float Azimuth = Angles[*Turn % Angles.Size()];
				GameContext::Get<DepthLook>().EditSettings().GetLight().SetAzimuthDeg(Azimuth);
				Caption->setString(cocos2d::StringUtils::format("light from %.0f deg", Azimuth));
				++*Turn;
			};
			TurnLight(0.0f);
			InBuilder.GetWorld().schedule(TurnLight, InGallery.LightSeconds, CC_REPEAT_FOREVER, 0.0f, LightKey);
		}

		/** The scene being left stays alive through the fade, so its wreck, effect and light timers must stop first or they keep filling the next gallery. */
		void StopGalleryTimers(cocos2d::Node& InNode)
		{
			InNode.unschedule(WrecksKey);
			InNode.unschedule(EffectsKey);
			InNode.unschedule(LightKey);
			for (cocos2d::Node* const Child : InNode.getChildren())
			{
				StopGalleryTimers(*Child);
			}
		}

		void SetUpGallery(const Gallery& InGallery, const LevelData& InLevel, const std::string& InCaption)
		{
			Vehicle* Player{ nullptr };
			GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&Player](Vehicle& InTank)
				{
			if (InTank.GetTeam() == ETeam::Player)
			{
				Player = &InTank;
			} });
			if (!Player || !Player->GetVisual() || !tests::NodeOf(*Player)->getParent())
			{
				return;
			}
			const GalleryBuilder Builder(*tests::NodeOf(*Player)->getParent(), view::cocos::ToCocos(Player->GetPosition()) - FindPlayerTile(InLevel));
			if (!InCaption.empty())
			{
				cocos2d::Label* const Caption = cocos2d::Label::createWithSystemFont(InCaption, "Arial", LabelFontSize * 1.5f);
				Caption->setPosition(Builder.At(0, 0) + cocos2d::Vec2(TileSize * 2.0f, -TileSize * 0.5f));
				Builder.GetWorld().addChild(Caption, LabelZ);
			}
			AddStates(InGallery, Builder);
			if (InGallery.bAllEnemies)
			{
				AddAllEnemies(InGallery, Builder);
			}
			if (InGallery.bWrecks)
			{
				AddWrecks(InGallery, Builder);
			}
			AddEffects(InGallery, Builder);
			AddLightCycle(InGallery, Builder);
		}
	}

	TArray<GalleryEntry> Galleries::GetAll()
	{
		TArray<GalleryEntry> Result;
		const model::IConfigNode& Root{ GameContext::Get<ConfigReader>().GetConfig(config_refs::ResolveId(ids::configs::Galleries)) };
		if (const model::IConfigNode* const List = Root.FindChild("galleries"))
		{
			for (size_t Index = 0; Index < List->GetItemCount(); ++Index)
			{
				const model::IConfigNode& Node{ *List->GetItem(Index) };
				Result.PushBack({ Node.GetValueOr("id", std::string()), Node.GetValueOr("name", std::string()), std::string(config_refs::ResolveName(Node.GetValueOr("config", std::string())).View()) });
			}
		}
		return Result;
	}

	void Galleries::RestoreQuality()
	{
		if (SavedQuality)
		{
			GameContext::Get<ProfileManager>().GetSettings().GraphicsQualityLevel = *SavedQuality;
			SavedQuality.reset();
		}
	}

	namespace
	{
		/** Opens one gallery step: a level and a graphics preset. When there is more to show, a timer moves on to the next step. */
		void PlayStep(const std::string& InId, const size_t InLevelIndex, const int InPresetStep)
		{
			const TArray<GalleryEntry> All{ Galleries::GetAll() };
			const auto Found = std::find_if(All.begin(), All.end(), [&InId](const GalleryEntry& InEntry)
				{ return InEntry.Id == InId; });
			if (Found == All.end())
			{
				model::Log::Error("Galleries: no gallery %s", InId.c_str());
				return;
			}
			if (cocos2d::Scene* const Leaving = cocos2d::Director::getInstance()->getRunningScene())
			{
				StopGalleryTimers(*Leaving);
			}
			Gallery CurrentGallery{ LoadGallery(Found->Config) };
			const size_t LevelCount{ std::max<size_t>(1, CurrentGallery.Levels.Size()) };
			const size_t LevelIndex{ InLevelIndex % LevelCount };
			if (!CurrentGallery.Levels.IsEmpty())
			{
				CurrentGallery.Level = CurrentGallery.Levels[LevelIndex];
			}
			const int Preset{ PresetChoice == PresetAll ? InPresetStep % PresetCount : PresetChoice };
			std::string Caption;
			if (Preset >= 0)
			{
				if (!SavedQuality)
				{
					SavedQuality = GameContext::Get<ProfileManager>().GetSettings().GraphicsQualityLevel;
				}
				GameContext::Get<ProfileManager>().GetSettings().GraphicsQualityLevel = Preset;
				Caption = std::string("preset: ") + PresetNames[Preset];
			}
			else
			{
				Galleries::RestoreQuality();
			}
			LevelData CurrentLevel;
			LevelLoader::Load(CurrentGallery.Level, CurrentLevel);
			if (LevelCount > 1)
			{
				Caption += (Caption.empty() ? "" : "  ") + std::string("level: ") + CurrentLevel.Tileset;
			}
			cocos2d::Scene* const Scene = view::cocos::GameScene::CreateForTest(CurrentLevel, false);
			if (auto* const Game = view::cocos::SceneCast<view::cocos::GameScene>(Scene))
			{
				Game->SetFitMap(true);
				Game->AddPauseButton(GameContext::Get<StringsManager>().GetString("DEBUG_GALLERIES"), [Game]()
					{ Galleries::ShowPicker(*Game, PickerZ); });
			}
			CurrentGalleryId = InId;
			bSwitching = true;
			Scene->setOnEnterCallback([]()
				{ bSwitching = false; });
			Scene->setOnExitCallback([]()
				{
					if (!bSwitching)
					{
						CurrentGalleryId.clear();
						Galleries::RestoreQuality();
					} });
			cocos2d::Director::getInstance()->replaceScene(Scene);
			cocos2d::Scheduler* const Scheduler = cocos2d::Director::getInstance()->getScheduler();
			Scheduler->unschedule(SetUpKey, cocos2d::Director::getInstance());
			Scheduler->schedule([CurrentGallery, CurrentLevel, Caption](float)
				{ SetUpGallery(CurrentGallery, CurrentLevel, Caption); }, cocos2d::Director::getInstance(), 0.0f, 0, SetUpDelay, false, SetUpKey);
			if (LevelCount > 1 || PresetChoice == PresetAll)
			{
				const size_t Next{ LevelIndex + 1 };
				const int NextPreset{ Next >= LevelCount ? InPresetStep + 1 : InPresetStep };
				Scene->scheduleOnce([InId, Next, NextPreset, LevelCount](float)
					{ PlayStep(InId, Next >= LevelCount ? 0 : Next, NextPreset); }, CurrentGallery.LevelSeconds, AdvanceKey);
			}
		}
	}

	void Galleries::Play(const std::string_view InId)
	{
		PlayStep(std::string(InId), 0, 0);
	}

	void Galleries::ShowPicker(cocos2d::Node& InScene, const int InZOrder)
	{
		auto& Strings{ GameContext::Get<StringsManager>() };
		TArray<view::cocos::widgets::Overlay::ButtonSpec> Buttons;
		for (const GalleryEntry& Entry : GetAll())
		{
			const std::string Id{ Entry.Id };
			Buttons.PushBack({ Strings.GetString(Entry.NameKey), [Id]()
				{ Play(Id); } });
		}
		auto Shown{ std::make_shared<cocos2d::Node*>(nullptr) };
		cocos2d::Node* const Scene = &InScene;
		Buttons.PushBack({ "Preset: " + PresetChoiceName(), [Shown, Scene, InZOrder]()
			{
				PresetChoice = PresetChoice >= PresetAll ? PresetSaved : PresetChoice + 1;
				if (PresetChoice == PresetSaved)
				{
					RestoreQuality();
				}
				if (!CurrentGalleryId.empty())
				{
					PlayStep(CurrentGalleryId, 0, 0); // the scene and its picker are replaced, so nothing below may touch them
					return;
				}
				(*Shown)->removeFromParent();
				ShowPicker(*Scene, InZOrder);
			} });
		Buttons.PushBack({ Strings.GetString("BACK_DEBUG"), [Shown]()
			{ (*Shown)->removeFromParent(); } });
		*Shown = view::cocos::widgets::Overlay::create(Strings.GetString("GALLERIES_TITLE"), Strings.GetString("GALLERIES_TEXT"), Buttons);
		InScene.addChild(*Shown, InZOrder);
	}

} // namespace tests
} // namespace game
