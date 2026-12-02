#include "tests/unit/engine/ResourceTests.h"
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
#include "game/GroundShadow.h"
#include "game/ShadowLayer.h"
#include "game/ai/AiQueries.h"
#include "game/ai/AiSettings.h"
#include "game/ai/AiSettingsLoader.h"
#include "game/components/Ability.h"
#include "game/components/Buff.h"
#include "game/components/Stats.h"
#include "game/components/StatsLoader.h"
#include "game/EnemyCatalog.h"
#include "game/EnemyCatalogLoader.h"
#include "game/EnemySpawner.h"
#include "game/LevelDataLoader.h"
#include "game/LevelLoader.h"
#include "game/objects/Bullet.h"
#include "game/objects/Tank.h"
#include "game/objects/TankLoader.h"
#include "game/objects/Wall.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/PlayerControls.h"
#include "game/TankTilt.h"
#include "model/InputBindings.h"
#include "model/CloakCycle.h"
#include "model/CampaignList.h"
#include "model/CustomLibrary.h"
#include "model/DamageState.h"
#include "model/DepthLookSettings.h"
#include "model/LightControlRules.h"
#include "model/LightEditorSpawns.h"
#include "model/LitClassesWriter.h"
#include "services/DepthLook.h"
#include "services/SpriteLight.h"
#include "model/PointLights.h"
#include "model/GraphicsQuality.h"
#include "model/GridPath.h"
#include "model/Animation.h"
#include "model/BarMeter.h"
#include "model/HoverBook.h"
#include "model/MapCamera.h"
#include "model/VisibilityMap.h"
#include "model/RichText.h"
#include "model/MusicDirector.h"
#include "model/ScriptCamera.h"
#include "model/ScriptPlayer.h"
#include "model/BulletClash.h"
#include "model/AiFeatureSet.h"
#include "model/AiTactic.h"
#include "model/CampWatch.h"
#include "model/AiTactics.h"
#include "model/ConfigCatalog.h"
#include "model/Cooldown.h"
#include "model/Countdown.h"
#include "model/GameEvents.h"
#include "model/GameObject.h"
#include "model/PhysicsObject.h"
#include "model/Scheduler.h"
#include "ports/IObjectVisual.h"
#include "viewmodel/GameObjectState.h"
#include "model/TimerManager.h"
#include "templates/TTimeBudget.h"
#include "model/SimulationClock.h"
#include "model/DropTimer.h"
#include "model/WeightedTable.h"
#include "model/PhaseTracker.h"
#include "model/LobFlight.h"
#include "model/RepairPicker.h"
#include "model/ShotSide.h"
#include "model/InputContextStack.h"
#include "platform/cocos/CocosKeyboardInput.h"
#include "platform/cocos/LegacyProfile.h"
#include "platform/SplashWindow.h"
#include "ports/IAudioOutput.h"
#include "ports/IStorage.h"
#include "services/ProfileSerializer.h"
#include "model/EditorLayout.h"
#include "model/EditorPalette.h"
#include "model/GroundMap.h"
#include "model/LevelLegend.h"
#include "services/ConfigRefs.h"
#include "services/LevelLegendManager.h"
#include "model/JsonValue.h"
#include "model/MathTypes.h"
#include "model/Random.h"
#include "model/NodeNavigator.h"
#include "model/TurnState.h"
#include "model/ArcTurn.h"
#include "model/ChargeState.h"
#include "model/UpgradeTree.h"
#include "model/AchievementBook.h"
#include "model/DeathPenalty.h"
#include "model/DifficultyBook.h"
#include "model/DropRoller.h"
#include "model/RefCounted.h"
#include "platform/AllocationCounter.h"
#include "model/ResourceStatus.h"
#include "model/ResourceTable.h"
#include "model/ScreenLayout.h"
#include "model/WidgetLayout.h"
#include "model/TextSize.h"
#include "model/CellGrid.h"
#include "model/WorkQueue.h"
#include "scenes/WidgetEditorScene.h"
#include "scenes/MenuScene.h"
#include "scenes/SettingsScene.h"
#include "services/ResourceHolder.h"
#include "services/ResourceLoadJob.h"
#include "services/AudioManager.h"
#include "services/DisplaySettings.h"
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
void AddResourceTests(TestSuite& InSuite)
{
	InSuite.Add("Resources: the shared atlases have every frame the configs and the HUD name", [](TestContext& InContext)
		{
						const ResourceManifest Manifest;
						InContext.Expect(!Manifest.GetGlobalAtlases().IsEmpty(), "there are shared atlases");
						for (const auto& CurrentAtlas : Manifest.GetGlobalAtlases())
						{
							InContext.Expect(GameContext::Get<ResourceManager>().IsAtlasLoaded(CurrentAtlas), CurrentAtlas + " is loaded at start");
						}

						ExpectFrames(InContext, FramesOf(PlayerTankPath()), PlayerTankPath());
						ExpectFrames(InContext, FramesOf(PathOf(ids::configs::Bullet, model::ResourceKind::Config)), "bullet config");
						ExpectFrames(InContext, FramesOf("configs/objects/movables/projectiles/bullet_mg.json"), "configs/objects/movables/projectiles/bullet_mg.json");
						const auto CurrentWeapons = TankLoader::ReadWeapons(GameContext::Get<ConfigReader>().GetConfig(PlayerTankPath()), PathOf(ids::configs::Bullet, model::ResourceKind::Config));
						for (const auto& Weapon : CurrentWeapons)
						{
							ExpectFrames(InContext, { std::string(Weapon.Icon.View()) }, "weapon " + std::string(Weapon.Id.View()));
							InContext.Expect(GameContext::Get<ConfigReader>().HasConfig(Weapon.BulletConfig.View()), "weapon " + std::string(Weapon.Id.View()) + ": its bullet config exists");
						}
						for (const auto& CurrentBonus : { "configs/objects/pickups/bonus_ammo.json", "configs/objects/pickups/bonus_repair.json", "configs/objects/pickups/bonus_rapid_fire.json", "configs/objects/pickups/bonus_shield.json" })
						{
							ExpectFrames(InContext, FramesOf(CurrentBonus), CurrentBonus);
						}
						ExpectFrames(InContext, { "boom1", "boom2", "boom3", "boom4", "boom5", "spawn_marker", "icon_shoot" }, "effects");

						const std::string EffectsPath = PathOf(ids::configs::Effects, model::ResourceKind::Config);
						const model::IConfigNode& Effects = GameContext::Get<ConfigReader>().GetConfig(EffectsPath);
						InContext.Expect(!Effects.GetKeys().IsEmpty(), "effects.json has effects");
						for (const std::string& EffectId : Effects.GetKeys())
						{
							const model::IConfigNode& Definition = *Effects.FindChild(EffectId);
							const std::string Pattern = Definition.GetValueOr("frames", "");
							for (int Index = 1; Index <= Definition.GetValueOr("count", 0); ++Index)
							{
								ExpectFrames(InContext, { cocos2d::StringUtils::format(Pattern.c_str(), Index) }, "effect " + EffectId);
							}
						}
						for (const auto& [CurrentConfig, Key] : TArray<std::pair<std::string, std::string>>{ { PlayerTankPath(), "hit_effect" },
							{ "configs/objects/spawnables/walls/brick.json", "hit_effect" },{ "configs/objects/spawnables/walls/stone.json", "hit_effect" },{ "configs/objects/spawnables/walls/wood.json", "hit_effect" },
							{ "configs/objects/movables/projectiles/bullet.json", "edge_effect" },{ "configs/objects/movables/projectiles/bullet.json", "fade_effect" },
							{ "configs/objects/pickups/bonus_ammo.json", "pickup_effect" } })
						{
							const std::string EffectId = DataConverter::GetString(GameContext::Get<ObjectsFactory>().ReadValues(CurrentConfig), Key, "");
							InContext.Expect(Effects.Has(EffectId), CurrentConfig + ": its " + Key + " '" + EffectId + "' is in effects.json");
						}

						const model::IConfigNode& CurrentBuffs = GameContext::Get<ConfigReader>().GetConfig("configs/balance/buffs.json");
						const model::IConfigNode* const BuffEntries = CurrentBuffs.FindChild("buffs");
						for (std::size_t Index = 0; BuffEntries && Index < BuffEntries->GetItemCount(); ++Index)
						{
							const std::string CurrentId = BuffEntries->GetItem(Index)->GetString("id");
							ExpectFrames(InContext, { std::string(GameContext::Get<BuffCatalog>().Find(CurrentId)->Icon.View()) }, "buff " + CurrentId);
						} });

	InSuite.Add("Resources: every enemy and tileset atlas has the frames its configs name", [](TestContext& InContext)
		{
						const ResourceManifest Manifest;
						for (const auto& Enemy : GameContext::Get<EnemyCatalog>().GetAll())
						{
							InContext.Expect(!Enemy.Atlas.IsEmpty(), std::string(Enemy.Id.View()) + ": names its atlas");
							ResourceHolder CurrentAtlas({ std::string(Enemy.Atlas.View()) });
							ExpectFrames(InContext, FramesOf(std::string(Enemy.ConfigId.View())), std::string(Enemy.Id.View()));
						}

						const TArray<std::string> CurrentTilesets = Manifest.GetTilesetAtlases();
						InContext.Expect(CurrentTilesets.Size() >= 2, "there are several tilesets");
						for (const auto& CurrentName : { "field", "desert" })
						{
							const std::string CurrentTileset = Manifest.GetTilesetAtlas(CurrentName);
							ResourceHolder CurrentAtlas({ CurrentTileset });
							InContext.Expect(GameContext::Get<ResourceManager>().IsAtlasLoaded(CurrentTileset), CurrentTileset + " loads");

							TArray<std::string> CurrentFrames = { "ground_1", "ground_2", "ground_3", "ground_4" };
							for (const model::GroundEntry& Floor : GameContext::Get<LevelLegendManager>().Get().GetGroundEntries())
							{
								CurrentFrames.PushBack(Floor.Frame + "_1");
								CurrentFrames.PushBack(Floor.Frame + "_2");
							}
							for (const auto& CurrentWall : { "configs/objects/spawnables/walls/brick.json", "configs/objects/spawnables/walls/stone.json", "configs/objects/spawnables/walls/wood.json" })
							{
								const auto WallFrames = FramesOf(CurrentWall);
								CurrentFrames.Insert(CurrentFrames.end(), WallFrames.begin(), WallFrames.end());
							}
							for (auto& CurrentFrame : CurrentFrames)
							{
								CurrentFrame = ResourceManifest::GetTilesetFrame(CurrentName, CurrentFrame);
							}
							ExpectFrames(InContext, CurrentFrames, CurrentTileset);
						} });

	InSuite.Add("Resources: two tilesets loaded together keep their own frames", [](TestContext& InContext)
		{
						const ResourceManifest Manifest;
						{
							ResourceHolder Field({ Manifest.GetTilesetAtlas("field") });
							{
								ResourceHolder Desert({ Manifest.GetTilesetAtlas("desert") });
							}
							InContext.Expect(HasFrame(ResourceManifest::GetTilesetFrame("field", "wall_brick")), "unloading desert keeps the field frames");
						}
						InContext.Expect(!HasFrame(ResourceManifest::GetTilesetFrame("field", "wall_brick")), "field is unloaded at the end"); });

	InSuite.Add("Resources: a level loads only its tileset and the enemies its waves can send", [](TestContext& InContext)
		{
						const ResourceManifest Manifest;
						LevelData First;
						LevelData Last;
						InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(0), First), "level 1 loads");
						InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(5), Last), "level 6 loads");

						const auto FirstAtlases = Manifest.GetLevelAtlases(First);
						InContext.Expect(Contains(FirstAtlases, Manifest.GetTilesetAtlas(First.Tileset)), "level 1: its tileset");
						InContext.Expect(Contains(FirstAtlases, GameContext::Get<EnemyCatalog>().Find("Basic")->Atlas.View()), "level 1: its enemy");
						InContext.ExpectEqual(FirstAtlases.Size(), size_t(2), "level 1: the tileset and one enemy, nothing else");

						const auto LastAtlases = Manifest.GetLevelAtlases(Last);
						InContext.Expect(Contains(LastAtlases, GameContext::Get<EnemyCatalog>().Find("Boss")->Atlas.View()), "level 6: the boss");
						InContext.Expect(!Contains(LastAtlases, GameContext::Get<EnemyCatalog>().Find("Basic")->Atlas.View()), "level 6: no excluded enemy");
						InContext.Expect(Manifest.GetTilesetAtlas(First.Tileset) != Manifest.GetTilesetAtlas(Last.Tileset), "levels 1 and 6 look different");
						InContext.Expect(!Manifest.GetTilesetAtlas("").empty(), "a level without a tileset gets the default one"); });

	InSuite.Add("Resources: the UI fonts ship with their licences", [](TestContext& InContext)
		{
						auto Files = cocos2d::FileUtils::getInstance();
						for (const auto& File : { PathOf(ids::fonts::Decorative, model::ResourceKind::Font), PathOf(ids::fonts::Plain, model::ResourceKind::Font), std::string("fonts/OFL-PressStart2P.txt"), std::string("fonts/OFL-PTSans.txt") })
						{
							InContext.Expect(Files->isFileExist(File), std::string(File) + " exists");
						} });

	InSuite.Add("Data: every language has every string of the English one", [](TestContext& InContext)
		{
						const StringsManager& Strings = GameContext::Get<StringsManager>();
						InContext.Expect(Strings.GetLanguages().Size() >= 2 && Strings.FindLanguage(Strings.GetDefaultLanguageId().View()), "the language list is loaded");
						for (const LanguageDef& Language : Strings.GetLanguages())
						{
							const std::string Code(Language.Id.View());
							InContext.Expect(Strings.FindMissingKeys(Language.Id.View()).IsEmpty(), Code + ": has every key of the default language");
							InContext.Expect(!Strings.GetAllTexts(Language.Id.View()).IsEmpty() && !Language.Name.empty(), Code + ": has texts and a name");
						} });

	InSuite.Add("Data: the language list drives the option cycle and an unknown language falls back", [](TestContext& InContext)
		{
						StringsManager& Strings = GameContext::Get<StringsManager>();
						const std::string Saved(Strings.GetLanguageId().View());
						std::string Id(Strings.GetDefaultLanguageId().View());
						for (size_t Count = 0; Count < Strings.GetLanguages().Size(); ++Count)
						{
							const std::string Next = Strings.GetNextLanguageId(Id);
							InContext.Expect(Next != Id && Strings.FindLanguage(Next), "the next language is another listed one");
							Id = Next;
						}
						InContext.Expect(Id == Strings.GetDefaultLanguageId().View(), "the cycle returns to the start");
						Strings.SetLanguage("no_such_language");
						InContext.Expect(Strings.GetLanguageId() == Strings.GetDefaultLanguageId(), "an unknown language selects the default");
						Strings.SetLanguage(Saved); });

	InSuite.Add("Data: the fonts of every language draw its texts", [](TestContext& InContext)
		{
						const StringsManager& Strings = GameContext::Get<StringsManager>();
						for (const LanguageDef& Language : Strings.GetLanguages())
						{
							for (const model::ResourceId Font : { ids::fonts::Decorative, ids::fonts::Plain })
							{
								InContext.Expect(GlyphCoverage::FindMissing(Language.Id.View(), Font.GetName()).IsEmpty(), std::string(Language.Id.View()) + ": no missing glyphs in " + std::string(Font.GetName()));
							}
						} });

	InSuite.Add("Resources: an atlas stays loaded while any scope needs it", [](TestContext& InContext)
		{
						const std::string CurrentAtlas = GameContext::Get<ResourceManifest>().GetTilesetAtlas("desert");
						const std::string CurrentFrame = ResourceManifest::GetTilesetFrame("desert", "ground_1");
						InContext.Expect(!GameContext::Get<ResourceManager>().IsAtlasLoaded(CurrentAtlas), "not loaded before");
						{
							ResourceHolder Outer({ CurrentAtlas });
							{
								ResourceHolder Inner({ CurrentAtlas });
								InContext.Expect(HasFrame(CurrentFrame), "loaded by two scopes");
							}
							InContext.Expect(GameContext::Get<ResourceManager>().IsAtlasLoaded(CurrentAtlas) && HasFrame(CurrentFrame), "still loaded by the other scope");
						}
						InContext.Expect(!GameContext::Get<ResourceManager>().IsAtlasLoaded(CurrentAtlas), "unloaded after the last scope");
						InContext.Expect(!HasFrame(CurrentFrame), "its frames are gone"); });
}
} // namespace game::tests
