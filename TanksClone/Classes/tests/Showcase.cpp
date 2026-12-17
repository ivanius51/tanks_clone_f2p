#include "view/cocos/fx/Effects.h"
#include "view/cocos/fx/ParticleLayer.h"
#include "view/cocos/fx/ShockwaveLayer.h"
#include "ports/IInputSource.h"
#include "services/InputManager.h"
#include "services/ArtStyle.h"
#include "services/DepthLook.h"
#include "ui/CocosConvert.h"
#include "ui/DecorLayer.h"
#include "tests/Showcase.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <optional>
#include <fstream>
#include <sstream>
#include <typeinfo>
#include <cmath>
#include <vector>

#include "base/ccUtils.h"

#include "core/BuildInfo.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/GameData.h"
#include "core/ObjectCast.h"
#include "game/level/LevelLoader.h"
#include "game/ResourceManifest.h"
#include "services/ResourceManager.h"
#include "services/ConfigRefs.h"
#include "model/render/DecorPlacement.h"
#include "core/ResourceIds.h"
#include "game/ObjectsFactory.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "model/render/GraphicsQuality.h"
#include "platform/cocos/CocosFrameCapture.h"
#include "scenes/EditorScene.h"
#include "scenes/GameScene.h"
#include "scenes/LoadingScene.h"
#include "scenes/MenuScene.h"
#include "scenes/menu/ProfileWindow.h"
#include "scenes/SettingsScene.h"
#include "scenes/UpgradesScene.h"
#include "scenes/SceneUtils.h"
#include "scenes/WidgetEditorScene.h"
#include "platform/DisplaySettings.h"
#include "services/ProfileManager.h"
#include "services/UpgradeManager.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "tests/Galleries.h"
#include "tests/TestRunner.h"
#include "ui/ScreenFit.h"
#include "ui/SettingsPanel.h"
#include "ui/Widgets.h"

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
#include <stdlib.h>
#endif

namespace game
{
namespace tests
{

	namespace
	{
		typedef std::chrono::steady_clock Clock;

		constexpr float ScreenSettleSeconds{ 1.0f };
		constexpr float LoadingHoldSeconds{ 2.0f };
		constexpr float LoadingShotSeconds{ 1.2f };
		constexpr float LevelPlaySeconds{ 4.0f };
		// Settings previews: the level is frozen this soon after it starts, so every style shows the same moment.
		// early, while the camera is still on the player's tank
		constexpr float PreviewFreezeSeconds{ 1.5f };
		constexpr float PreviewShotSeconds{ 2.5f };
		constexpr float PreviewCleanSeconds{ 0.5f };
		constexpr float ClipWarmUpSeconds{ 2.0f };
		constexpr float ClipSeconds{ 5.0f };
		constexpr int ClipFramesPerSecond{ 30 };
		constexpr float MinFrameSeconds{ 0.001f };
		constexpr int ShowcaseCoins{ 750 };
		constexpr int BossLevelIndex{ 5 };
		constexpr int ClipLevelIndex{ 2 };
		constexpr float DropKillSeconds{ 1.5f };
		constexpr float DropKillInterval{ 0.8f };
		constexpr unsigned int DropKillRepeats = 6;
		constexpr float DropShotSeconds{ 7.0f };
		constexpr int DropKillDamage{ 100000 };
		constexpr float LookGallerySeconds{ 2.5f };
		constexpr std::string_view LookGalleryId{ "tank_look" };
		constexpr float StayOpenSeconds{ 1.0e9f };
		constexpr float ResizeSettleSeconds{ 0.5f };
		constexpr int MatrixHeights[]{ 720, 1080, 1440, 2160 };
		// Width over height as a ratio of whole numbers: 4:3, 16:9, 21:9.
		constexpr int MatrixAspects[][2]{ { 4, 3 }, { 16, 9 }, { 21, 9 } };
		constexpr int MatrixLevelIndex{ 0 };
		constexpr float BoundsTolerance{ 1.0f };
		constexpr int MatrixFailureExitCode{ 1 };
		constexpr std::string_view MatrixReportName{ "matrix_report.txt" };

		// One thing to show: build the screen, wait, then take a picture (or record the clip).
		struct Shot
		{
			TFunction<void(), UiCallbackInlineSize> Show;
			float WaitSeconds;
			std::string FileName;  // empty: the clip
			int CaptureWidth{ 0 }; // 0: the window back buffer
			int CaptureHeight{ 0 };
		};

		struct ShowcaseRun
		{
			std::string Folder;
			TArray<Shot> Shots;
			size_t Index{ 0 };
			bool bShown{ false };
			bool bCapturing{ false };
			Clock::time_point ShownAt;
			Clock::time_point ClipStart;
			int ClipFrames{ 0 };
			int ClipCaptured{ 0 };
			bool bVirtualFrame{ false };
			cocos2d::Size RealFrame;
			std::string Report;
			int Failures{ 0 };
			int CheckedLabels{ 0 };
			int CheckedSprites{ 0 };
			Clock::time_point RunStart;
			int SizeWidth{ 0 }; // --size=<w>x<h>: parts that support it draw offscreen at this size, with no window involved
			int SizeHeight{ 0 };
		};

		ShowcaseRun GShow;

		float SecondsSince(const Clock::time_point& InStart)
		{
			return std::chrono::duration<float>(Clock::now() - InStart).count();
		}

		LevelData BuiltinLevel(const int InIndex)
		{
			LevelData CurrentLevel;
			LevelLoader::Load(LevelLoader::BuiltinId(InIndex), CurrentLevel);
			return CurrentLevel;
		}

		// The last level with only its last wave: the boss comes at once.
		LevelData BossLevel()
		{
			LevelData CurrentLevel{ BuiltinLevel(BossLevelIndex) };
			if (CurrentLevel.Waves.Size() > 1)
			{
				CurrentLevel.Waves.Erase(CurrentLevel.Waves.begin(), CurrentLevel.Waves.end() - 1);
				CurrentLevel.Waves.Front().Delay = 0.0f;
			}
			return CurrentLevel;
		}

		void PlayLevel(const LevelData& InLevel)
		{
			cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(InLevel));
		}

		// The boss level, then every enemy is destroyed so the boss's drop table (always drops) shows a pickup.
		void PlayDropLevel()
		{
			PlayLevel(BossLevel());
			cocos2d::Director::getInstance()->getScheduler()->schedule([](float)
				{
			TArray<Vehicle*> Enemies;
			GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&Enemies](Vehicle& InTank)
			{
				if (InTank.GetTeam() == ETeam::Enemy && !InTank.IsDestroying())
				{
					Enemies.PushBack(&InTank);
				}
			});
			for (Vehicle* const Enemy : Enemies)
			{
				Enemy->ApplyDamage(DropKillDamage, ETeam::Player);
			} }, &GShow, DropKillInterval, DropKillRepeats, DropKillSeconds, false, "showcase_drop_kill");
		}

		bool HasArgument(const wchar_t* const InName)
		{
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
			for (int Index = 1; __wargv && Index < __argc; ++Index)
			{
				if (std::wstring(__wargv[Index]) == InName)
				{
					return true;
				}
			}
#endif
			return false;
		}

		// The value of --part=<name> (empty when absent): one showcase part, e.g. --part=editor.
		std::string ParseShowcasePart(std::string_view InCommandLine)
		{
			constexpr std::string_view Key{ "--part=" };
			const std::size_t Start{ InCommandLine.find(Key) };
			if (Start == std::string_view::npos)
			{
				return {};
			}
			const std::size_t ValueStart{ Start + Key.size() };
			return std::string(InCommandLine.substr(ValueStart, InCommandLine.find(' ', ValueStart) - ValueStart));
		}

		// --size=<width>x<height> (for example --size=2560x1440 or 7680x4320): offscreen capture size of the parts that take it. 0 x 0 when absent.
		std::pair<int, int> ParseShowcaseSize(std::string_view InCommandLine)
		{
			constexpr std::string_view Key{ "--size=" };
			const std::size_t Start{ InCommandLine.find(Key) };
			if (Start == std::string_view::npos)
			{
				return { 0, 0 };
			}
			int Width{ 0 };
			int Height{ 0 };
			std::sscanf(std::string(InCommandLine.substr(Start + Key.size(), 16)).c_str(), "%dx%d", &Width, &Height);
			return { Width, Height };
		}

		// --art-style=<0..2> (pixel art, classic, 3D look); the profile default when absent.
		std::optional<int> ParseShowcaseArtStyle(std::string_view InCommandLine)
		{
			constexpr std::string_view Key{ "--art-style=" };
			const std::size_t Start{ InCommandLine.find(Key) };
			if (Start == std::string_view::npos)
			{
				return std::nullopt;
			}
			return std::atoi(std::string(InCommandLine.substr(Start + Key.size(), 1)).c_str());
		}

		std::string LevelPartName(const int InIndex)
		{
			return cocos2d::StringUtils::format("level_%d", InIndex + 1);
		}

		void AddLevelPart(const int InIndex)
		{
			GShow.Shots.PushBack({ [InIndex]()
				{ PlayLevel(BuiltinLevel(InIndex)); }, LevelPlaySeconds, cocos2d::StringUtils::format("level_%d.png", InIndex + 1) });
		}

		TArray<AtlasHandle> GDecorAtlases; // keeps the atlases of the decor sheet loaded while its shot is taken

		// Decor sheets at their real in-game size (times a zoom), next to a tank and a brick wall as the reference. Small objects, big objects and the
		// ground decals are on separate sheets; "all" shows every big object of every tileset.
		cocos2d::Scene* CreateDecorSheet(const std::string& InTileset, const std::string& InKind)
		{
			GDecorAtlases.Clear();
			const TArray<std::string> Tilesets{ "field", "dirt", "desert", "snow", "city" };
			for (const std::string& Name : Tilesets)
			{
				GDecorAtlases.PushBack(GameContext::Get<ResourceManager>().AcquireAtlas(GameContext::Get<ResourceManifest>().GetTilesetAtlas(Name)));
			}
			GDecorAtlases.PushBack(GameContext::Get<ResourceManager>().AcquireAtlas("atlas.decor_common"));
			GDecorAtlases.PushBack(GameContext::Get<ResourceManager>().AcquireAtlas("atlas.player"));
			cocos2d::Scene* const Scene = cocos2d::Scene::create();
			const cocos2d::Size Canvas{ cocos2d::Director::getInstance()->getVisibleSize() };
			constexpr int GroundTileSize{ 64 };
			for (int Row = 0; Row * GroundTileSize < static_cast<int>(Canvas.height); ++Row)
			{
				for (int Column = 0; Column * GroundTileSize < static_cast<int>(Canvas.width); ++Column)
				{
					if (cocos2d::Sprite* const Ground = cocos2d::Sprite::createWithSpriteFrameName(cocos2d::StringUtils::format("%s/ground_%d", InTileset.c_str(), 1 + (Row * 7 + Column * 3) % 16)))
					{
						Ground->setAnchorPoint(cocos2d::Vec2::ZERO);
						Ground->setScale(static_cast<float>(GroundTileSize) / Ground->getContentSize().width);
						Ground->setPosition(static_cast<float>(Column * GroundTileSize), static_cast<float>(Row * GroundTileSize));
						Scene->addChild(Ground);
					}
				}
			}
			// the size every frame has in the game: the "size" of its decor item, else a default of its kind
			std::map<std::string, float> Sizes;
			if (const model::IConfigNode* const Config = config_refs::FindChild(ids::configs::Background, "decor"))
			{
				for (const std::string& Name : Tilesets)
				{
					model::DecorSettings Settings;
					if (Settings.Load(*Config, Name))
					{
						for (const model::DecorItemDef& Item : Settings.GetItems())
						{
							Sizes[Item.Frame] = Item.SizeTiles;
						}
					}
				}
			}
			const bool bBig{ InKind != "small" };
			const float Zoom{ InKind == "all" ? 0.9f : (bBig ? 1.5f : 2.2f) };
			TArray<std::string> Frames;
			const auto Add = [&](const std::string& InName)
			{
				if (cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(InName))
				{
					Frames.PushBack(InName);
				}
			};
			const char* const Kind = bBig ? "big" : "small";
			const int Count{ bBig ? 12 : 20 };
			for (const char* const Source : { "dirt", "city" })
			{
				for (int Index = 0; Index < Count; ++Index)
				{
					Add(cocos2d::StringUtils::format("c_%s_%s%02d", Source, Kind, Index));
				}
			}
			for (const std::string& Name : Tilesets)
			{
				if (InKind == "all" || Name == InTileset)
				{
					for (int Index = 0; Index < Count; ++Index)
					{
						Add(cocos2d::StringUtils::format("%s/decor_%s%02d", Name.c_str(), Kind, Index));
					}
				}
			}
			if (InKind == "small")
			{
				for (int Index = 0; Index < 3; ++Index)
				{
					Add(cocos2d::StringUtils::format("%s/decor_patch%02d", InTileset.c_str(), Index));
				}
				Add(InTileset + "/decor_lush");
				Add(InTileset + "/decor_bare");
			}
			constexpr float Margin{ 8.0f };
			float PenX{ Margin };
			float PenY{ Canvas.height - Margin };
			float RowHeight{ 0.0f };
			const auto Place = [&](cocos2d::Sprite* const InSprite, const float InWidth, const float InHeight, const std::string& InLabel)
			{
				const float CellWidth = std::max(InWidth, 74.0f) + 6.0f;
				if (PenX + CellWidth > Canvas.width - Margin)
				{
					PenX = Margin;
					PenY -= RowHeight;
					RowHeight = 0.0f;
				}
				if (InSprite)
				{
					InSprite->setPosition(PenX + CellWidth * 0.5f, PenY - InHeight * 0.5f);
					Scene->addChild(InSprite, 1);
				}
				if (cocos2d::Label* const Text = cocos2d::Label::createWithTTF(InLabel, "fonts/PressStart2P-Regular.ttf", 6))
				{
					Text->setPosition(PenX + CellWidth * 0.5f, PenY - InHeight - 7.0f);
					Text->enableOutline(cocos2d::Color4B::BLACK, 1);
					Scene->addChild(Text, 2);
				}
				PenX += CellWidth;
				RowHeight = std::max(RowHeight, InHeight + 16.0f);
			};
			// the reference: a tank and a brick wall tile, at the same zoom
			if (cocos2d::Sprite* const Tank = cocos2d::Sprite::createWithSpriteFrameName("player_tank"))
			{
				const float Side{ TileSize * 0.85f * Zoom };
				Tank->setScale(Side / Tank->getContentSize().width);
				Place(Tank, Side, Side, "tank (ref)");
			}
			if (cocos2d::Sprite* const Wall = cocos2d::Sprite::createWithSpriteFrameName(InTileset + "/wall_brick"))
			{
				const float Side{ TileSize * Zoom };
				Wall->setScale(Side / Wall->getContentSize().width);
				Place(Wall, Side, Side, "wall tile (ref)");
			}
			PenX = Canvas.width; // the references stand alone on their row
			for (const std::string& Frame : Frames)
			{
				if (cocos2d::Sprite* const Sprite = cocos2d::Sprite::createWithSpriteFrameName(Frame))
				{
					const auto Found{ Sizes.find(Frame) };
					const float Tiles{ Found != Sizes.end() ? Found->second : (bBig ? 1.4f : 0.25f) };
					const float Width{ Tiles * TileSize * Zoom };
					const cocos2d::Size Content{ Sprite->getContentSize() };
					const float Scale{ Width / Content.width };
					Sprite->setScale(Scale);
					std::string Name{ Frame };
					if (Name.rfind("c_", 0) == 0)
					{
						Name = Name.substr(2);
					}
					else if (const size_t Slash = Name.find('/'); Slash != std::string::npos)
					{
						Name = Name.substr(0, Slash) + "/" + Name.substr(Name.find("decor_") != std::string::npos ? Slash + 7 : Slash + 1);
					}
					Place(Sprite, Width, Content.height * Scale, Name + (Found == Sizes.end() ? " *" : ""));
				}
			}
			return Scene;
		}


		// One row of the decor grounding gallery: how a decor object is anchored, squashed, shadowed and blended into the ground.
		struct TuningRow
		{
			const char* Label{ "" };
			bool bBottomAnchor{ false };
			float Squash{ 1.0f };
			float SkewDegrees{ 0.0f };
			bool bLegacyShadow{ false };
			bool bContact{ false };
			bool bCast{ false };
			bool bOverlap{ false };
			bool bTint{ false };
			bool bTuned{ false }; // row k: the opacities asked for
		};

		// A soft ellipse (alpha falls off toward the rim): the contact and the cast shadow are drawn with it.
		cocos2d::Scene* CreateTuningSheet(const std::string& InTileset)
		{
			GDecorAtlases.Clear();
			for (const char* const Name : { "field", "dirt", "desert", "snow", "city" })
			{
				GDecorAtlases.PushBack(GameContext::Get<ResourceManager>().AcquireAtlas(GameContext::Get<ResourceManifest>().GetTilesetAtlas(Name)));
			}
			GDecorAtlases.PushBack(GameContext::Get<ResourceManager>().AcquireAtlas("atlas.decor_common"));
			GDecorAtlases.PushBack(GameContext::Get<ResourceManager>().AcquireAtlas("atlas.player"));
			cocos2d::Scene* const Scene = cocos2d::Scene::create();
			const cocos2d::Size Canvas{ cocos2d::Director::getInstance()->getVisibleSize() };
			constexpr int GroundTileSize{ 64 };
			for (int Row = 0; Row * GroundTileSize < static_cast<int>(Canvas.height); ++Row)
			{
				for (int Column = 0; Column * GroundTileSize < static_cast<int>(Canvas.width); ++Column)
				{
					if (cocos2d::Sprite* const Ground = cocos2d::Sprite::createWithSpriteFrameName(cocos2d::StringUtils::format("%s/ground_%d", InTileset.c_str(), 1 + (Row * 7 + Column * 3) % 16)))
					{
						Ground->setAnchorPoint(cocos2d::Vec2::ZERO);
						Ground->setScale(static_cast<float>(GroundTileSize) / Ground->getContentSize().width);
						Ground->setPosition(static_cast<float>(Column * GroundTileSize), static_cast<float>(Row * GroundTileSize));
						Scene->addChild(Ground);
					}
				}
			}
			std::map<std::string, float> Sizes;
			if (const model::IConfigNode* const Config = config_refs::FindChild(ids::configs::Background, "decor"))
			{
				model::DecorSettings Settings;
				if (Settings.Load(*Config, InTileset))
				{
					for (const model::DecorItemDef& Item : Settings.GetItems())
					{
						Sizes[Item.Frame] = Item.SizeTiles;
					}
				}
			}
			const auto Exists = [](const std::string& InName)
			{ return cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(InName) != nullptr; };
			// five big objects: rock, bush, log, branch pile, tall grass; ten small ones: grass, flowers, stones
			TArray<std::string> Bigs;
			const std::vector<std::vector<int>> BigPicks = { { 0, 1, 2 }, { 4, 5, 6 }, { 9 }, { 10 }, { 7, 8 } };
			for (const std::vector<int>& Candidates : BigPicks)
			{
				for (const int Index : Candidates)
				{
					const std::string Name{ cocos2d::StringUtils::format("%s/decor_big%02d", InTileset.c_str(), Index) };
					if (Exists(Name))
					{
						Bigs.PushBack(Name);
						break;
					}
				}
			}
			TArray<std::string> Smalls;
			for (const int Index : { 0, 1, 14, 3, 4, 6, 7, 8, 9, 10, 2, 5, 11, 12, 13 })
			{
				const std::string Name{ cocos2d::StringUtils::format("%s/decor_small%02d", InTileset.c_str(), Index) };
				if (Smalls.Size() < 10 && Exists(Name))
				{
					Smalls.PushBack(Name);
				}
			}
			const std::string Tuft{ (InTileset == "field" || InTileset == "dirt") ? InTileset + "/decor_small00" : "c_dirt_small12" };
			const TuningRow Rows[] = {
				{ "a current (ref)", false, 1.0f, 0.0f, true },
				{ "g contact + cast", false, 1.0f, 0.0f, false, true, true },
				{ "h g + ragged overlap", false, 1.0f, 0.0f, false, true, true, true },
				{ "j b + c(0.80) + g + h", true, 0.8f, 0.0f, false, true, true, true },
				{ "k tuned: b + c(0.80) + g", true, 0.8f, 0.0f, false, true, true, false, false, true },
			};
			constexpr int RowCount{ static_cast<int>(sizeof(Rows) / sizeof(Rows[0])) };
			constexpr float HeaderHeight{ 120.0f };
			const float RowHeight{ (Canvas.height - HeaderHeight) / RowCount };
			constexpr float LabelWidth{ 260.0f };
			constexpr float BigZoom{ 0.62f };
			constexpr float SmallZoom{ 2.2f };
			constexpr float BigCell{ 120.0f };
			constexpr float SmallCell{ 56.0f };
			const auto Text = [&](const std::string& InText, const float InX, const float InY, const bool bLeft)
			{
				if (cocos2d::Label* const Label = cocos2d::Label::createWithTTF(InText, "fonts/PressStart2P-Regular.ttf", 9))
				{
					Label->setAnchorPoint(cocos2d::Vec2(bLeft ? 0.0f : 0.5f, 0.5f));
					Label->setPosition(InX, InY);
					Label->enableOutline(cocos2d::Color4B::BLACK, 1);
					Scene->addChild(Label, 10);
				}
			};
			// scale reference: a tank and a wall tile at the big-object zoom
			if (cocos2d::Sprite* const Tank = cocos2d::Sprite::createWithSpriteFrameName("player_tank"))
			{
				const float Side{ TileSize * 0.85f * BigZoom };
				Tank->setScale(Side / Tank->getContentSize().width);
				Tank->setPosition(60.0f, Canvas.height - 55.0f);
				Scene->addChild(Tank, 5);
			}
			if (cocos2d::Sprite* const Wall = cocos2d::Sprite::createWithSpriteFrameName(InTileset + "/wall_brick"))
			{
				const float Side{ TileSize * BigZoom };
				Wall->setScale(Side / Wall->getContentSize().width);
				Wall->setPosition(150.0f, Canvas.height - 55.0f);
				Scene->addChild(Wall, 5);
			}
			Text(InTileset + " tuning, big x" + std::to_string(BigZoom).substr(0, 4) + ", small x" + std::to_string(SmallZoom).substr(0, 3), 220.0f, Canvas.height - 55.0f, true);
			const float SmallStart{ LabelWidth + static_cast<float>(Bigs.Size()) * BigCell + 40.0f };
			for (int Index = 0; Index < RowCount; ++Index)
			{
				const TuningRow& Row{ Rows[Index] };
				const float GroundY{ Canvas.height - HeaderHeight - (static_cast<float>(Index) + 0.36f) * RowHeight };
				Text(Row.Label, 10.0f, GroundY, true);
				const auto DrawObject = [&](const std::string& InFrame, const float InX, const float InZoom, const float InFallback, const bool bBig, const bool bRooted)
				{
					cocos2d::Sprite* const Sprite = cocos2d::Sprite::createWithSpriteFrameName(InFrame);
					if (!Sprite)
					{
						return;
					}
					const auto Found{ Sizes.find(InFrame) };
					const float Width{ (Found != Sizes.end() ? Found->second : InFallback) * TileSize * InZoom };
					const float Scale{ Width / Sprite->getContentSize().width };
					const float FullHeight{ Sprite->getContentSize().height * Scale };
					const float Height{ FullHeight * Row.Squash };
					const float BaseY{ GroundY - FullHeight * 0.5f }; // the ground line of the object: the same in every row
					const float BottomY{ Row.bBottomAnchor ? BaseY : GroundY - Height * 0.5f };
					Sprite->setAnchorPoint(cocos2d::Vec2(0.5f, Row.bBottomAnchor ? 0.0f : 0.5f));
					Sprite->setScale(Scale, Scale * Row.Squash);
					Sprite->setSkewX(Row.SkewDegrees);
					Sprite->setPosition(InX, Row.bBottomAnchor ? BaseY : GroundY);
					if (Row.bTint)
					{
						Sprite->setColor(cocos2d::Color3B(255, 244, 226));
					}
					// the shadows are the sprite's own silhouette, pinned to its bottom centre; layers of slightly growing copies stand for the blur
					const bool bBaked{ bBig && cocos2d::SpriteFrameCache::getInstance()->getSpriteFrameByName(InFrame + "_sh") != nullptr };
					const auto Silhouette = [&](const float InScaleX, const float InScaleY, const float InSkew, const float InOffsetY, const float InOpacity, const int InLayers, const float InGrow, const int InZ, const float InOffsetX = 0.0f, const bool bContactShape = false)
					{
						for (int Layer = 0; Layer < InLayers; ++Layer)
						{
							cocos2d::Sprite* const Copy = cocos2d::Sprite::createWithSpriteFrameName(bBaked ? InFrame + (bContactShape ? "_sc" : "_sh") : InFrame);
							const float Grow{ 1.0f + InGrow * static_cast<float>(Layer) };
							Copy->setColor(cocos2d::Color3B(24, 14, 8));
							Copy->setOpacity(static_cast<GLubyte>(255.0f * InOpacity / static_cast<float>(InLayers) * (1.4f - 0.4f * static_cast<float>(Layer) / static_cast<float>(std::max(1, InLayers - 1)))));
							const float BottomMargin{ bBaked ? (Copy->getContentSize().width - Sprite->getContentSize().width) * 0.5f * (bContactShape ? 0.22f : 1.0f) : 0.0f };
							Copy->setAnchorPoint(cocos2d::Vec2(0.5f, BottomMargin / Copy->getContentSize().height));
							Copy->setScale(Scale * InScaleX * Grow, Scale * InScaleY * Grow * (InScaleY < 0.0f ? 1.0f : 1.0f));
							Copy->setSkewX(InSkew);
							Copy->setPosition(InX + InOffsetX, BottomY + InOffsetY);
							Scene->addChild(Copy, InZ);
						}
					};
					if (Row.bLegacyShadow)
					{
						if (cocos2d::Sprite* const Old = cocos2d::Sprite::createWithSpriteFrameName(InFrame))
						{
							Old->setColor(cocos2d::Color3B::BLACK);
							Old->setOpacity(bBig ? 90 : 60);
							Old->setScale(Scale, Scale);
							Old->setPosition(InX + Width * 0.1f, GroundY - Width * 0.1f);
							Scene->addChild(Old, 1);
						}
					}
					if (!bBig)
					{
						// small scatter: no cast shadow, no overlap, a faint soft darkening right behind its silhouette
						if (Row.bContact || Row.bCast)
						{
							Silhouette(1.12f, 1.12f * Row.Squash, 0.0f, -1.0f, 0.13f, 2, 0.08f, 1);
						}
					}
					else
					{
						const bool bLog{ InFrame.size() > 5 && InFrame.compare(InFrame.size() - 5, 5, "big09") == 0 };
						if (Row.bCast)
						{
							// squashed, pinned to the lowest visible row and skewed: it leans out to the lower right and nothing sticks out on the left
							Silhouette(1.0f, (bLog ? 0.9f : 0.5f) * Row.Squash, 20.0f, -Height * 0.07f + 0.0f, (Row.bTuned ? 0.20f : 0.24f) * (bBaked ? 1.5f : 1.0f), bBaked ? 1 : 3, 0.03f, 1, bLog ? Width * 0.1f : 0.0f);
						}
						if (Row.bContact)
						{
							// darkest right at the lowest pixel row (the top of the shadow is above it), fading downward only
							const float Contact{ Row.bTuned ? (InTileset == "snow" ? 0.5f : (InTileset == "desert" ? 0.42f : 0.45f)) : 0.45f };
							const float Weights[4] = { 0.5f, 0.3f, 0.18f, 0.1f };
							for (int Step = 0; Step < 4; ++Step)
							{
								Silhouette(1.04f, (bBaked ? 1.0f : 0.22f) * Row.Squash, 0.0f, Height * 0.06f - static_cast<float>(Step) * Height * 0.035f, Contact * Weights[Step], 1, 0.0f, 2, 0.0f, true);
							}
						}
					}
					Scene->addChild(Sprite, 3);
					if (Row.bOverlap && bBig && bRooted && InTileset == "field")
					{
						// a few tufts of different size and height over part of the foot (about half its width), fading out toward the ends
						const float Offsets[4] = { -0.17f, -0.03f, 0.08f, 0.2f };
						const float TuftSizes[4] = { 0.7f, 1.1f, 0.85f, 0.6f };
						for (int Blade = 0; Blade < 4; ++Blade)
						{
							if (cocos2d::Sprite* const Tuft_ = cocos2d::Sprite::createWithSpriteFrameName("field/decor_small00"))
							{
								const float BladeWidth{ TileSize * 0.17f * InZoom * TuftSizes[Blade] };
								Tuft_->setScale(BladeWidth / Tuft_->getContentSize().width);
								Tuft_->setAnchorPoint(cocos2d::Vec2(0.5f, 0.15f));
								Tuft_->setOpacity(static_cast<GLubyte>(150 + 25 * (Blade % 3)));
								Tuft_->setPosition(InX + Offsets[Blade] * Width, BottomY - 1.0f + 2.0f * static_cast<float>(Blade % 2));
								Scene->addChild(Tuft_, 4);
							}
						}
					}
				};
				for (std::size_t Column = 0; Column < Bigs.Size(); ++Column)
				{
					DrawObject(Bigs[Column], LabelWidth + (static_cast<float>(Column) + 0.5f) * BigCell, BigZoom, 1.4f, true, Column == 0 || Column == 1 || Column == 4);
				}
				for (std::size_t Column = 0; Column < Smalls.Size(); ++Column)
				{
					DrawObject(Smalls[Column], SmallStart + (static_cast<float>(Column) + 0.5f) * SmallCell, SmallZoom, 0.25f, false, false);
				}
			}
			return Scene;
		}

		// Every big object of a tileset (own and shared) through the real DecorLayer (grounding as in the game), on plain ground, with its frame name; the sun fall (against a baked 10,-10) moves the baked shadows.
		cocos2d::Scene* CreateGridSheet(const std::string& InTileset, const cocos2d::Vec2& InSunFall = cocos2d::Vec2::ZERO)
		{
			GDecorAtlases.Clear();
			for (const char* const Name : { "field", "dirt", "desert", "snow", "city" })
			{
				GDecorAtlases.PushBack(GameContext::Get<ResourceManager>().AcquireAtlas(GameContext::Get<ResourceManifest>().GetTilesetAtlas(Name)));
			}
			GDecorAtlases.PushBack(GameContext::Get<ResourceManager>().AcquireAtlas("atlas.decor_common"));
			cocos2d::Scene* const Scene = cocos2d::Scene::create();
			const cocos2d::Size Canvas{ cocos2d::Director::getInstance()->getVisibleSize() };
			constexpr int GroundTileSize{ 64 };
			for (int Row = 0; Row * GroundTileSize < static_cast<int>(Canvas.height); ++Row)
			{
				for (int Column = 0; Column * GroundTileSize < static_cast<int>(Canvas.width); ++Column)
				{
					if (cocos2d::Sprite* const Ground = cocos2d::Sprite::createWithSpriteFrameName(cocos2d::StringUtils::format("%s/ground_%d", InTileset.c_str(), 1 + (Row * 7 + Column * 3) % 16)))
					{
						Ground->setAnchorPoint(cocos2d::Vec2::ZERO);
						Ground->setScale(static_cast<float>(GroundTileSize) / Ground->getContentSize().width);
						Ground->setPosition(static_cast<float>(Column * GroundTileSize), static_cast<float>(Row * GroundTileSize));
						Scene->addChild(Ground);
					}
				}
			}
			const model::IConfigNode* const Config = config_refs::FindChild(ids::configs::Background, "decor");
			model::DecorSettings Settings;
			if (!Config || !Settings.Load(*Config, InTileset))
			{
				return Scene;
			}
			const int ColumnsPerRow{ static_cast<int>(Canvas.width / (2.1f * TileSize)) };
			TArray<model::DecorSprite> Placed;
			std::vector<std::string> Names;
			int Count{ 0 };
			for (std::size_t Index = 0; Index < Settings.GetItems().Size(); ++Index)
			{
				const model::DecorItemDef& Item{ Settings.GetItems()[Index] };
				if (Item.Group != model::DecorGroup::Big)
				{
					continue;
				}
				model::DecorSprite Sprite;
				Sprite.Item = static_cast<int>(Index);
				Sprite.Column = (static_cast<float>(Count % ColumnsPerRow) + 0.5f) * 2.1f;
				Sprite.Row = 1.3f + static_cast<float>(Count / ColumnsPerRow) * 2.3f;
				Placed.PushBack(Sprite);
				if (cocos2d::Label* const Text = cocos2d::Label::createWithTTF(Item.Name.empty() ? Item.Frame : Item.Name + " " + Item.Frame.substr(Item.Frame.size() - 5), "fonts/PressStart2P-Regular.ttf", 7))
				{
					Text->setPosition(Sprite.Column * TileSize, Canvas.height - (Sprite.Row + 0.7f) * TileSize);
					Text->enableOutline(cocos2d::Color4B::BLACK, 1);
					Scene->addChild(Text, 100);
				}
				++Count;
			}
			const int Rows{ static_cast<int>(Canvas.height / TileSize) };
			if (cocos2d::Node* const Layer = view::cocos::DecorLayer::Create(Settings, Placed, Rows, cocos2d::Vec2(0.0f, 0.0f), 0.0f, cocos2d::Vec2(1.0f, -1.0f) * 10.0f, InSunFall))
			{
				Layer->setPositionY(Canvas.height - static_cast<float>(Rows) * TileSize);
				Scene->addChild(Layer, 10);
			}
			return Scene;
		}

		// Gives the layout a frame of this size without touching the window: the matrix is then drawn offscreen at any size.
		void SetVirtualFrame(const int InWidth, const int InHeight)
		{
			cocos2d::GLView* const View = cocos2d::Director::getInstance()->getOpenGLView();
			if (!GShow.bVirtualFrame)
			{
				GShow.RealFrame = View->getFrameSize();
				GShow.bVirtualFrame = true;
			}
			// The base class only stores the size; the desktop override would resize the real window.
			View->cocos2d::GLView::setFrameSize(static_cast<float>(InWidth), static_cast<float>(InHeight));
			view::cocos::ApplyScreenFit();
		}

		void RestoreRealFrame()
		{
			if (!GShow.bVirtualFrame)
			{
				return;
			}
			GShow.bVirtualFrame = false;
			cocos2d::Director::getInstance()->getOpenGLView()->cocos2d::GLView::setFrameSize(GShow.RealFrame.width, GShow.RealFrame.height);
			view::cocos::ApplyScreenFit();
		}

		const view::cocos::widgets::Button* FindOwnerButton(const cocos2d::Node* InNode)
		{
			for (InNode = InNode->getParent(); InNode; InNode = InNode->getParent())
			{
				if (const auto* const Owner = view::cocos::widgets::Button::FromNode(InNode))
				{
					return Owner;
				}
			}
			return nullptr;
		}

		cocos2d::Rect WorldBounds(const cocos2d::Node* const InNode, const cocos2d::Vec2& InLocalOrigin = cocos2d::Vec2::ZERO)
		{
			const cocos2d::Size& Size{ InNode->getContentSize() };
			return cocos2d::RectApplyAffineTransform(cocos2d::Rect(InLocalOrigin, Size), InNode->getNodeToWorldAffineTransform());
		}

		// A button draws its frame centered on its own origin (see Button::IsUnderCursor).
		cocos2d::Rect ButtonBounds(const view::cocos::widgets::Button* const InButton)
		{
			const cocos2d::Size& Size{ InButton->getContentSize() };
			return WorldBounds(InButton, cocos2d::Vec2(-Size.width / 2.0f, -Size.height / 2.0f));
		}

		bool Encloses(const cocos2d::Rect& InOuter, const cocos2d::Rect& InInner)
		{
			return InInner.getMinX() >= InOuter.getMinX() - BoundsTolerance && InInner.getMaxX() <= InOuter.getMaxX() + BoundsTolerance
				   && InInner.getMinY() >= InOuter.getMinY() - BoundsTolerance && InInner.getMaxY() <= InOuter.getMaxY() + BoundsTolerance;
		}

		void AddFailure(const std::string& InShot, const std::string& InText)
		{
			++GShow.Failures;
			GShow.Report += "  FAIL " + InShot + ": " + InText + "\n";
		}

		void CheckLabel(const std::string& InShot, const cocos2d::Label* const InLabel)
		{
			const view::cocos::widgets::Button* const Owner = FindOwnerButton(InLabel);
			if (!Owner || InLabel->getString().empty())
			{
				return;
			}
			++GShow.CheckedLabels;
			const cocos2d::Rect Text{ WorldBounds(InLabel) };
			const cocos2d::Rect Frame{ ButtonBounds(Owner) };
			if (!Encloses(Frame, Text))
			{
				AddFailure(InShot, cocos2d::StringUtils::format("label '%s' (%.0fx%.0f) overflows button '%s' (%.0fx%.0f)", InLabel->getString().c_str(),
									   Text.size.width, Text.size.height, Owner->GetText().c_str(), Frame.size.width, Frame.size.height));
			}
		}

		void CheckSprite(const std::string& InShot, const cocos2d::Sprite* const InSprite)
		{
			++GShow.CheckedSprites;
			const cocos2d::Size& Size{ InSprite->getContentSize() };
			if (!InSprite->getTexture() || Size.width <= 0.0f || Size.height <= 0.0f)
			{
				AddFailure(InShot, cocos2d::StringUtils::format("sprite tag %d has %s", InSprite->getTag(), InSprite->getTexture() ? "zero size" : "no texture"));
			}
		}

		// typeid matches the exact engine class, so no type is guessed and subclasses with their own drawing are left alone.
		void CheckTree(const std::string& InShot, const cocos2d::Node* const InNode)
		{
			if (!InNode->isVisible())
			{
				return;
			}
			if (typeid(*InNode) == typeid(cocos2d::Label))
			{
				CheckLabel(InShot, static_cast<const cocos2d::Label*>(InNode));
			}
			else if (typeid(*InNode) == typeid(cocos2d::Sprite))
			{
				CheckSprite(InShot, static_cast<const cocos2d::Sprite*>(InNode));
			}
			for (const cocos2d::Node* const Child : InNode->getChildren())
			{
				CheckTree(InShot, Child);
			}
		}

		bool SaveOffscreenShot(const Shot& InShot)
		{
			TArray<std::uint8_t> Pixels;
			int Width{ 0 };
			int Height{ 0 };
			if (!view::cocos::CocosFrameCapture::CaptureScreen(cocos2d::Director::getInstance()->getRunningScene(), InShot.CaptureWidth, InShot.CaptureHeight, Pixels, Width, Height))
			{
				return false;
			}
			cocos2d::Image* const Picture = new cocos2d::Image();
			const bool bSaved{ Picture->initWithRawData(Pixels.GetData(), static_cast<ssize_t>(Pixels.Size()), Width, Height, 8)
							   && Picture->saveToFile(GShow.Folder + InShot.FileName, false) };
			Picture->release();
			return bSaved;
		}

		// False when the offscreen texture could not be made: the shot then falls back to the window back buffer.
		bool CaptureMatrixShot(const Shot& InShot)
		{
			const Clock::time_point Start{ Clock::now() };
			const bool bSaved{ SaveOffscreenShot(InShot) };
			GShow.Report += cocos2d::StringUtils::format("%s %dx%d %s %d ms\n", InShot.FileName.c_str(), InShot.CaptureWidth, InShot.CaptureHeight,
				bSaved ? "offscreen" : "window", static_cast<int>(SecondsSince(Start) * 1000.0f));
			CheckTree(InShot.FileName, cocos2d::Director::getInstance()->getRunningScene());
			return bSaved;
		}

		void WriteReportAndExit()
		{
			RestoreRealFrame();
			if (GShow.Report.empty())
			{
				std::_Exit(0);
			}
			GShow.Report += cocos2d::StringUtils::format("total %d s, labels in buttons %d, sprites %d, failures %d\n", static_cast<int>(SecondsSince(GShow.RunStart)), GShow.CheckedLabels, GShow.CheckedSprites, GShow.Failures);
			std::ofstream(GShow.Folder + std::string(MatrixReportName)) << GShow.Report;
			std::_Exit(GShow.Failures > 0 ? MatrixFailureExitCode : 0);
		}

		void PressEscape()
		{
			cocos2d::EventKeyboard Pressed(cocos2d::EventKeyboard::KeyCode::KEY_ESCAPE, true);
			cocos2d::Director::getInstance()->getEventDispatcher()->dispatchEvent(&Pressed);
			cocos2d::EventKeyboard Released(cocos2d::EventKeyboard::KeyCode::KEY_ESCAPE, false);
			cocos2d::Director::getInstance()->getEventDispatcher()->dispatchEvent(&Released);
		}

		// Every screen at three window heights and three aspects, named <height>p_<w>x<h>_<screen>.png.
		void AddMatrixShots()
		{
			for (const int Height : MatrixHeights)
			{
				for (const auto& Aspect : MatrixAspects)
				{
					const int Width{ Height * Aspect[0] / Aspect[1] };
					const std::string Prefix{ cocos2d::StringUtils::format("%dp_%dx%d_", Height, Aspect[0], Aspect[1]) };
					GShow.Shots.PushBack({ [Width, Height]()
						{
							if (cocos2d::Director::getInstance()->isPaused())
							{
								PressEscape();
							}
							SetVirtualFrame(Width, Height);
							cocos2d::Director::getInstance()->replaceScene(view::cocos::MenuScene::CreateScene());
						},
						ScreenSettleSeconds, Prefix + "menu.png", Width, Height });
					GShow.Shots.PushBack({ []()
						{ cocos2d::Director::getInstance()->replaceScene(view::cocos::SettingsScene::CreateScene()); }, ScreenSettleSeconds, Prefix + "settings.png", Width, Height });
					GShow.Shots.PushBack({ []()
						{ PlayLevel(BuiltinLevel(MatrixLevelIndex)); }, LevelPlaySeconds, Prefix + "level.png", Width, Height });
					GShow.Shots.PushBack({ []()
						{ PressEscape(); }, ResizeSettleSeconds, Prefix + "pause.png", Width, Height });
				}
			}
		}

		// A showcase level is a test run, which draws the bot's debug overlay (labels, markers): hidden for a clean picture.
		void HideBotOverlayLater(const float InSeconds = 1.5f)
		{
			cocos2d::Director::getInstance()->getScheduler()->schedule([](float)
				{
					if (auto* const Game = dynamic_cast<view::cocos::GameScene*>(cocos2d::Director::getInstance()->getRunningScene()))
					{
						Game->HideForPicture();
					} },
				cocos2d::Director::getInstance(), InSeconds, 0, InSeconds, false, "bot_overlay_clean");
		}

		// Builds the shots of one part. Unknown names add nothing (the run then ends at once).
		void BuildPartShots(const std::string_view InPart)
		{
			if (InPart == "light")
			{
				// A forest map with the sun high and low, then a blast beside the player.
				// the sun high and low on each shadow path: high quality (a shadow per object) and ultra (one height pass over the screen)
				for (const int Quality : { 2, 3 })
				{
					for (const float Elevation : { 53.0f, 14.0f })
					{
						GShow.Shots.PushBack({ [Elevation, Quality]()
							{
								GameContext::Get<ProfileManager>().GetSettings().GraphicsQualityLevel = Quality;
								if (GShow.SizeWidth > 0)
								{
									SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
								}
								GameContext::Get<ProfileManager>().ApplySettings();
								GameContext::Get<DepthLook>().EditSettings().GetLight().SetElevationDeg(Elevation);
								GameContext::Get<DepthLook>().PinTuning();
								cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(BuiltinLevel(7), false));
								HideBotOverlayLater();
							},
							4.0f, cocos2d::StringUtils::format("sun_%s_q%d.png", Elevation > 30.0f ? "high" : "low", Quality), GShow.SizeWidth, GShow.SizeHeight });
					}
				}
				GShow.Shots.PushBack({ []()
					{
						GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([](Vehicle& InTank)
							{
					if (InTank.GetTeam() == ETeam::Player && InTank.GetVisual())
					{
						const cocos2d::Vec2 At{ view::cocos::ToCocos(InTank.GetPosition()) + cocos2d::Vec2(TileSize * 1.5f, TileSize * 1.5f) };
						if (view::cocos::ShockwaveLayer* const Waves = view::cocos::ShockwaveLayer::GetCurrent())
						{
							view::cocos::effects::Explosion(Waves->getParent(), At, true);
						}
					} });
					},
					0.12f, "blast.png" });
				return;
			}
			if (InPart == "scorch" || InPart == "wrecks")
			{
				// A tank blast on grass and on snow, then the mark left after the flash is over. "wrecks": the same on every ground, shot once the wrecks have settled.
				const bool bWrecks{ InPart == "wrecks" };
				for (const char* const Tileset : { "field", "snow", "dirt", "desert" })
				{
					if (!bWrecks && std::string_view(Tileset) != "field" && std::string_view(Tileset) != "snow")
					{
						continue;
					}
					GShow.Shots.PushBack({ [Tileset]()
						{
							if (GShow.SizeWidth > 0)
							{
								SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
							}
							LevelData CurrentLevel{ BuiltinLevel(0) };
							CurrentLevel.Tileset = Tileset;
							for (std::string& Row : CurrentLevel.Rows)
							{
								std::replace_if(Row.begin(), Row.end(), [](const char InTile)
									{ return InTile != 'P' && InTile != 'E' && !(InTile >= '1' && InTile <= '9'); }, '.');
							}
							cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(CurrentLevel, false));
							HideBotOverlayLater(2.0f);
						},
						9.0f, std::string("scorch_") + Tileset + "_0.png", GShow.SizeWidth, GShow.SizeHeight });
					GShow.Shots.PushBack({ []()
						{
							TArray<Vehicle*> Enemies;
							GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&Enemies](Vehicle& InTank)
								{
									if (InTank.GetTeam() == ETeam::Enemy && !InTank.IsDestroying())
									{
										Enemies.PushBack(&InTank);
									} });
							for (Vehicle* const Enemy : Enemies)
							{
								Enemy->ApplyDamage(DropKillDamage, ETeam::Player);
							}
							HideBotOverlayLater(0.3f); },
						bWrecks ? 10.0f : 4.0f, std::string(bWrecks ? "wrecks_" : "scorch_") + Tileset + "_1.png", GShow.SizeWidth, GShow.SizeHeight });
					if (bWrecks)
					{
						// the level has no walls of its own: what stands now are the wrecks, and shooting them breaks them into very dark pieces
						GShow.Shots.PushBack({ []()
							{
								TArray<Wall*> Wrecks;
								GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&Wrecks](Wall& InWall)
									{ Wrecks.PushBack(&InWall); });
								for (Wall* const Wreck : Wrecks)
								{
									Wreck->ApplyDamage(DropKillDamage, ETeam::Player);
								} },
							3.0f, std::string("wrecks_") + Tileset + "_2.png", GShow.SizeWidth, GShow.SizeHeight });
					}
				}
				return;
			}
			if (InPart == "buildings" || InPart == "buildings_light")
			{
				// Each tileset with its two buildings: whole, then worn down (roof torn open), then fallen.
				struct Style
				{
					const char* Tileset;
					char Small;
					char Large;
				};
				const bool bLight{ InPart == "buildings_light" };
				for (const int Quality : { 2, 3 })
					for (const float Elevation : { 53.0f, 14.0f })
						for (const Style& Look : { Style{ "city", 'K', 'L' }, Style{ "field", 'O', 'Q' }, Style{ "dirt", 'U', 'V' }, Style{ "snow", 'K', 'L' }, Style{ "desert", 'U', 'V' } })
						{
							if (!bLight ? (Quality != 2 || Elevation != 53.0f) : (std::string_view(Look.Tileset) != "city" && std::string_view(Look.Tileset) != "field"))
							{
								continue;
							}
							const auto Load = [Look, Quality, Elevation, bLight]()
							{
								if (bLight)
								{
									GameContext::Get<ProfileManager>().GetSettings().GraphicsQualityLevel = Quality;
									GameContext::Get<ProfileManager>().ApplySettings();
									GameContext::Get<DepthLook>().EditSettings().GetLight().SetElevationDeg(Elevation);
									GameContext::Get<DepthLook>().PinTuning();
								}
								if (GShow.SizeWidth > 0)
								{
									SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
								}
								LevelData CurrentLevel{ BuiltinLevel(0) };
								CurrentLevel.Tileset = Look.Tileset;
								for (std::string& Row : CurrentLevel.Rows)
								{
									// Walls and props go; the player and the spawners stay so the level does not end at once.
									std::replace_if(Row.begin(), Row.end(), [](const char InTile)
										{ return InTile != 'P' && InTile != 'E' && !(InTile >= '1' && InTile <= '9'); }, '.');
								}
								CurrentLevel.Rows[1][1] = Look.Small;
								CurrentLevel.Rows[1][5] = Look.Large;
								CurrentLevel.Rows[6][2] = Look.Small;
								CurrentLevel.Rows[6][9] = Look.Large;
								cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(CurrentLevel, false));
							};
							const auto Hurt = [](const int InHits)
							{
								TArray<Wall*> Found;
								GameContext::Get<ObjectsFactory>().ForEachObject<Wall>([&Found](Wall& InWall)
									{
								if (InWall.IsBuilding())
								{
									Found.PushBack(&InWall);
								} });
								for (Wall* const Building : Found)
								{
									const model::RectF Box{ Building->GetCollisionRect() };
									for (int Hit = 0; Hit < InHits; ++Hit)
									{
										const float X{ Box.GetMinX() + Box.Size.X * (0.2f + 0.15f * static_cast<float>(Hit)) };
										Building->Chip(model::RectF(X, Box.GetMinY() - 2.0f, 4.0f, 3.0f), model::HitSide::Bottom, 2, 1, false, 7);
									}
								}
							};
							const std::string Name{ std::string(Look.Tileset) + (bLight ? cocos2d::StringUtils::format("_q%d_%s", Quality, Elevation > 30.0f ? "high" : "low") : std::string()) };
							GShow.Shots.PushBack({ Load, 3.0f, "building_" + Name + "_whole.png", GShow.SizeWidth, GShow.SizeHeight });
							GShow.Shots.PushBack({ [Hurt]()
								{ Hurt(3); },
								1.0f, "building_" + Name + "_worn.png", GShow.SizeWidth, GShow.SizeHeight });
							GShow.Shots.PushBack({ [Hurt]()
								{ Hurt(1); },
								1.2f, "building_" + Name + "_worn2.png", GShow.SizeWidth, GShow.SizeHeight });
							GShow.Shots.PushBack({ [Hurt]()
								{ Hurt(20); },
								0.5f, "building_" + Name + "_fallen.png", GShow.SizeWidth, GShow.SizeHeight });
						}
				return;
			}
			if (InPart == "floors")
			{
				// One map per tileset with a lake, a mud patch, a road crossing and a forest patch: the floor materials and their blended edges.
				for (const char* const Tileset : { "field", "dirt", "desert", "snow", "city" })
				{
					GShow.Shots.PushBack({ [Tileset]()
						{
							LevelData CurrentLevel{ BuiltinLevel(7) };
							CurrentLevel.Tileset = Tileset;
							if (GShow.SizeWidth > 0)
							{
								SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
							}
							const int RowCount{ CurrentLevel.GetRowCount() };
							const int ColumnCount{ CurrentLevel.GetColumnCount() };
							CurrentLevel.Ground.Clear();
							for (int Row = 0; Row < RowCount; ++Row)
							{
								std::string Line(static_cast<size_t>(ColumnCount), '.');
								for (int Column = 0; Column < ColumnCount; ++Column)
								{
									const bool bLake{ Row >= 1 && Row <= RowCount / 3 && Column >= 1 && Column <= ColumnCount / 3 };
									const bool bMud{ Row >= 1 && Row <= RowCount / 3 && Column >= ColumnCount * 2 / 3 && Column < ColumnCount - 1 };
									const bool bRoad{ Row == RowCount / 2 || Column == ColumnCount / 2 };
									const bool bForest{ Row >= RowCount * 2 / 3 && Row < RowCount - 1 && Column >= 1 && Column <= ColumnCount / 3 };
									Line[static_cast<size_t>(Column)] = bRoad ? '=' : bLake ? 'w'
																				  : bMud	? '~'
																				  : bForest ? 'f'
																							: '.';
								}
								CurrentLevel.Ground.PushBack(Line);
							}
							cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(CurrentLevel, false));
							HideBotOverlayLater();
						},
						3.0f, cocos2d::StringUtils::format("floors_%s.png", Tileset), GShow.SizeWidth, GShow.SizeHeight });
				}
				return;
			}
			if (InPart == "decor")
			{
				// Small and big decor sprites at game size next to a tank and a wall as the reference; "all" shows every big object of every tileset.
				const auto AddSheet = [](const char* const InTileset, const char* const InKind)
				{
					GShow.Shots.PushBack({ [InTileset, InKind]()
						{
							if (GShow.SizeWidth > 0)
							{
								SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
							}
							cocos2d::Director::getInstance()->replaceScene(CreateDecorSheet(InTileset, InKind));
						},
						1.5f, cocos2d::StringUtils::format("decor_%s_%s.png", InKind, InTileset), GShow.SizeWidth, GShow.SizeHeight });
				};
				for (const char* const Tileset : { "field", "dirt", "desert", "snow", "city" })
				{
					AddSheet(Tileset, "small");
					AddSheet(Tileset, "big");
				}
				AddSheet("field", "all");
				return;
			}
			if (InPart == "decor_light")
			{
				// the first map in the game under several suns (turned, low) and camera pitches: the baked decor shadows must follow
				struct LightCase
				{
					const char* Name;
					float TurnDeg;
					float ElevationDeg;
					float PitchDeg;
				};
				for (const LightCase& Case : { LightCase{ "default", 0.0f, 0.0f, 0.0f }, LightCase{ "low", 0.0f, 20.0f, 0.0f }, LightCase{ "turn_p90", 90.0f, 0.0f, 0.0f }, LightCase{ "turn_m90", -90.0f, 0.0f, 0.0f }, LightCase{ "turn_180", 180.0f, 0.0f, 0.0f }, LightCase{ "pitch_75", 0.0f, 0.0f, 75.0f }, LightCase{ "pitch_35", 0.0f, 0.0f, 35.0f } })
				{
					GShow.Shots.PushBack({ [Case]()
						{
							if (GShow.SizeWidth > 0)
							{
								SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
							}
							model::DepthLookSettings& Settings{ GameContext::Get<DepthLook>().EditSettings() };
							const model::SceneLight Default;
							Settings.GetLight().SetAzimuthDeg(Default.GetAzimuthDeg() + Case.TurnDeg);
							Settings.GetLight().SetElevationDeg(Case.ElevationDeg > 0.0f ? Case.ElevationDeg : Default.GetElevationDeg());
							Settings.GetCamera().SetPitchDeg(Case.PitchDeg > 0.0f ? Case.PitchDeg : model::ViewCamera(51.26f).GetPitchDeg());
							GameContext::Get<DepthLook>().PinTuning();
							cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(BuiltinLevel(0), false));
							HideBotOverlayLater();
						},
						4.0f, std::string("light_") + Case.Name + ".png", GShow.SizeWidth, GShow.SizeHeight });
				}
				return;
			}
			if (InPart == "tank_slots")
			{
				// four player tanks side by side, one per colour slot of configs/looks/tank_look.json ("color_slot" in the tank config)
				GShow.Shots.PushBack({ []()
					{
						if (GShow.SizeWidth > 0)
						{
							SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
						}
						cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(BuiltinLevel(0), false));
						HideBotOverlayLater();
						cocos2d::Director::getInstance()->getScheduler()->schedule([](float)
							{
								Vehicle* Player{ nullptr };
								GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&Player](Vehicle& InTank)
									{
										if (InTank.GetTeam() == ETeam::Player)
										{
											Player = &InTank;
										} });
								if (!Player)
								{
									return;
								}
								const std::string_view Config{ GameContext::Get<ResourceManager>().ResolvePath(ids::configs::PlayerTank, model::ResourceKind::Config).View() };
								for (int Slot = 0; Slot < 4; ++Slot)
								{
									model::JsonValue::Object Overrides;
									Overrides.InsertOrAssign("position", model::JsonValue(model::Vec2f{ (4.0f + 2.0f * Slot) * 64.0f, 9.0f * 64.0f }));
									Overrides.InsertOrAssign("color_slot", model::JsonValue(static_cast<double>(Slot)));
									GameContext::Get<ObjectsFactory>().CreateBeside<Vehicle>(Config, *Player, Overrides);
								} }, &GShow, 0.0f, 0, 0.5f, false, "showcase_tank_slots");
					},
					2.5f, "tank_slots.png", GShow.SizeWidth, GShow.SizeHeight });
				return;
			}
			if (InPart == "decor_sun")
			{
				for (const auto& [Name, Fall] : { std::pair{ "sun_low", cocos2d::Vec2(-30.0f, -10.0f) }, std::pair{ "sun_turn", cocos2d::Vec2(-8.0f, -8.0f) } })
				{
					GShow.Shots.PushBack({ [Fall]()
						{
							if (GShow.SizeWidth > 0)
							{
								SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
							}
							cocos2d::Director::getInstance()->replaceScene(CreateGridSheet("field", Fall));
						},
						1.5f, std::string(Name) + ".png", GShow.SizeWidth, GShow.SizeHeight });
				}
				return;
			}
			if (InPart == "decor_grid")
			{
				for (const char* const Tileset : { "field", "dirt", "desert", "snow", "city" })
				{
					GShow.Shots.PushBack({ [Tileset]()
						{
							if (GShow.SizeWidth > 0)
							{
								SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
							}
							cocos2d::Director::getInstance()->replaceScene(CreateGridSheet(Tileset));
						},
						1.5f, cocos2d::StringUtils::format("grid_%s.png", Tileset), GShow.SizeWidth, GShow.SizeHeight });
				}
				return;
			}
			if (InPart == "decor_tuning")
			{
				for (const char* const Tileset : { "field", "dirt", "desert", "snow", "city" })
				{
					GShow.Shots.PushBack({ [Tileset]()
						{
							if (GShow.SizeWidth > 0)
							{
								SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
							}
							cocos2d::Director::getInstance()->replaceScene(CreateTuningSheet(Tileset));
						},
						1.5f, cocos2d::StringUtils::format("tuning_%s.png", Tileset), GShow.SizeWidth, GShow.SizeHeight });
				}
				return;
			}
			if (InPart == "weather")
			{
				// One map under the weather of every tileset, then the blasts and wall breaks next to each other.
				for (const char* const Tileset : { "snow", "desert", "field", "dirt", "city" })
				{
					GShow.Shots.PushBack({ [Tileset]()
						{
							if (GShow.SizeWidth > 0)
							{
								SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
							}
							LevelData CurrentLevel{ BuiltinLevel(7) };
							CurrentLevel.Tileset = Tileset;
							cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(CurrentLevel, false));
						},
						3.0f, cocos2d::StringUtils::format("weather_%s.png", Tileset), GShow.SizeWidth, GShow.SizeHeight });
				}
				for (const float Wait : { 0.15f, 0.45f })
				{
					GShow.Shots.PushBack({ []()
						{
							view::cocos::ParticleLayer* const Particles = view::cocos::ParticleLayer::GetCurrent();
							if (!Particles)
							{
								return;
							}
							int Column{ 0 };
							for (const char* const Effect : { "break_brick", "break_stone", "break_wood", "explosion_shell", "explosion_mine", "explosion_mortar", "explosion_tank" })
							{
								const cocos2d::Vec2 At(TileSize * (1.5f + 3.0f * static_cast<float>(Column % 4)), TileSize * (Column < 4 ? 8.0f : 3.0f));
								view::cocos::effects::Play(Effect, Particles->getParent(), At);
								++Column;
							}
						},
						Wait, Wait < 0.3f ? "blasts_early.png" : "blasts_late.png" });
				}
				return;
			}
			if (InPart == "coop")
			{
				// Local co-op: a pad joins through the real input path, so the second tank, its panel and its pad hints are the real ones.
				GShow.Shots.PushBack({ []()
					{
						struct JoinSource : ports::IInputSource
						{
							ButtonHandler Handler;
							void SetButtonHandler(const ButtonHandler& InHandler) override { Handler = InHandler; }
						};
						static JoinSource Source;
						if (GShow.SizeWidth > 0)
						{
							SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
						}
						GameContext::Get().SetInputSource(&Source);
						GameContext::Get<InputManager>().AttachSource();
						GameContext::Get<InputManager>().StartJoin();
						model::ButtonEvent Press;
						Press.Button = model::InputButton::FromPad(model::PadButton::A, 2);
						Press.bPressed = true;
						Source.Handler(Press);
						cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(BuiltinLevel(0), false));
					},
					2.5f, "coop.png", GShow.SizeWidth, GShow.SizeHeight });
				return;
			}
			if (InPart == "coop_join")
			{
				// Level 3 has no start script: one player plays, a second pad joins during play with Start, then both drive and fire.
				struct JoinSource : ports::IInputSource
				{
					ButtonHandler Handler;
					void SetButtonHandler(const ButtonHandler& InHandler) override { Handler = InHandler; }
				};
				static JoinSource Source;
				static const auto Press = [](const model::InputButton& InButton, const bool bInPressed)
				{
					model::ButtonEvent Event;
					Event.Button = InButton;
					Event.bPressed = bInPressed;
					Source.Handler(Event);
				};
				GShow.Shots.PushBack({ []()
					{
						if (GShow.SizeWidth > 0)
						{
							SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
						}
						GameContext::Get().SetInputSource(&Source);
						GameContext::Get<InputManager>().AttachSource();
						cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(BuiltinLevel(2), false));
					},
					2.0f, "coop_join_1_alone.png", GShow.SizeWidth, GShow.SizeHeight });
				GShow.Shots.PushBack({ []()
					{
						Press(model::InputButton::FromKey(model::Key::D), true);
						Press(model::InputButton::FromKey(model::Key::D), false);
						Press(model::InputButton::FromPad(model::PadButton::Start, 2), true);
						Press(model::InputButton::FromPad(model::PadButton::Start, 2), false);
					},
					1.5f, "coop_join_2_joined.png", GShow.SizeWidth, GShow.SizeHeight });
				GShow.Shots.PushBack({ []()
					{
						Press(model::InputButton::FromPad(model::PadButton::DPadRight, 2), true);
						Press(model::InputButton::FromPad(model::PadButton::A, 2), true);
						Press(model::InputButton::FromKey(model::Key::W), true);
						Press(model::InputButton::FromKey(model::Key::Space), true);
					},
					1.5f, "coop_join_3_both_playing.png", GShow.SizeWidth, GShow.SizeHeight });
				return;
			}
			if (InPart == "squad")
			{
				// Level 5 lies with an ally pickup in it; then the squad display (an ally forced in) as bars under the tanks and as chips in the corner.
				GShow.Shots.PushBack({ []()
					{
						if (GShow.SizeWidth > 0)
						{
							SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
						}
						cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(BuiltinLevel(4), false));
					},
					1.0f, "ally_pickup.png", GShow.SizeWidth, GShow.SizeHeight });
				for (const int Mode : { 0, 1 })
				{
					GShow.Shots.PushBack({ [Mode]()
						{
							if (GShow.SizeWidth > 0)
							{
								SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
							}
							GameContext::Get<ProfileManager>().GetSettings().SquadHudMode = Mode;
							LevelData WithAlly{ BuiltinLevel(4) };
							WithAlly.bAlly = true;
							cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(WithAlly, false));
						},
						2.5f, Mode == 0 ? "squad_bars.png" : "squad_chips.png", GShow.SizeWidth, GShow.SizeHeight });
				}
				return;
			}
			if (InPart == "effects")
			{
				// Trails, lights with shadows and slow motion in a running battle; the player's own profile stays as it is.
				GShow.Shots.PushBack({ []()
					{
						auto& Profiles{ GameContext::Get<ProfileManager>() };
						Profiles.BeginOverride(Profiles.GetOwner().Difficulty, { { std::string("slow_motion"), 1 } }, 0);
						PlayLevel(BossLevel());
					},
					3.0f, "effects_1.png" });
				GShow.Shots.PushBack({ []() {}, 0.7f, "effects_2.png" });
				GShow.Shots.PushBack({ []() {}, 1.3f, "effects_3.png" });
				GShow.Shots.PushBack({ []()
					{
						GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([](Vehicle& InTank)
							{ InTank.Control(ECommandType::SlowMotion); });
					},
					0.8f, "effects_slow.png" });
				// A shot on a quiet map, caught while it flies: first at normal speed, then slowed.
				for (const bool bSlow : { false, true })
				{
					GShow.Shots.PushBack({ [bSlow]()
						{
							cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(BuiltinLevel(0), false));
							cocos2d::Director::getInstance()->getScheduler()->schedule([bSlow](float)
								{ GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([bSlow](Vehicle& InTank)
									  {
							if (InTank.GetTeam() == ETeam::Player)
							{
								if (bSlow)
								{
									InTank.Control(ECommandType::SlowMotion);
								}
								InTank.Fire();
							} }); }, &GShow, 0.0f, 0, 1.0f, false, "showcase_shot");
						},
						bSlow ? 1.4f : 1.12f, bSlow ? "trail_slow.png" : "trail.png" });
				}
				BuildPartShots("upgrades");
				return;
			}
			if (InPart == "menu_seat")
			{
				// The main menu's player 2 seat: free, a pad asking with Start, and seated after confirming with A.
				struct JoinSource : ports::IInputSource
				{
					ButtonHandler Handler;
					void SetButtonHandler(const ButtonHandler& InHandler) override { Handler = InHandler; }
				};
				static JoinSource Source;
				static const auto Press = [](const model::InputButton& InButton)
				{
					model::ButtonEvent Event;
					Event.Button = InButton;
					Event.bPressed = true;
					Source.Handler(Event);
					Event.bPressed = false;
					Source.Handler(Event);
				};
				GShow.Shots.PushBack({ []()
					{
						if (GShow.SizeWidth > 0)
						{
							SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
						}
						GameContext::Get().SetInputSource(&Source);
						GameContext::Get<InputManager>().AttachSource();
						cocos2d::Director::getInstance()->replaceScene(view::cocos::MenuScene::CreateScene());
					},
					ScreenSettleSeconds, "menu_seat_1_free.png", GShow.SizeWidth, GShow.SizeHeight });
				GShow.Shots.PushBack({ []()
					{
						Press(model::InputButton::FromKey(model::Key::Down));
						Press(model::InputButton::FromPad(model::PadButton::Start, 2));
					},
					1.0f, "menu_seat_2_popup.png", GShow.SizeWidth, GShow.SizeHeight });
				GShow.Shots.PushBack({ []()
					{ Press(model::InputButton::FromPad(model::PadButton::A, 2)); },
					1.0f, "menu_seat_3_seated.png", GShow.SizeWidth, GShow.SizeHeight });
				GShow.Shots.PushBack({ []()
					{
						ProfileManager& Profiles{ GameContext::Get<ProfileManager>() };
						if (PlayerProfile* const Guest = Profiles.Find(Profiles.GetSeatProfileId(1)))
						{
							Guest->DamageSteps = 2;
						} },
					1.0f, "menu_seat_4_damaged.png", GShow.SizeWidth, GShow.SizeHeight });
				static const auto ShowProfile = [](const std::size_t InSeat)
				{
					cocos2d::Scene* const Scene{ cocos2d::Director::getInstance()->getRunningScene() };
					if (cocos2d::Node* const Shown = Scene->getChildByName("SHOWCASE_PROFILE"))
					{
						Shown->removeFromParent();
					}
					if (auto* const Window = view::cocos::ProfileWindow::Create(InSeat, []() {}))
					{
						Window->setName("SHOWCASE_PROFILE");
						Scene->addChild(Window, 100);
					}
				};
				GShow.Shots.PushBack({ []()
					{ ShowProfile(1); },
					1.0f, "profile_1_guest.png", GShow.SizeWidth, GShow.SizeHeight });
				// Down twice to the name row, then Enter.
				GShow.Shots.PushBack({ []()
					{
						Press(model::InputButton::FromKey(model::Key::Down));
						Press(model::InputButton::FromKey(model::Key::Down));
						Press(model::InputButton::FromKey(model::Key::Right));
						Press(model::InputButton::FromKey(model::Key::Enter));
					},
					1.0f, "profile_2_typing.png", GShow.SizeWidth, GShow.SizeHeight });
				GShow.Shots.PushBack({ []()
					{ ShowProfile(0); },
					1.0f, "profile_3_owner.png", GShow.SizeWidth, GShow.SizeHeight });
				// A colour step swaps only that part of the tank: shot halfway through the slide (the slide takes 0.22 s).
				GShow.Shots.PushBack({ []()
					{
						ShowProfile(0);
						for (int Step = 0; Step < 1; ++Step)
						{
							Press(model::InputButton::FromKey(model::Key::Down));
						}
						Press(model::InputButton::FromKey(model::Key::Right));
					},
					0.11f, "profile_4_turret_swap.png", GShow.SizeWidth, GShow.SizeHeight });
				GShow.Shots.PushBack({ []()
					{
						ShowProfile(0);
						for (int Step = 0; Step < 2; ++Step)
						{
							Press(model::InputButton::FromKey(model::Key::Down));
						}
						Press(model::InputButton::FromKey(model::Key::Right));
					},
					0.11f, "profile_5_hull_swap.png", GShow.SizeWidth, GShow.SizeHeight });
				return;
			}
			if (InPart == "menu")
			{
				GShow.Shots.PushBack({ []()
					{ cocos2d::Director::getInstance()->replaceScene(view::cocos::MenuScene::CreateScene()); }, ScreenSettleSeconds, "menu.png" });
				return;
			}
			if (InPart == "credits")
			{
				GShow.Shots.PushBack({ []()
					{ cocos2d::Director::getInstance()->replaceScene(view::cocos::MenuScene::CreateScene()); }, ScreenSettleSeconds, "menu.png" });
				GShow.Shots.PushBack({ []()
					{
						auto* const Menu = view::cocos::SceneCast<view::cocos::MenuScene>(cocos2d::Director::getInstance()->getRunningScene());
						if (Menu)
						{
							Menu->ShowCredits();
						}
					},
					ScreenSettleSeconds, "credits.png" });
				return;
			}
			if (InPart == "menu_damaged")
			{
				GShow.Shots.PushBack({ []()
					{
						auto& CurrentProfile{ GameContext::Get<ProfileManager>().GetOwner() };
						CurrentProfile.DamageSteps = 3;
						cocos2d::Director::getInstance()->replaceScene(view::cocos::MenuScene::CreateScene());
					},
					ScreenSettleSeconds, "menu_damaged.png" });
				return;
			}
			if (InPart == "settings")
			{
				GShow.Shots.PushBack({ []()
					{ cocos2d::Director::getInstance()->replaceScene(view::cocos::SettingsScene::CreateScene()); }, ScreenSettleSeconds, "settings.png" });
				GShow.Shots.PushBack({ []()
					{
						view::cocos::SettingsPanel::OpenOnTab("SETTINGS_SECTION_GRAPHICS");
						cocos2d::Director::getInstance()->replaceScene(view::cocos::SettingsScene::CreateScene());
					},
					ScreenSettleSeconds, "settings_display.png" });
				return;
			}
			if (InPart == "upgrades")
			{
				GShow.Shots.PushBack({ []()
					{ cocos2d::Director::getInstance()->replaceScene(view::cocos::UpgradesScene::CreateScene()); }, ScreenSettleSeconds, "upgrades.png" });
				GShow.Shots.PushBack({ []()
					{
						GameContext::Get<ProfileManager>().Create();
						cocos2d::Director::getInstance()->replaceScene(view::cocos::UpgradesScene::CreateScene()); },
					ScreenSettleSeconds, "upgrades_profiles.png" });
				GShow.Shots.PushBack({ []()
					{ cocos2d::Director::getInstance()->replaceScene(view::cocos::UpgradesScene::CreateLayoutEditor()); }, ScreenSettleSeconds, "upgrades_edit.png" });
				return;
			}
			if (InPart == "effects_editor")
			{
				GShow.Shots.PushBack({ []()
					{ cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateEffectsEditorScene("explosion_tank")); }, ScreenSettleSeconds, "effects.png" });
				// the next frame of the loop, after the scene has started
				GShow.Shots.PushBack({ []() {}, 1.5f, "effects_playing.png" });
				return;
			}
			if (InPart == "editor")
			{
				GShow.Shots.PushBack({ []()
					{ cocos2d::Director::getInstance()->replaceScene(view::cocos::EditorScene::CreateScene()); }, ScreenSettleSeconds, "editor.png" });
				for (const std::size_t Tab : { std::size_t{ 3 }, std::size_t{ 4 } })
				{
					GShow.Shots.PushBack({ [Tab]()
						{
							if (auto* const Editor = view::cocos::SceneCast<view::cocos::EditorScene>(cocos2d::Director::getInstance()->getRunningScene()))
							{
								Editor->SelectTab(Tab);
							}
						},
						ScreenSettleSeconds, Tab == 3 ? "editor_modifiers.png" : "editor_points.png" });
				}
				return;
			}
			if (InPart == "loading")
			{
				GShow.Shots.PushBack({ []()
					{ cocos2d::Director::getInstance()->replaceScene(view::cocos::LoadingScene::CreateForLevel(BossLevelIndex, LoadingHoldSeconds)); }, LoadingShotSeconds, "loading.png" });
				return;
			}
			if (InPart == "widget-views")
			{
				for (const char* const View : { "upgrade_blueprint", "upgrades", "main_menu", "upgrade_blueprint", "settings", "pause", "editor_library", "hud_health", "debug", "upgrade_blueprint" })
				{
					GShow.Shots.PushBack({ [View]()
						{
							auto* const Editor = view::cocos::WidgetEditorScene::create();
							Editor->ShowView(View);
							cocos2d::Director::getInstance()->replaceScene(Editor);
						},
						0.5f, std::string("view_") + View + ".png" });
				}
				return;
			}
			if (InPart == "widget-zoom")
			{
				GShow.Shots.PushBack({ []()
					{ cocos2d::Director::getInstance()->replaceScene(view::cocos::WidgetEditorScene::create()); }, 1.0f, "view_list.png" });
				for (const char* const View : { "settings", "upgrade_blueprint" })
				{
					GShow.Shots.PushBack({ [View]()
						{
							auto* const Editor = view::cocos::WidgetEditorScene::create();
							Editor->ShowView(View);
							cocos2d::Director::getInstance()->replaceScene(Editor);
						},
						1.0f, std::string("zoom_") + View + ".png" });
				}
				return;
			}
			if (InPart == "widget-imgui")
			{
				GShow.Shots.PushBack({ []()
					{
						auto* const Editor = view::cocos::WidgetEditorScene::create();
						Editor->ShowView("upgrades");
						cocos2d::Director::getInstance()->replaceScene(Editor);
					},
					0.8f, "imgui_off.png" });
				GShow.Shots.PushBack({ []()
					{
						auto* const Editor = static_cast<view::cocos::WidgetEditorScene*>(cocos2d::Director::getInstance()->getRunningScene());
						Editor->SelectTreeLine(1);
						Editor->ToggleImGui();
					},
					1.0f, "imgui_on.png" });
				return;
			}
			if (InPart == "widget-select")
			{
				GShow.Shots.PushBack({ []()
					{
						auto* const Editor = view::cocos::WidgetEditorScene::create();
						Editor->ShowView("upgrades");
						cocos2d::Director::getInstance()->replaceScene(Editor);
					},
					0.8f, "select_open.png" });
				for (const int Line : { 1, 2, 3, 5, 0, 1 })
				{
					GShow.Shots.PushBack({ [Line]()
						{
							static_cast<view::cocos::WidgetEditorScene*>(cocos2d::Director::getInstance()->getRunningScene())->SelectTreeLine(Line);
						},
						0.8f, "select_" + std::to_string(Line) + ".png" });
				}
				return;
			}
			if (InPart == "widget-loop")
			{
				for (int Round = 0; Round < 8; ++Round)
				{
					GShow.Shots.PushBack({ []()
						{ view::cocos::SwitchScene(view::cocos::WidgetEditorScene::CreateScene()); }, 0.8f, "loop_widgets.png" });
					GShow.Shots.PushBack({ []()
						{ view::cocos::SwitchScene(view::cocos::UpgradesScene::CreateLayoutEditor()); }, 0.8f, "loop_tree.png" });
					GShow.Shots.PushBack({ []()
						{ view::cocos::SwitchScene(view::cocos::WidgetEditorScene::CreateScene()); }, 0.8f, "loop_widgets.png" });
					GShow.Shots.PushBack({ []()
						{ view::cocos::SwitchScene(view::cocos::GameScene::CreateEffectsEditorScene("explosion_tank")); }, 1.5f, "loop_effects.png" });
					GShow.Shots.PushBack({ []()
						{ view::cocos::SwitchScene(view::cocos::MenuScene::CreateScene()); }, 0.8f, "loop_menu.png" });
				}
				return;
			}
			if (InPart == "widget-editor")
			{
				GShow.Shots.PushBack({ []()
					{ cocos2d::Director::getInstance()->replaceScene(view::cocos::WidgetEditorScene::CreateScene()); }, ScreenSettleSeconds, "widget_editor_views.png" });
				GShow.Shots.PushBack({ []()
					{
						auto* const Editor = view::cocos::WidgetEditorScene::create();
						Editor->ShowView("debug");
						cocos2d::Director::getInstance()->replaceScene(Editor);
					},
					ScreenSettleSeconds, "widget_editor.png" });
				return;
			}
			if (InPart == "light-editor")
			{
				for (int Index = 0; Index < 3; ++Index)
				{
					GShow.Shots.PushBack({ [Index]()
						{ cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateLightEditorScene(Index == 2 ? 4 : Index)); }, ScreenSettleSeconds, "light_editor_" + std::to_string(Index) + ".png" });
				}
				return;
			}
			if (InPart == LookGalleryId)
			{
				GShow.Shots.PushBack({ []()
					{ Galleries::Play(LookGalleryId); }, StayOpenSeconds, "tank_look.png" });
				return;
			}
			if (InPart == "galleries")
			{
				for (const GalleryEntry& Entry : Galleries::GetAll())
				{
					const std::string Id{ Entry.Id };
					GShow.Shots.PushBack({ [Id]()
						{ Galleries::Play(Id); }, LookGallerySeconds, "gallery_" + Id + ".png" });
				}
				return;
			}
			if (InPart == "script")
			{
				// The scripted scene of level 1, caught at a few moments; each shot restarts the level and waits longer.
				for (const float Seconds : { 9.0f, 13.0f, 15.0f })
				{
					GShow.Shots.PushBack({ []()
						{ PlayLevel(BuiltinLevel(0)); }, Seconds, cocos2d::StringUtils::format("script_%02d.png", static_cast<int>(Seconds * 10)) });
				}
				return;
			}
			if (InPart == "wreck")
			{
				// Enemies destroyed on the drop level, caught while the hull flies apart, then while the wreck smokes.
				for (const float After : { 0.15f, 0.4f, 2.5f })
				{
					GShow.Shots.PushBack({ []()
						{ PlayDropLevel(); }, DropKillSeconds + After, cocos2d::StringUtils::format("wreck_%03d.png", static_cast<int>(After * 100)) });
				}
				// The wreck gallery: setup after 1 s, kill after 1 s more.
				for (const float After : { 2.3f, 4.5f })
				{
					GShow.Shots.PushBack({ []()
						{ Galleries::Play("wrecks"); }, After, cocos2d::StringUtils::format("wreck_gallery_%02d.png", static_cast<int>(After * 10)) });
				}
				return;
			}
			if (InPart == "previews")
			{
				// The settings preview pictures: level 1 at 200% for every art style and quality (pixel art has no merger, so one picture).
				static constexpr int PreviewMapScale = 150;
				for (int Style = 0; Style < ArtStyleCount; ++Style)
				{
					const int Qualities{ GetArtStyleDef(Style).bWallMerge ? model::GraphicsQualityCount : 1 };
					for (int Quality = 0; Quality < Qualities; ++Quality)
					{
						GShow.Shots.PushBack({ [Style, Quality]()
							{
								if (cocos2d::Director::getInstance()->isPaused())
								{
									cocos2d::Director::getInstance()->resume();
								}
								DeviceSettings& Settings{ GameContext::Get<ProfileManager>().GetSettings() };
								Settings.ArtStyle = Style;
								Settings.GraphicsQualityLevel = Quality;
								Settings.MapScale = PreviewMapScale;
								GameContext::Get<ProfileManager>().ApplySettings();
								// The running level blocks a texture swap; it is replaced right away, so the swap is safe here.
								ApplyTextureQualitySetting(static_cast<int>(GetArtStyleDef(Style).Textures));
								PlayLevel(BuiltinLevel(0));
								// a showcase level is a test run, which draws the bot's debug overlay
								cocos2d::Director::getInstance()->getScheduler()->schedule([](float)
									{
								if (auto* const Game = dynamic_cast<view::cocos::GameScene*>(cocos2d::Director::getInstance()->getRunningScene()))
								{
									Game->HideForPicture();
								} },
									cocos2d::Director::getInstance(), PreviewCleanSeconds, 0, PreviewCleanSeconds, false, "preview_clean");
								cocos2d::Director::getInstance()->getScheduler()->schedule([](float)
									{ cocos2d::Director::getInstance()->pause(); },
									cocos2d::Director::getInstance(), PreviewFreezeSeconds, 0, PreviewFreezeSeconds, false, "preview_freeze");
							},
							PreviewShotSeconds, GetArtStyleDef(Style).bWallMerge ? cocos2d::StringUtils::format("preview_s%d_q%d.png", Style, Quality) : cocos2d::StringUtils::format("preview_s%d.png", Style) });
					}
				}
				return;
			}
			if (InPart == "walls" || InPart == "bricks")
			{
				// Close-ups of the merged walls (brick, stone, wood blocks) per tileset at Ultra and a high sun, as references for the wall art.
				// "bricks": eight brick blocks, two rows of four, to see how the walls vary
				const bool bBricks{ InPart == "bricks" };
				const int WallMapScale{ bBricks ? 80 : 130 };
				static constexpr float WallSunDeg = 85.0f;
				for (const char* const Tileset : { "city", "field", "dirt", "desert", "snow" })
				{
					GShow.Shots.PushBack({ [Tileset, bBricks, WallMapScale]()
						{
							DeviceSettings& Settings{ GameContext::Get<ProfileManager>().GetSettings() };
							if (cocos2d::Director::getInstance()->isPaused())
							{
								cocos2d::Director::getInstance()->resume();
							}
							Settings.GraphicsQualityLevel = model::GraphicsQualityCount - 1;
							if (GShow.SizeWidth > 0)
							{
								SetVirtualFrame(GShow.SizeWidth, GShow.SizeHeight);
							}
							Settings.MapScale = WallMapScale;
							GameContext::Get<ProfileManager>().ApplySettings();
							GameContext::Get<DepthLook>().EditSettings().GetLight().SetElevationDeg(WallSunDeg);
							GameContext::Get<DepthLook>().PinTuning();
							LevelData CurrentLevel{ BuiltinLevel(0) };
							CurrentLevel.Tileset = Tileset;
							for (std::string& Row : CurrentLevel.Rows)
							{
								std::replace_if(Row.begin(), Row.end(), [](const char InTile)
									{ return InTile != 'P' && InTile != 'E' && !(InTile >= '1' && InTile <= '9'); }, '.');
							}
							// three 2x2 blocks side by side just above the player, where the camera looks
							int PlayerX{ 0 };
							int PlayerY{ 0 };
							for (int Y = 0; Y < static_cast<int>(CurrentLevel.Rows.Size()); ++Y)
							{
								const std::size_t Found{ CurrentLevel.Rows[Y].find('P') };
								if (Found != std::string::npos)
								{
									PlayerX = static_cast<int>(Found);
									PlayerY = Y;
								}
							}
							const int Blocks{ bBricks ? 8 : 3 };
							for (int Block = 0; Block < Blocks; ++Block)
							{
								const int Left{ bBricks ? PlayerX - 6 + (Block % 4) * 3 : PlayerX - 4 + Block * 3 };
								const int Bottom{ bBricks ? PlayerY - 1 - (Block / 4) * 3 : PlayerY - 1 };
								for (int Y = Bottom - 2; Y < Bottom; ++Y)
								{
									if (Y < 0)
									{
										continue;
									}
									std::string& Row{ CurrentLevel.Rows[Y] };
									for (int X = Left; X < Left + 2; ++X)
									{
										if (X >= 0 && X < static_cast<int>(Row.size()) && Row[X] == '.')
										{
											Row[X] = bBricks ? '#' : "#SW"[Block];
										}
									}
								}
							}
							PlayLevel(CurrentLevel);
							cocos2d::Director::getInstance()->getScheduler()->schedule([](float)
								{
								if (auto* const Game = dynamic_cast<view::cocos::GameScene*>(cocos2d::Director::getInstance()->getRunningScene()))
								{
									Game->HideForPicture();
								} },
								cocos2d::Director::getInstance(), PreviewCleanSeconds, 0, PreviewCleanSeconds, false, "walls_clean");
							cocos2d::Director::getInstance()->getScheduler()->schedule([](float)
								{ cocos2d::Director::getInstance()->pause(); },
								cocos2d::Director::getInstance(), PreviewFreezeSeconds, 0, PreviewFreezeSeconds, false, "walls_freeze");
						},
						PreviewShotSeconds, std::string(bBricks ? "bricks_" : "walls_") + Tileset + ".png", GShow.SizeWidth, GShow.SizeHeight });
				}
				return;
			}
			if (InPart == "boss")
			{
				GShow.Shots.PushBack({ []()
					{ PlayLevel(BossLevel()); }, LevelPlaySeconds, "boss.png" });
				return;
			}
			if (InPart == "drops")
			{
				GShow.Shots.PushBack({ []()
					{ PlayDropLevel(); }, DropShotSeconds, "drops.png" });
				return;
			}
			if (InPart == "matrix")
			{
				AddMatrixShots();
				return;
			}
			if (InPart == "clip")
			{
				GShow.Shots.PushBack({ []()
					{ PlayLevel(BuiltinLevel(ClipLevelIndex)); }, ClipWarmUpSeconds, "" });
				return;
			}
			for (int Index = 0; Index < LevelLoader::GetBuiltinCount(); ++Index)
			{
				if (InPart == LevelPartName(Index))
				{
					AddLevelPart(Index);
					return;
				}
			}
		}

		// Without --part: every part in one run, as the release screenshots were made.
		void BuildAllShots()
		{
			BuildPartShots("galleries");
			for (const std::string_view Part : { "loading", "menu", "settings", "upgrades", "editor" })
			{
				BuildPartShots(Part);
			}
			for (int Index = 0; Index < LevelLoader::GetBuiltinCount(); ++Index)
			{
				AddLevelPart(Index);
			}
			for (const std::string_view Part : { "boss", "drops", "clip" })
			{
				BuildPartShots(Part);
			}
		}

		// The older single-purpose flags, each one a part.
		constexpr std::string_view LegacyFlagParts[][2] = {
			{ "--script", "script" },
			{ "--wreck", "wreck" },
			{ "--upgrades", "upgrades" },
			{ "--widget-editor", "widget-editor" },
			{ "--look-gallery", LookGalleryId },
			{ "--look", "galleries" },
		};

		void BuildShots()
		{
			const std::string Part{ ParseShowcasePart(GetCommandLineA()) };
			std::tie(GShow.SizeWidth, GShow.SizeHeight) = ParseShowcaseSize(GetCommandLineA());
			if (!Part.empty())
			{
				BuildPartShots(Part);
				return;
			}
			for (const auto& Legacy : LegacyFlagParts)
			{
				const std::wstring Flag(Legacy[0].begin(), Legacy[0].end());
				if (HasArgument(Flag.c_str()))
				{
					BuildPartShots(Legacy[1]);
					return;
				}
			}
			BuildAllShots();
		}

		std::string ClipFramePath(const int InFrame)
		{
			return GShow.Folder + cocos2d::StringUtils::format("clip/frame_%04d.png", InFrame);
		}

		void Next()
		{
			++GShow.Index;
			GShow.bShown = false;
		}

		void Tick()
		{
			if (GShow.Index >= GShow.Shots.Size())
			{
				if (GShow.ClipCaptured >= GShow.ClipFrames)
				{
					WriteReportAndExit();
				}
				return;
			}

			cocos2d::Director* const Director = cocos2d::Director::getInstance();
			if (GShow.bCapturing && Director->isPaused())
			{
				// The saved-file callback comes through the scheduler, which a paused Director no longer updates.
				Director->getScheduler()->update(0.0f);
				return;
			}
			const Shot& CurrentShot{ GShow.Shots[GShow.Index] };
			if (!GShow.bShown)
			{
				CurrentShot.Show();
				GShow.bShown = true;
				GShow.ShownAt = Clock::now();
				return;
			}
			if (GShow.bCapturing || SecondsSince(GShow.ShownAt) < CurrentShot.WaitSeconds)
			{
				return;
			}

			if (CurrentShot.CaptureWidth > 0 && CaptureMatrixShot(CurrentShot))
			{
				Next();
				return;
			}
			if (!CurrentShot.FileName.empty())
			{
				GShow.bCapturing = true;
				cocos2d::utils::captureScreen([](bool, const std::string&)
					{ GShow.bCapturing = false; Next(); }, GShow.Folder + CurrentShot.FileName);
				return;
			}

			// The clip: every drawn frame is captured, and the game is slowed so that each one advances it by
			// exactly 1/ClipFramesPerSecond (a capture takes longer than a frame of the video).
			auto Scheduler{ cocos2d::Director::getInstance()->getScheduler() };
			const int TotalFrames{ static_cast<int>(ClipSeconds * ClipFramesPerSecond) };
			if (GShow.ClipFrames >= TotalFrames)
			{
				Scheduler->setTimeScale(1.0f);
				Next();
				return;
			}
			// The engine keeps one capture at a time: the next one waits for the previous callback.
			if (GShow.ClipCaptured < GShow.ClipFrames)
			{
				return;
			}
			if (GShow.ClipFrames > 0)
			{
				const float FrameSeconds{ std::max(MinFrameSeconds, SecondsSince(GShow.ClipStart)) };
				Scheduler->setTimeScale((1.0f / ClipFramesPerSecond) / FrameSeconds);
			}
			GShow.ClipStart = Clock::now();
			cocos2d::utils::captureScreen([](bool, const std::string&)
				{ ++GShow.ClipCaptured; }, ClipFramePath(GShow.ClipFrames));
			++GShow.ClipFrames;
		}
	}

	bool IsShowcaseMode(std::string& InFolder)
	{
		if (!bHasDebugTools)
		{
			return false;
		}
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
		// A Unicode application: the CRT fills only the wide argument list (__argv stays null).
		if (!__wargv)
		{
			return false;
		}
		if (HasArgument(L"--look-gallery"))
		{
			InFolder.clear();
			return true;
		}
		for (int Index = 1; Index + 1 < __argc; ++Index)
		{
			if (std::wstring(__wargv[Index]) == L"--showcase")
			{
				const int ByteCount{ WideCharToMultiByte(CP_UTF8, 0, __wargv[Index + 1], -1, nullptr, 0, nullptr, nullptr) };
				std::string Utf8Folder(ByteCount > 0 ? ByteCount - 1 : 0, '\0');
				WideCharToMultiByte(CP_UTF8, 0, __wargv[Index + 1], -1, &Utf8Folder[0], ByteCount, nullptr, nullptr);
				InFolder = Utf8Folder;
				return true;
			}
		}
#endif
		return false;
	}

	std::string ParseShowcaseLanguage(std::string_view InCommandLine)
	{
		constexpr std::string_view Key{ "--language=" };
		const std::size_t Start{ InCommandLine.find(Key) };
		if (Start == std::string_view::npos)
		{
			return "uk";
		}
		const std::size_t ValueStart{ Start + Key.size() };
		return std::string(InCommandLine.substr(ValueStart, InCommandLine.find(' ', ValueStart) - ValueStart));
	}

	std::optional<PixelSize> ParseShowcaseWindow(std::string_view InCommandLine)
	{
		constexpr std::string_view Key{ "--window=" };
		const std::size_t Start{ InCommandLine.find(Key) };
		if (Start == std::string_view::npos)
		{
			return std::nullopt;
		}
		const std::string Value(InCommandLine.substr(Start + Key.size(), InCommandLine.find(' ', Start) - Start - Key.size()));
		int Width{ 0 };
		int Height{ 0 };
		char Separator{ 0 };
		std::istringstream Stream(Value);
		if (!(Stream >> Width >> Separator >> Height) || (Separator != 'x' && Separator != 'X') || Width <= 0 || Height <= 0)
		{
			return std::nullopt;
		}
		return PixelSize{ Width, Height };
	}

	void RunShowcase(std::string_view InFolder)
	{
		GShow = ShowcaseRun();
		GShow.RunStart = Clock::now();
		GShow.Folder = InFolder;
		if (!GShow.Folder.empty() && GShow.Folder.back() != '/' && GShow.Folder.back() != '\\')
		{
			GShow.Folder += '/';
		}
		if (!GShow.Folder.empty())
		{
			cocos2d::FileUtils::getInstance()->createDirectory(GShow.Folder + "clip/");
		}

		UseTemporaryProfile();
		MoveWindowToPrimaryScreen();
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
		if (const std::optional<PixelSize> Window = ParseShowcaseWindow(GetCommandLineA()))
		{
			ResizeBorderlessWindow(*Window);
		}
#endif
		LoadGameData(true);
		auto& CurrentProfile{ GameContext::Get<ProfileManager>().GetOwner() };
		GameContext::Get<ProfileManager>().GetSettings().CurrentLanguage = ParseShowcaseLanguage(GetCommandLineA());
		CurrentProfile.Coins = ShowcaseCoins;
		CurrentProfile.LevelsCompleted = 2;
		CurrentProfile.Upgrades[GameContext::Get<UpgradeManager>().GetUpgrades().Front().Id] = 1;
		if (const std::optional<int> Style = ParseShowcaseArtStyle(GetCommandLineA()))
		{
			GameContext::Get<ProfileManager>().GetSettings().ArtStyle = *Style;
		}
		GameContext::Get<ProfileManager>().ApplySettings();

		BuildShots();
		cocos2d::Director::getInstance()->runWithScene(view::cocos::MenuScene::CreateScene());
		// Ticks after every drawn frame, like the menu tests.
		cocos2d::Director::getInstance()->getEventDispatcher()->addCustomEventListener(cocos2d::Director::EVENT_AFTER_DRAW, [](cocos2d::EventCustom*)
			{ Tick(); });
	}

} // namespace tests
} // namespace game
