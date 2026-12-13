#include "tests/unit/headless/UiStyleTests.h"
#include "tests/unit/engine/UnitTestHelpers.h"

#include "ports/ILogSink.h"
#include <algorithm>
#include <fstream>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <thread>
#include "2d/CCFontAtlas.h"
#include "2d/CCFontAtlasCache.h"
#include "ui/CocosConvert.h"
#include "core/ConfigReader.h"
#include "core/DataConverter.h"
#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/JsonConfigNode.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"
#include "templates/TFunctionRef.h"
#include "templates/TManagerSet.h"
#include "templates/TObjectPool.h"
#include "templates/TRingBuffer.h"
#include "templates/TSlotMap.h"
#include "templates/TStoredString.h"
#include "templates/TUniquePtr.h"
#include "templates/TTemplateHelper.h"
#include "core/ObjectCast.h"
#include "core/ResourceIds.h"
#include "templates/TTypeList.h"
#include "view/cocos/fx/GroundShadow.h"
#include "view/cocos/fx/ShadowLayer.h"
#include "game/ai/AiQueries.h"
#include "game/ai/AiSettings.h"
#include "game/ai/AiSettingsLoader.h"
#include "game/components/Ability.h"
#include "game/components/Buff.h"
#include "game/components/Stats.h"
#include "game/components/StatsLoader.h"
#include "game/level/EnemyCatalog.h"
#include "game/level/EnemyCatalogLoader.h"
#include "game/level/EnemySpawner.h"
#include "game/level/LevelDataLoader.h"
#include "game/level/LevelLoader.h"
#include "game/objects/Bullet.h"
#include "game/objects/Vehicle.h"
#include "game/objects/TankLoader.h"
#include "game/objects/Wall.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/control/PlayerControls.h"
#include "view/cocos/fx/TankTilt.h"
#include "model/input/InputBindings.h"
#include "model/ai/CloakCycle.h"
#include "model/progression/CampaignList.h"
#include "model/editor/CustomLibrary.h"
#include "model/render/DepthLookSettings.h"
#include "model/editor/LightControlRules.h"
#include "model/editor/LightEditorSpawns.h"
#include "model/editor/LitClassesWriter.h"
#include "services/ArtStyle.h"
#include "services/DepthLook.h"
#include "view/cocos/fx/SpriteLight.h"
#include "model/render/PointLights.h"
#include "model/render/GraphicsQuality.h"
#include "model/physics/GridPath.h"
#include "model/render/Animation.h"
#include "model/render/BarMeter.h"
#include "model/progression/HoverBook.h"
#include "model/render/MapCamera.h"
#include "model/render/VisibilityMap.h"
#include "model/render/RichText.h"
#include "model/render/MusicDirector.h"
#include "model/render/ScriptCamera.h"
#include "model/base/ScriptPlayer.h"
#include "model/combat/BulletClash.h"
#include "model/ai/AiFeatureSet.h"
#include "model/ai/AiTactic.h"
#include "model/ai/CampWatch.h"
#include "model/ai/AiTactics.h"
#include "model/base/ConfigCatalog.h"
#include "model/combat/Cooldown.h"
#include "model/combat/Countdown.h"
#include "model/combat/GameEvents.h"
#include "model/combat/GameObject.h"
#include "model/physics/PhysicsObject.h"
#include "model/base/Scheduler.h"
#include "ports/IObjectVisual.h"
#include "viewmodel/GameObjectState.h"
#include "model/base/TimerManager.h"
#include "templates/TTimeBudget.h"
#include "model/base/SimulationClock.h"
#include "model/combat/DropTimer.h"
#include "model/base/WeightedTable.h"
#include "model/combat/PhaseTracker.h"
#include "model/combat/LobFlight.h"
#include "model/ai/RepairPicker.h"
#include "model/combat/ShotSide.h"
#include "model/input/InputContextStack.h"
#include "platform/cocos/CocosKeyboardInput.h"
#include "platform/cocos/LegacyProfile.h"
#include "platform/SplashWindow.h"
#include "ports/IAudioOutput.h"
#include "ports/IStorage.h"
#include "services/ProfileSerializer.h"
#include "model/editor/EditorLayout.h"
#include "model/editor/EditorPalette.h"
#include "model/tilemerge/GroundMap.h"
#include "model/editor/LevelLegend.h"
#include "services/ConfigRefs.h"
#include "services/LevelLegendManager.h"
#include "model/base/JsonValue.h"
#include "model/base/MathTypes.h"
#include "model/base/Random.h"
#include "model/base/NodeNavigator.h"
#include "model/combat/TurnState.h"
#include "model/combat/ArcTurn.h"
#include "model/combat/ChargeState.h"
#include "model/progression/UpgradeTree.h"
#include "model/progression/AchievementBook.h"
#include "model/combat/DeathPenalty.h"
#include "model/progression/DifficultyBook.h"
#include "model/combat/DropRoller.h"
#include "model/base/RefCounted.h"
#include "platform/AllocationCounter.h"
#include "model/base/ResourceStatus.h"
#include "model/base/ResourceTable.h"
#include "model/render/ScreenLayout.h"
#include "model/render/WidgetLayout.h"
#include "model/render/TextSize.h"
#include "model/physics/CellGrid.h"
#include "model/base/WorkQueue.h"
#include "scenes/WidgetEditorScene.h"
#include "scenes/MenuScene.h"
#include "scenes/SettingsScene.h"
#include "services/ResourceHolder.h"
#include "services/ResourceLoadJob.h"
#include "services/AudioManager.h"
#include "platform/DisplaySettings.h"
#include "services/ResourceManager.h"
#include "ui/LayoutWidget.h"
#include "ui/WidgetFactory.h"
#include "viewmodel/MenuEditSession.h"
#include "viewmodel/ViewDef.h"
#include "viewmodel/WidgetDef.h"
#include "viewmodel/WidgetEditSession.h"
#include "services/GlyphCoverage.h"
#include "services/ProfileManager.h"
#include "ui/RenderOrder.h"
#include "services/StringsManager.h"
#include "services/UiStyle.h"
#include "services/UpgradeManager.h"
#include "services/AchievementManager.h"
#include "tests/editor/EditorHistoryTests.h"
#include "tests/world/CollisionTests.h"
#include "tests/world/TileMergeTests.h"
#include "tests/editor/EditorLayoutTests.h"
#include "tests/editor/EditorLibraryTests.h"
#include "tests/editor/EditorToolsTests.h"
#include "tests/Showcase.h"
#include "tests/TestSelection.h"
#include "ui/Widgets.h"

namespace game::tests
{
void AddPortTests(TestSuite& InSuite)
{
	InSuite.Add("CustomLibrary: levels and campaigns are kept in the storage index", [](TestContext& InContext)
		{
						FakeStorage Storage;
						model::CustomLibrary Library;
						InContext.Expect(!Library.Load(Storage), "no index file yet");
						InContext.Expect(Library.MakeLevelId() == "custom_1", "first level id");
						InContext.Expect(Library.AddLevel("custom_1") && Library.AddLevel("desert_run") && !Library.AddLevel("custom_1"), "ids are unique");
						InContext.Expect(!Library.AddLevel("Bad Id") && !Library.AddLevel("") && !Library.AddLevel(std::string(41, 'a')), "invalid ids are refused");
						InContext.Expect(Library.MakeLevelId() == "custom_2", "next free id");
						InContext.Expect(model::CustomLibrary::LevelFileName("desert_run") == "level_desert_run.json", "level file name");

						const std::string_view CampaignId{ Library.AddCampaign("Desert") };
						InContext.Expect(CampaignId == "campaign_1" && Library.AddCampaign("Other") == "campaign_2", "campaign ids");
						InContext.Expect(Library.SetCampaignLevels(CampaignId, TArray<FPersistentString>{ FPersistentString("desert_run"), FPersistentString("missing"), FPersistentString("custom_1") }), "campaign levels set");
						InContext.Expect(Library.FindCampaign(CampaignId)->LevelIds == TArray<FPersistentString>{ FPersistentString("desert_run"), FPersistentString("custom_1") }, "unknown levels are dropped, order kept");
						InContext.Expect(Library.SetProgress(CampaignId, 9, -5), "progress set");
						InContext.Expect(Library.FindCampaign(CampaignId)->CompletedLevels == 2 && Library.FindCampaign(CampaignId)->Coins == 0, "progress is clamped");
						Library.SetProgress(CampaignId, 1, 40);
						InContext.Expect(Library.GetNextPosition(CampaignId) == 1, "the next level is the first one not completed");
						InContext.Expect(Library.RecordWin(CampaignId, 0, 10) && Library.FindCampaign(CampaignId)->CompletedLevels == 1 && Library.FindCampaign(CampaignId)->Coins == 50, "an old win adds coins but does not move back");
						InContext.Expect(Library.RecordWin(CampaignId, 1, 5) && Library.GetNextPosition(CampaignId) == 1 && Library.FindCampaign(CampaignId)->CompletedLevels == 2, "the last win completes the campaign, next stays on the last level");
						InContext.Expect(!Library.RecordWin(CampaignId, 2, 5) && !Library.RecordWin("none", 0, 5), "a bad position or campaign is refused");
						Library.SetProgress(CampaignId, 1, 40);

						InContext.Expect(Library.Save(Storage), "saved");
						model::CustomLibrary Loaded;
						InContext.Expect(Loaded.Load(Storage), "loaded");
						InContext.Expect(Loaded.GetLevelIds() == Library.GetLevelIds() && Loaded.GetCampaigns().Size() == 3, "levels and campaigns round-trip");
						const model::CampaignDef* const Campaign = Loaded.FindCampaign(CampaignId);
						InContext.Expect(Campaign && Campaign->Name == "Desert" && Campaign->CompletedLevels == 1 && Campaign->Coins == 40
							&& Campaign->LevelIds == TArray<FPersistentString>{ FPersistentString("desert_run"), FPersistentString("custom_1") }, "campaign progress and coins round-trip");

						InContext.Expect(Loaded.SetCampaignLevels(CampaignId, TArray<FPersistentString>{ FPersistentString("custom_1"), FPersistentString("desert_run") }) && Loaded.FindCampaign(CampaignId)->CompletedLevels == 0, "a changed list resets progress");
						InContext.Expect(Loaded.RemoveLevel("custom_1") && !Loaded.HasLevel("custom_1"), "a level is removed");
						InContext.Expect(Loaded.FindCampaign(CampaignId)->LevelIds == TArray<FPersistentString>{ FPersistentString("desert_run") }, "and leaves its campaigns");
						InContext.Expect(Loaded.RemoveCampaign("campaign_2") && !Loaded.RemoveCampaign("campaign_2"), "a campaign is removed once");
						InContext.Expect(Loaded.AssignLevel("desert_run", "campaign_1") && Loaded.FindCampaign("campaign_1")->LevelIds == TArray<FPersistentString>{ FPersistentString("desert_run") }
						&& Loaded.FindCampaign("custom")->LevelIds.IsEmpty(), "a level moves from the default campaign into another");
						InContext.Expect(Loaded.AssignLevel("desert_run", "custom") && Loaded.FindCampaign("custom")->LevelIds.Size() == 1 && Loaded.FindCampaign("campaign_1")->LevelIds.IsEmpty(), "and back");
						InContext.Expect(!Loaded.RemoveCampaign(std::string(model::CustomLibrary::DefaultCampaignId)), "the default campaign stays");
						InContext.Expect(Loaded.FindCampaign(std::string(model::CustomLibrary::DefaultCampaignId))->LevelIds == TArray<FPersistentString>{ FPersistentString("desert_run") }, "new levels went into the default campaign");
						Storage.Files[std::string(model::CustomLibrary::IndexFileName)] = "{ \"levels\": [\"lone\"], \"campaigns\": [] }";
						model::CustomLibrary Old;
						InContext.Expect(Old.Load(Storage) && Old.FindCampaign("custom")->LevelIds == TArray<FPersistentString>{ FPersistentString("lone") }, "a level without a campaign moves into the default one");

						Storage.Files[std::string(model::CustomLibrary::IndexFileName)] = "{ broken";
						InContext.Expect(!Loaded.Load(Storage) && Loaded.HasLevel("desert_run"), "a broken index is refused and leaves the library alone"); });

	InSuite.Add("JsonValue: ToString writes text that parses back to the same value", [](TestContext& InContext)
		{
						model::JsonValue::Object Members;
						Members.InsertOrAssign("name", model::JsonValue("a \"quoted\"\nline\t\\"));
						Members.InsertOrAssign("empty_string", model::JsonValue(""));
						Members.InsertOrAssign("number", model::JsonValue(42));
						Members.InsertOrAssign("FString", model::JsonValue(FPersistentString("test")));
						Members.InsertOrAssign("count", model::JsonValue(-7));
						Members.InsertOrAssign("ratio", model::JsonValue(0.25));
						Members.InsertOrAssign("on", model::JsonValue(true));
						Members.InsertOrAssign("empty", model::JsonValue(model::JsonValue::Array()));
						Members.InsertOrAssign("list", model::JsonValue(model::JsonValue::Array{ model::JsonValue(1), model::JsonValue("two"), model::JsonValue() }));
						model::JsonValue::Object Inner;
						Inner.InsertOrAssign("x", model::JsonValue(3));
						Members.InsertOrAssign("inner", model::JsonValue(std::move(Inner)));
						const model::JsonValue Original{ std::move(Members) };

						bool bOk{ false };
						const model::JsonValue Parsed{ model::JsonValue::Parse(Original.ToString(), &bOk) };
						InContext.Expect(bOk, "the text is valid JSON");
						InContext.Expect(Parsed == Original, "the value survives the round trip"); });

	InSuite.Add("ProfileSerializer: a profile survives a round trip and a damaged file gives defaults", [](TestContext& InContext)
		{
						PlayerProfile Original;
						Original.Coins = 123;
						Original.BestScore = 4567;
						Original.LevelsCompleted = 3;
						Original.Upgrades["armor"] = 2;
						Original.Upgrades["speed"] = 1;
						DeviceSettings OriginalSettings;
						OriginalSettings.CurrentLanguage = "pl";
						OriginalSettings.bSoundEnabled = false;
						OriginalSettings.FpsLimit = 144;
						OriginalSettings.bVerticalSync = false;
						OriginalSettings.CurrentWindowMode = EWindowMode::Borderless;
						OriginalSettings.MapScale = 75;
						OriginalSettings.WindowPosition = PixelPoint{ -20, 30 };
						OriginalSettings.ArtStyle = static_cast<int32>(EArtStyle::PixelArt);
						OriginalSettings.EffectsVolume = 40;

						Original.Id = FPersistentString{ "owner-id" };
						Original.Name = "Player 1";
						const auto Node{ JsonConfigNode::Parse(ProfileSerializer::ToJson(Original), "test") };
						const PlayerProfile Read{ ProfileSerializer::FromJson(*Node) };
						const auto SettingsNode{ JsonConfigNode::Parse(ProfileSerializer::SettingsToJson(OriginalSettings), "settings") };
						const DeviceSettings ReadSettings{ ProfileSerializer::SettingsFromJson(*SettingsNode) };
						InContext.Expect(Read.Coins == 123 && Read.BestScore == 4567 && Read.LevelsCompleted == 3, "progress");
						InContext.Expect(Read.Upgrades == Original.Upgrades, "upgrades");
						InContext.Expect(ReadSettings.CurrentLanguage == "pl" && !ReadSettings.bSoundEnabled && ReadSettings.FpsLimit == 144 && !ReadSettings.bVerticalSync, "settings");
						InContext.Expect(ReadSettings.CurrentWindowMode == EWindowMode::Borderless && ReadSettings.MapScale == 75, "window");
						InContext.Expect(ReadSettings.WindowPosition && ReadSettings.WindowPosition.Get().X == -20 && ReadSettings.WindowPosition.Get().Y == 30, "window position");
						InContext.Expect(ReadSettings.ArtStyle == static_cast<int32>(EArtStyle::PixelArt) && ReadSettings.EffectsVolume == 40, "art style and volume");
						const auto OldProfile{ JsonConfigNode::Parse("{\"texture_quality\": 0}", "old") };
						InContext.Expect(ProfileSerializer::FromJson(*OldProfile, &OriginalSettings).Id.IsEmpty(), "legacy profile loads without an ID");
						InContext.Expect(OriginalSettings.ArtStyle == static_cast<int32>(EArtStyle::PixelArt), "an old SD profile becomes pixel art");
						const auto OldQuality{ JsonConfigNode::Parse("{\"graphics_quality\": 3}", "old") };
						InContext.ExpectEqual(ProfileSerializer::FromJson(*OldQuality, &OriginalSettings).Coins, 0, "legacy profile defaults to zero coins");
						InContext.ExpectEqual(OriginalSettings.GraphicsQualityLevel, static_cast<int32>(model::GraphicsQuality::High), "an old quality index loses Very Low");

						for (const EWindowMode Mode : { EWindowMode::Windowed, EWindowMode::Borderless, EWindowMode::BorderlessWindow })
						{
							DeviceSettings WithMode;
							WithMode.CurrentWindowMode = Mode;
							const auto ModeNode{ JsonConfigNode::Parse(ProfileSerializer::SettingsToJson(WithMode), "test") };
							InContext.Expect(ProfileSerializer::SettingsFromJson(*ModeNode).CurrentWindowMode == Mode, "every window mode survives save and load");
						}
						const auto UnknownMode{ JsonConfigNode::Parse("{\"window_mode\": 99}", "test") };
						InContext.Expect(ProfileSerializer::SettingsFromJson(*UnknownMode).CurrentWindowMode == EWindowMode::Windowed, "an unknown mode falls back to a window");

						const auto Empty{ JsonConfigNode::Parse("{}", "test") };
						const PlayerProfile Fresh{ ProfileSerializer::FromJson(*Empty) };
						const DeviceSettings FreshSettings{ ProfileSerializer::SettingsFromJson(*Empty) };
						InContext.Expect(Fresh.Coins == 0 && FreshSettings.bSoundEnabled && FreshSettings.FpsLimit == 60 && !FreshSettings.WindowPosition, "missing keys give defaults"); });

	InSuite.Add("ScreenLayout: any aspect ratio fills the window, the design area stays whole and centred", [](TestContext& InContext)
		{
						const model::Vec2f Design(1024.0f, 864.0f);
						const TArray<std::pair<std::string, model::Vec2f>> Frames = {
							{ "4:3",{ 1024.0f, 768.0f } },{ "16:9",{ 1920.0f, 1080.0f } },{ "16:10",{ 1680.0f, 1050.0f } },
							{ "21:9",{ 2560.0f, 1080.0f } },{ "5:4",{ 1280.0f, 1024.0f } },{ "phone 9:19.5",{ 1080.0f, 2340.0f } },
							{ "tablet 3:4",{ 1536.0f, 2048.0f } },{ "the design size", Design } };
						for (const auto& [Name, Frame] : Frames)
						{
							const model::ScreenLayout Layout(Design, Frame);
							const model::Vec2f Visible{ Layout.GetVisibleSize() };
							InContext.ExpectNear(Visible.X * Layout.GetScale(), Frame.X, 0.5f, Name + ": the visible width fills the window");
							InContext.ExpectNear(Visible.Y * Layout.GetScale(), Frame.Y, 0.5f, Name + ": the visible height fills the window");
							InContext.Expect(Visible.X >= Design.X - 0.01f && Visible.Y >= Design.Y - 0.01f, Name + ": the design area is never cut");
							InContext.Expect(std::fabs(Visible.X - Design.X) < 0.01f || std::fabs(Visible.Y - Design.Y) < 0.01f, Name + ": the design area touches two edges");
							const model::RectF Rect{ Layout.GetVisibleRect() };
							InContext.ExpectNear(Rect.GetCenter().X, Design.X / 2, 0.01f, Name + ": centred across");
							InContext.ExpectNear(Rect.GetCenter().Y, Design.Y / 2, 0.01f, Name + ": centred up and down");
						}

						const model::ScreenLayout Wide(Design, model::Vec2f(1920.0f, 1080.0f));
						InContext.ExpectNear(Wide.GetScale(), 1.25f, 0.001f, "16:9 scale");
						InContext.ExpectNear(Wide.GetDesignOffset().X, 256.0f, 0.01f, "16:9: 256 extra units on each side");
						const model::Vec2f TopRight{ Wide.GetAnchor(model::ScreenAnchor::TopRight) };
						const model::Vec2f BottomLeft{ Wide.GetAnchor(model::ScreenAnchor::BottomLeft) };
						InContext.Expect(std::fabs(TopRight.X - 1280.0f) < 0.01f && std::fabs(TopRight.Y - 864.0f) < 0.01f, "16:9: the top right corner");
						InContext.Expect(std::fabs(BottomLeft.X + 256.0f) < 0.01f && std::fabs(BottomLeft.Y) < 0.01f, "16:9: the bottom left corner is left of the design area");
						const model::Vec2f Placed{ Wide.Place(model::ScreenAnchor::TopLeft, model::Vec2f(16.0f, -48.0f)) };
						InContext.Expect(std::fabs(Placed.X + 240.0f) < 0.01f && std::fabs(Placed.Y - 816.0f) < 0.01f, "16:9: a point placed from the top left corner");

						const model::ScreenLayout Old(Design, model::Vec2f(1024.0f, 768.0f));
						InContext.ExpectNear(Old.GetVisibleSize().X, 1152.0f, 0.01f, "4:3 is wider than the design area");
						const model::ScreenLayout Phone(Design, model::Vec2f(1080.0f, 1920.0f));
						InContext.Expect(Phone.GetDesignOffset().X == 0.0f && Phone.GetDesignOffset().Y > 400.0f, "a tall phone gets the extra room above and below");
						const model::Vec2f Bottom{ Phone.GetAnchor(model::ScreenAnchor::Bottom) };
						InContext.Expect(std::fabs(Bottom.X - 512.0f) < 0.01f && Bottom.Y < 0.0f, "a tall phone: the bottom edge is below the design area");

						const model::ScreenLayout Broken(Design, model::Vec2f(0.0f, 0.0f));
						InContext.Expect(Broken.GetScale() == 1.0f && Broken.GetVisibleSize().X == Design.X, "an empty window falls back to the design size"); });

	InSuite.Add("Splash: a small window centred on the work area, never bigger than it", [](TestContext& InContext)
		{
						const PixelRect Work{ 0, 0, 1920, 1040 };
						const PixelRect Rect{ ComputeSplashRect({ 512, 432 }, Work) };
						InContext.Expect(Rect.Left == 704 && Rect.Top == 304 && Rect.Right == 1216 && Rect.Bottom == 736, "centred on a 1080p work area");
						const PixelRect Second{ ComputeSplashRect({ 512, 432 }, { -1280, 100, 0, 1124 }) };
						InContext.Expect(Second.Left == -896 && Second.Top == 396, "a work area left of the primary one");
						const PixelRect Tiny{ ComputeSplashRect({ 512, 432 }, { 0, 0, 400, 300 }) };
						InContext.Expect(Tiny.Left == 0 && Tiny.Top == 0 && Tiny.Right == 400 && Tiny.Bottom == 300, "a tiny area: the splash fills it");
						const PixelSize Size{ GetSplashSize(GameContext::Get<UiStyle>().GetSplash().Width) };
						InContext.ExpectNear(static_cast<float>(Size.Width) / Size.Height, DesignWidth / DesignHeight, 0.01f, "the splash has the design proportions");
						InContext.Expect(Size.Width < DesignWidth, "and is smaller than the design size"); });

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
	InSuite.Add("Splash: a borderless splash shows while the game window waits hidden for its saved place", [](TestContext& InContext)
		{
						const HWND Window{ CheckedCast<cocos2d::GLViewImpl>(cocos2d::Director::getInstance()->getOpenGLView())->getWin32Window() };
						const DeviceSettings& Saved{ GameContext::Get<ProfileManager>().GetSettings() };
						ApplyWindowMode(Saved.CurrentWindowMode);
						const PixelPoint StartPosition{ GetWindowPosition() };
						bool bShownEvent{ false };
						auto Listener = cocos2d::Director::getInstance()->getEventDispatcher()->addCustomEventListener(GameWindowShownEvent,
							[&bShownEvent](cocos2d::EventCustom*) { bShownEvent = true; });

						SplashWindow Splash;
						InContext.Expect(Splash.Open(GetSplashSize(480), false, viewmodel::SplashStyle()) && Splash.IsOpen(), "the splash opens");
						const PixelRect Rect{ Splash.GetRect() };
						InContext.Expect(Rect.Right - Rect.Left == GetSplashSize(480).Width && Rect.Bottom - Rect.Top == GetSplashSize(480).Height, "at the splash size, without a frame");
						HideGameWindowUntilPlaced(false);
						InContext.Expect(IsGameWindowHiddenUntilPlaced() && !IsWindowVisible(Window), "the game window is hidden");

						ApplyWindowMode(Saved.CurrentWindowMode, StartPosition);
						InContext.Expect(!IsGameWindowHiddenUntilPlaced() && IsWindowVisible(Window) && bShownEvent, "shown once placed, and it says so");
						const PixelSize Expected{ GetExpectedWindowedSize() };
						InContext.Expect(GetWindowClientSize().Width == Expected.Width && GetWindowClientSize().Height == Expected.Height, "at the saved size");
						InContext.Expect(GetWindowPosition().X == StartPosition.X && GetWindowPosition().Y == StartPosition.Y, "at the saved place");
						Splash.Close();
						InContext.Expect(!Splash.IsOpen(), "the splash closes");
						cocos2d::Director::getInstance()->getEventDispatcher()->removeEventListener(Listener); });
#endif

	InSuite.Add("Borderless window: as big as asked, never over the screen, centred on it", [](TestContext& InContext)
		{
						const PixelRect Screen{ 100, 50, 2660, 1490 };
						const PixelRect Fits{ ComputeBorderlessRect({ 1000, 600 }, Screen) };
						InContext.Expect(Fits.Right - Fits.Left == 1000 && Fits.Bottom - Fits.Top == 600, "the asked size");
						InContext.Expect(Fits.Left == 880 && Fits.Top == 470, "centred");
						const PixelRect Full{ ComputeBorderlessRect({ 2560, 1440 }, Screen) };
						InContext.Expect(Full.Left == Screen.Left && Full.Top == Screen.Top && Full.Right == Screen.Right && Full.Bottom == Screen.Bottom, "full height of the screen, not less");
						const PixelRect Capped{ ComputeBorderlessRect({ 5000, 3000 }, Screen) };
						InContext.Expect(Capped.Right - Capped.Left == 2560 && Capped.Bottom - Capped.Top == 1440, "capped to the screen"); });

	InSuite.Add("Showcase: --window=WxH sets the window size of the pictures", [](TestContext& InContext)
		{
						const auto Wide{ ParseShowcaseWindow("TanksClone.exe --showcase out --window=1600x900 --background") };
						InContext.Expect(Wide && Wide->Width == 1600 && Wide->Height == 900, "a size in the middle of the line");
						const auto Last{ ParseShowcaseWindow("--showcase out --window=1024X768") };
						InContext.Expect(Last && Last->Width == 1024 && Last->Height == 768, "a size at the end, capital X");
						InContext.Expect(!ParseShowcaseWindow("--showcase out") && !ParseShowcaseWindow("--window=big") && !ParseShowcaseWindow("--window=0x5"), "none or a bad one"); });

	InSuite.Add("TextScales: sizes cycle, unknown values are Small, config factors override the defaults", [](TestContext& InContext)
		{
						using model::TextScales;
						using model::ETextSize;
						InContext.Expect(TextScales::Next(ETextSize::Small) == ETextSize::Medium && TextScales::Next(ETextSize::Medium) == ETextSize::Large
							&& TextScales::Next(ETextSize::Large) == ETextSize::Small, "Small -> Medium -> Large -> Small");
						InContext.Expect(TextScales::FromIndex(2) == ETextSize::Large && TextScales::FromIndex(7) == ETextSize::Small && TextScales::FromIndex(-1) == ETextSize::Small, "stored numbers");

						const TextScales Defaults;
						InContext.Expect(Defaults.Get(ETextSize::Small) < 1.0f && Defaults.Get(ETextSize::Medium) == 1.0f && Defaults.Get(ETextSize::Large) > 1.0f,
							"by default Small is a little below the design size");

						const auto Node{ JsonConfigNode::Parse("{\"text_scales\": [0.8, 1.1, 0.1]}", "test") };
						const TextScales Read{ TextScales::FromConfig(*Node) };
						InContext.ExpectNear(Read.Get(ETextSize::Small), 0.8f, 0.001f, "small from the config");
						InContext.ExpectNear(Read.Get(ETextSize::Medium), 1.1f, 0.001f, "medium from the config");
						InContext.ExpectNear(Read.Get(ETextSize::Large), TextScales::MinScale, 0.001f, "a tiny factor is raised to the minimum");
						const auto Short{ JsonConfigNode::Parse("{\"text_scales\": [0.95]}", "test") };
						InContext.ExpectNear(TextScales::FromConfig(*Short).Get(ETextSize::Large), Defaults.Get(ETextSize::Large), 0.001f, "missing factors keep their defaults");

						const TextScales& Shipped{ GameContext::Get<UiStyle>().GetWidgets().TextScales };
						InContext.Expect(Shipped.Get(ETextSize::Small) < Shipped.Get(ETextSize::Medium) && Shipped.Get(ETextSize::Medium) < Shipped.Get(ETextSize::Large),
							"the shipped sizes grow from Small to Large");

						DeviceSettings Original;
						InContext.Expect(Original.CurrentTextSize == ETextSize::Small, "new device settings use Small");
						Original.CurrentTextSize = ETextSize::Large;
						const auto Saved{ JsonConfigNode::Parse(ProfileSerializer::SettingsToJson(Original), "test") };
						InContext.Expect(ProfileSerializer::SettingsFromJson(*Saved).CurrentTextSize == ETextSize::Large, "the text size survives saving device settings"); });

	InSuite.Add("Storage: an old profile.plist is converted once to profile.json", [](TestContext& InContext)
		{
						FakeStorage Storage;
						InContext.Expect(!view::cocos::MigrateLegacyProfile(Storage), "nothing to convert in an empty storage");
						Storage.Files["profile.plist"] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">"
							"<plist version=\"1.0\"><dict><key>coins</key><integer>42</integer><key>sound</key><false/>"
							"<key>upgrades</key><dict><key>armor</key><integer>2</integer></dict></dict></plist>";
						InContext.Expect(view::cocos::MigrateLegacyProfile(Storage), "the old file is converted");
						InContext.Expect(Storage.Exists("profile.plist"), "the old file stays");

						const auto Node{ JsonConfigNode::Parse(Storage.Files["profile.json"], "test") };
						DeviceSettings Settings;
						const PlayerProfile Read{ ProfileSerializer::FromJson(*Node, &Settings) };
						InContext.Expect(Read.Coins == 42 && !Settings.bSoundEnabled && Read.Upgrades.Find("armor") != nullptr && *Read.Upgrades.Find("armor") == 2, "the progress carries over");
						InContext.Expect(!view::cocos::MigrateLegacyProfile(Storage), "an existing profile.json is never overwritten"); });

	InSuite.Add("AudioManager: sounds go through the audio port, nothing plays while disabled", [](TestContext& InContext)
		{
						AudioManager& Audio{ GameContext::Get<AudioManager>() };
						const bool bWasEnabled{ Audio.IsEnabled() };
						const float WasVolume{ Audio.GetVolume() };
						FakeAudioOutput Fake;
						Audio.SetOutput(&Fake);
						Audio.SetEnabled(true);
						Audio.SetVolume(0.5f);

						Audio.Play(ids::sounds::Pause);
						InContext.Expect(Fake.Played.Size() == 1 && Fake.Played[0].first == "sounds/pause.wav" && Fake.Played[0].second == 0.5f, "the file of the id and the volume reach the port");
						Audio.Play(model::ResourceId());
						Audio.Play(model::ResourceId("sfx.no_such_sound"));
						InContext.ExpectEqual(Fake.Played.Size(), std::size_t(1), "an empty or unknown id plays nothing");

						Audio.SetEnabled(false);
						InContext.ExpectEqual(Fake.StopCount, 1, "disabling stops the playing sounds");
						Audio.Play(ids::sounds::Pause);
						InContext.ExpectEqual(Fake.Played.Size(), std::size_t(1), "nothing plays while disabled");

						Audio.SetEnabled(bWasEnabled);
						Audio.SetVolume(WasVolume);
						Audio.SetOutput(nullptr); });

	InSuite.Add("PlayerControls: actions become commands and the newest held movement wins", [](TestContext& InContext)
		{
						using model::InputAction;
						TArray<ECommandType> Commands;
						PlayerControls Controls([&Commands](const ECommandType InCommand) { Commands.PushBack(InCommand); });
						const auto Press = [&Controls](const InputAction InAction) { Controls.OnAction(model::InputEvent{ InAction, true }); };
						const auto Release = [&Controls](const InputAction InAction) { Controls.OnAction(model::InputEvent{ InAction, false }); };

						Press(InputAction::MoveUp);
						Press(InputAction::MoveRight);
						Release(InputAction::MoveRight);
						Release(InputAction::MoveUp);
						InContext.Expect(Commands == TArray<ECommandType>({ ECommandType::MoveForward, ECommandType::MoveRight, ECommandType::MoveForward, ECommandType::Stop }),
							"releasing the newest movement goes back to the one still held, then stops");

						Commands.Clear();
						Press(InputAction::Fire);
						Press(InputAction::Ability1);
						Press(InputAction::SwitchWeapon);
						Press(InputAction::UiConfirm);
						Release(InputAction::Fire);
						InContext.Expect(Commands == TArray<ECommandType>({ ECommandType::StartFiring, ECommandType::UseAbility, ECommandType::SwitchWeapon, ECommandType::StopFiring }),
							"gameplay actions; menu actions are ignored"); });

	InSuite.Add("PlayerControls: a locked player ignores keys, locking stops what is held", [](TestContext& InContext)
		{
						TArray<ECommandType> Commands;
						PlayerControls Controls([&Commands](const ECommandType InCommand) { Commands.PushBack(InCommand); });
						Controls.OnAction({ model::InputAction::MoveLeft, true });
						Controls.OnAction({ model::InputAction::Fire, true });
						Commands.Clear();
						Controls.SetLocked(true);
						InContext.Expect(Commands.Size() == 2 && !Controls.IsMoveHeld() && !Controls.IsFireHeld(), "locking sends StopFiring and Stop");
						Commands.Clear();
						Controls.OnAction({ model::InputAction::MoveRight, true });
						Controls.OnAction({ model::InputAction::Fire, true });
						InContext.Expect(Commands.IsEmpty(), "locked: no command");
						Controls.SetLocked(false);
						Controls.OnAction({ model::InputAction::MoveRight, true });
						InContext.Expect(Commands.Size() == 1, "unlocked: keys work again"); });

	InSuite.Add("PlayerControls: fire is held until released; ReleaseAll lets go of everything", [](TestContext& InContext)
		{
						using model::InputAction;
						TArray<ECommandType> Commands;
						PlayerControls Controls([&Commands](const ECommandType InCommand) { Commands.PushBack(InCommand); });
						const auto Press = [&Controls](const InputAction InAction) { Controls.OnAction(model::InputEvent{ InAction, true }); };

						Press(InputAction::Fire);
						Press(InputAction::Fire);
						InContext.Expect(Controls.IsFireHeld() && Commands == TArray<ECommandType>({ ECommandType::StartFiring }), "a repeated press does not start firing twice");

						Commands.Clear();
						Press(InputAction::MoveUp);
						Controls.ReleaseAll();
						InContext.Expect(!Controls.IsFireHeld() && !Controls.IsMoveHeld(), "nothing is held after ReleaseAll");
						InContext.Expect(Commands == TArray<ECommandType>({ ECommandType::MoveForward, ECommandType::StopFiring, ECommandType::Stop }), "the tank stops firing and moving");

						Commands.Clear();
						Controls.ReleaseAll();
						Controls.OnAction(model::InputEvent{ InputAction::Fire, false });
						InContext.Expect(Commands.IsEmpty(), "nothing to let go of twice; a release without a press sends nothing"); });

	InSuite.Add("Input: the Cocos adapter turns engine key codes into keyboard buttons", [](TestContext& InContext)
		{
						using Code = cocos2d::EventKeyboard::KeyCode;
						using view::cocos::CocosKeyboardInput;
						InContext.Expect(view::cocos::CocosKeyboardInput::ToKey(Code::KEY_W) == model::Key::W && view::cocos::CocosKeyboardInput::ToKey(Code::KEY_CAPITAL_W) == model::Key::W, "both letter cases");
						InContext.Expect(view::cocos::CocosKeyboardInput::ToKey(Code::KEY_3) == model::Key::Digit3 && view::cocos::CocosKeyboardInput::ToKey(Code::KEY_F3) == model::Key::F3, "digits and F-keys");
						InContext.Expect(view::cocos::CocosKeyboardInput::ToKey(Code::KEY_BACK) == model::Key::Escape, "the phone's Back is Esc");
						InContext.Expect(view::cocos::CocosKeyboardInput::ToKey(Code::KEY_KP_ENTER) == model::Key::KeypadEnter, "keypad Enter"); });
}
} // namespace game::tests
