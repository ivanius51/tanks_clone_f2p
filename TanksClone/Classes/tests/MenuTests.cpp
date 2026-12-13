#include "tests/MenuTests.h"
#include "templates/TFunction.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include <string>
#include <string_view>

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ObjectCast.h"
#include "services/ArtStyle.h"
#include "services/InputManager.h"
#include "services/UiStyle.h"
#include "ports/IInputSource.h"
#include "game/level/LevelLoader.h"
#include "game/objects/Vehicle.h"
#include "game/ObjectsFactory.h"
#include "model/editor/CustomLibrary.h"
#include "model/base/MathTypes.h"
#include "scenes/EditorScene.h"
#include "game/ResourceManifest.h"
#include "scenes/GameScene.h"
#include "scenes/MenuScene.h"
#include "scenes/SettingsScene.h"
#include "scenes/UpgradesScene.h"
#include "services/ResourceManager.h"
#include "services/AudioManager.h"
#include "platform/DisplaySettings.h"
#include "services/ProfileManager.h"
#include "services/StringsManager.h"
#include "services/UpgradeManager.h"
#include "ui/CocosConvert.h"
#include "ui/Hud.h"
#include "ui/ScreenFit.h"
#include "ui/Widgets.h"
#include "view/cocos/CocosObjectVisual.h"
#include "templates/TContainers.h"
#include "model/progression/DifficultyBook.h"
#include "ports/IStorage.h"
#include "model/editor/EditorDocument.h"
#include "ports/IAudioOutput.h"

namespace game
{
namespace tests
{

	namespace
	{
		struct SoundLoadState
		{
			bool bAnswered{ false };
			SoundHandle Handle;
		};
		SoundLoadState GSoundLoad;

		struct MenuJoinSource final : ports::IInputSource
		{
			ButtonHandler Handler;
			void SetButtonHandler(const ButtonHandler& InHandler) override { Handler = InHandler; }
		};

		void PressMenuJoinButton(MenuJoinSource& InSource, const model::InputButton& InButton)
		{
			model::ButtonEvent Event;
			Event.Button = InButton;
			Event.bPressed = true;
			InSource.Handler(Event);
			Event.bPressed = false;
			InSource.Handler(Event);
		}

		FVehicleHandle FindPreview(const char* const InName)
		{
			return GameContext::Get<ObjectsFactory>().FindObjectIf<Vehicle>([InName](Vehicle& InVehicle)
				{ return InVehicle.GetName().View() == InName; });
		}

		cocos2d::Node* FindDescendant(cocos2d::Node* const InRoot, const std::string_view InName)
		{
			if (!InRoot)
			{
				return nullptr;
			}
			if (cocos2d::Node* const Direct = InRoot->getChildByName(std::string(InName)))
			{
				return Direct;
			}
			for (cocos2d::Node* const Child : InRoot->getChildren())
			{
				if (cocos2d::Node* const Found = FindDescendant(Child, InName))
				{
					return Found;
				}
			}
			return nullptr;
		}

		typedef std::chrono::steady_clock Clock;

		// How long (real time) a step may wait for the screen it expects.
		constexpr float TimeoutSeconds{ 15.0f };
		constexpr int MaxFpsPresses{ 12 };
		// The frame rate is counted over real time, after the new screen has settled.
		constexpr float WarmUpSeconds{ 0.7f };
		constexpr float MeasureSeconds{ 2.0f };
		constexpr float CapTolerance{ 0.15f };
		// Above 60 the screen path may still limit the rate (a laptop's GPU copying frames to the display),
		// so a high limit only has to beat the menu's 60 clearly and switch vertical sync off.
		constexpr float FastRateMinimum{ MenuFps + 6.0f };
		constexpr float WindowSizeTolerance{ 2.0f };

		float SecondsSince(const Clock::time_point& InStart)
		{
			return std::chrono::duration<float>(Clock::now() - InStart).count();
		}

		struct Step
		{
			std::string Name;
			TFunction<void(TestContext&), UiCallbackInlineSize> Run;
			TFunction<bool()> IsDone;
		};

		struct MenuRun
		{
			TArray<Step> Steps;
			TArray<TestResult> Results;
			TFunction<void(const TArray<TestResult>&)> OnDone;
			cocos2d::EventListenerCustom* Listener{ nullptr };
			size_t Index{ 0 };
			bool bActing{ true };
			Clock::time_point StepStart;
			std::string Detail; // what the last check saw, shown when a step times out
			TUniquePtr<TestContext> Context;
		};

		struct PreviewSnapshot
		{
			model::Vec2f ModelPosition;
			cocos2d::Vec2 VisualPosition;
			cocos2d::Vec2 StagePosition;
		};

		MenuRun GRun;

		std::string Text(const std::string& InId)
		{
			return GameContext::Get<StringsManager>().GetString(InId);
		}

		template <typename T>
		T* RunningScene()
		{
			auto Running{ view::cocos::SceneCast<T>(cocos2d::Director::getInstance()->getRunningScene()) };
			return Running && Running->isRunning() ? Running : nullptr;
		}

		view::cocos::widgets::Button* FindButton(cocos2d::Node* const InRoot, std::string_view InPrefix)
		{
			if (!InRoot || !InRoot->isVisible())
			{
				return nullptr;
			}
			auto CurrentButton{ view::cocos::widgets::Button::FromNode(InRoot) };
			if (CurrentButton && CurrentButton->GetText().compare(0, InPrefix.size(), InPrefix) == 0)
			{
				return CurrentButton;
			}
			for (cocos2d::Node* Child : InRoot->getChildren())
			{
				if (auto Found = FindButton(Child, InPrefix))
				{
					return Found;
				}
			}
			return nullptr;
		}

		view::cocos::widgets::Button* FindButton(std::string_view InPrefix)
		{
			return FindButton(cocos2d::Director::getInstance()->getRunningScene(), InPrefix);
		}

		view::cocos::LayoutWidget* FindClickable(cocos2d::Node* const InRoot, std::string_view InPrefix)
		{
			if (!InRoot || !InRoot->isVisible())
			{
				return nullptr;
			}
			auto* const Widget = dynamic_cast<view::cocos::LayoutWidget*>(InRoot);
			if (Widget && Widget->HasClickHandler() && Widget->GetText("text") == InPrefix)
			{
				return Widget;
			}
			for (cocos2d::Node* Child : InRoot->getChildren())
			{
				if (auto Found = FindClickable(Child, InPrefix))
				{
					return Found;
				}
			}
			return nullptr;
		}

		// Finds a button; a setting on another tab is looked for by opening the tabs one by one.
		auto FindSettingOrButton(const std::string& InId)
		{
			auto Found{ FindButton(Text(InId)) };
			if (Found || InId.rfind("SETTINGS_", 0) != 0)
			{
				return Found;
			}
			for (const char* const Tab : { "SETTINGS_SECTION_GENERAL", "SETTINGS_SECTION_AUDIO", "SETTINGS_SECTION_DISPLAY", "SETTINGS_SECTION_GRAPHICS" })
			{
				if (auto TabButton = FindButton(Text(Tab)))
				{
					TabButton->Activate();
					Found = FindButton(Text(InId));
				}
				if (Found)
				{
					break;
				}
			}
			return Found;
		}

		// Presses the button whose caption starts with the string InId; a missing button is a failure.
		void Press(TestContext& InContext, const std::string& InId)
		{
			auto CurrentButton{ FindSettingOrButton(InId) };
			auto* const Clickable = CurrentButton ? nullptr : FindClickable(cocos2d::Director::getInstance()->getRunningScene(), Text(InId));
			InContext.Expect(CurrentButton != nullptr || Clickable != nullptr, "button '" + Text(InId) + "' is on the screen");
			if (CurrentButton)
			{
				CurrentButton->Activate();
			}
			else if (Clickable)
			{
				Clickable->Click();
			}
		}

		void PressKey(const cocos2d::EventKeyboard::KeyCode InKey)
		{
			cocos2d::EventKeyboard Pressed(InKey, true);
			cocos2d::Director::getInstance()->getEventDispatcher()->dispatchEvent(&Pressed);
			cocos2d::EventKeyboard Released(InKey, false);
			cocos2d::Director::getInstance()->getEventDispatcher()->dispatchEvent(&Released);
		}

		bool HasButton(const std::string& InId)
		{
			return FindButton(Text(InId)) != nullptr;
		}

		void CollectButtonRects(cocos2d::Node* const InRoot, TArray<model::RectF>& OutRects)
		{
			if (!InRoot || !InRoot->isVisible())
			{
				return;
			}
			const auto* const Widget = dynamic_cast<const view::cocos::LayoutWidget*>(InRoot);
			const cocos2d::Node* const CurrentButton = Widget && Widget->HasClickHandler() ? static_cast<const cocos2d::Node*>(Widget) : static_cast<const cocos2d::Node*>(view::cocos::widgets::Button::FromNode(InRoot));
			if (CurrentButton)
			{
				const cocos2d::Size Size{ CurrentButton->getContentSize() };
				const cocos2d::Vec2 Corner{ CurrentButton->convertToWorldSpace(cocos2d::Vec2(-Size.width / 2, -Size.height / 2)) };
				const cocos2d::Vec2 Opposite{ CurrentButton->convertToWorldSpace(cocos2d::Vec2(Size.width / 2, Size.height / 2)) };
				OutRects.EmplaceBack(Corner.x, Corner.y, Opposite.x - Corner.x, Opposite.y - Corner.y);
				if (Widget)
				{
					return;
				}
			}
			for (cocos2d::Node* Child : InRoot->getChildren())
			{
				CollectButtonRects(Child, OutRects);
			}
		}

		// Every button of the running scene is on the screen and none covers another.
		void ExpectButtonsApart(TestContext& InContext)
		{
			TArray<model::RectF> Rects;
			CollectButtonRects(cocos2d::Director::getInstance()->getRunningScene(), Rects);
			const auto Director{ cocos2d::Director::getInstance() };
			const cocos2d::Vec2 Origin{ Director->getVisibleOrigin() };
			const cocos2d::Size Visible{ Director->getVisibleSize() };
			const model::RectF Screen(Origin.x - 0.5f, Origin.y - 0.5f, Visible.width + 1.0f, Visible.height + 1.0f);
			InContext.Expect(!Rects.IsEmpty(), "the scene has buttons");
			for (std::size_t First = 0; First < Rects.Size(); ++First)
			{
				const model::RectF& Rect{ Rects[First] };
				InContext.Expect(Screen.Contains(Rect.Origin) && Screen.Contains(Rect.Origin + Rect.Size), "button " + std::to_string(First) + " is on the screen ("
																											   + std::to_string(static_cast<int>(Rect.GetMinX())) + "," + std::to_string(static_cast<int>(Rect.GetMinY())) + " - "
																											   + std::to_string(static_cast<int>(Rect.GetMaxX())) + "," + std::to_string(static_cast<int>(Rect.GetMaxY())) + " in "
																											   + std::to_string(static_cast<int>(Screen.GetMaxX())) + "x" + std::to_string(static_cast<int>(Screen.GetMaxY())) + ")");
				for (std::size_t Second = First + 1; Second < Rects.Size(); ++Second)
				{
					InContext.Expect(!Rect.Intersects(Rects[Second]), "buttons " + std::to_string(First) + " and " + std::to_string(Second) + " do not overlap (" + std::to_string(static_cast<int>(Rect.GetMinX())) + "," + std::to_string(static_cast<int>(Rect.GetMinY())) + " " + std::to_string(static_cast<int>(Rect.Size.X)) + "x" + std::to_string(static_cast<int>(Rect.Size.Y)) + " and " + std::to_string(static_cast<int>(Rects[Second].GetMinX())) + "," + std::to_string(static_cast<int>(Rects[Second].GetMinY())) + " " + std::to_string(static_cast<int>(Rects[Second].Size.X)) + "x" + std::to_string(static_cast<int>(Rects[Second].Size.Y)) + ")");
				}
			}
		}

		cocos2d::Label* FindLabelWithText(cocos2d::Node* const InRoot, const std::string& InText)
		{
			if (!InRoot)
			{
				return nullptr;
			}
			if (auto* const CurrentLabel = dynamic_cast<cocos2d::Label*>(InRoot); CurrentLabel && CurrentLabel->getString() == InText)
			{
				return CurrentLabel;
			}
			for (cocos2d::Node* Child : InRoot->getChildren())
			{
				if (auto* const Found = FindLabelWithText(Child, InText))
				{
					return Found;
				}
			}
			return nullptr;
		}

		// The title is fully above the first button (it overlapped it after a text size or language change).
		void ExpectTitleAboveButtons(TestContext& InContext, const std::string& InTitle)
		{
			cocos2d::Label* const TitleLabel = FindLabelWithText(cocos2d::Director::getInstance()->getRunningScene(), InTitle);
			InContext.Expect(TitleLabel != nullptr, "the title '" + InTitle + "' is on the screen");
			TArray<model::RectF> Rects;
			CollectButtonRects(cocos2d::Director::getInstance()->getRunningScene(), Rects);
			if (!TitleLabel || Rects.IsEmpty())
			{
				return;
			}
			const cocos2d::Size Size{ TitleLabel->getContentSize() * TitleLabel->getScale() };
			const cocos2d::Vec2 Bottom{ TitleLabel->getParent()->convertToWorldSpace(TitleLabel->getPosition() - cocos2d::Vec2(0, Size.height / 2)) };
			float HighestTop{ Rects.Front().GetMaxY() };
			for (const model::RectF& Rect : Rects)
			{
				HighestTop = std::max(HighestTop, Rect.GetMaxY());
			}
			InContext.Expect(Bottom.y >= HighestTop - 0.5f, "the title bottom " + std::to_string(static_cast<int>(Bottom.y)) + " is above the first button top " + std::to_string(static_cast<int>(HighestTop)));
		}

		view::cocos::EditorScene* Editor()
		{
			return RunningScene<view::cocos::EditorScene>();
		}

		// The editor shows tab InTab with all of its entries, and its first entry is selected.
		bool EditorShowsTab(const std::size_t InTab)
		{
			const auto CurrentEditor{ Editor() };
			if (!CurrentEditor || CurrentEditor->GetActiveTab() != InTab)
			{
				return false;
			}
			const TArray<std::size_t> Entries{ CurrentEditor->GetPalette().GetEntriesOfTab(InTab) };
			return !Entries.IsEmpty() && CurrentEditor->GetVisibleItemCount() == Entries.Size()
				   && CurrentEditor->GetSelectedTile() == CurrentEditor->GetPalette().GetEntries()[Entries.Front()].Tile;
		}

		PlayerProfile& Profile()
		{
			return GameContext::Get<ProfileManager>().GetOwner();
		}

		DeviceSettings& Settings()
		{
			return GameContext::Get<ProfileManager>().GetSettings();
		}

		void Add(const std::string& InName, const TFunction<void(TestContext&), UiCallbackInlineSize>& InAction, const TFunction<bool()>& InIsDone)
		{
			GRun.Steps.PushBack({ InName, InAction, InIsDone });
		}

		void AddLanguageStep(const std::string& InExpected)
		{
			Add("Settings: language switches to " + InExpected, [](TestContext& InContext)
				{ Press(InContext, "SETTINGS_LANGUAGE"); }, [InExpected]()
				{
				if (Settings().CurrentLanguage != InExpected || !RunningScene<view::cocos::SettingsScene>() || !HasButton("SETTINGS_LANGUAGE"))
				{
					return false;
				}
				ExpectTitleAboveButtons(*GRun.Context, Text("SETTINGS_TITLE"));
				return true; });
		}

		// Counts the frames drawn in MeasureSeconds of real time, after WarmUpSeconds, and checks the rate.
		// Called once per frame while the step waits.
		struct FrameMeter
		{
			Clock::time_point Start;
			bool bCounting{ false };
			int Frames{ 0 };
		};

		// The most frames the screen path gives at all (unlimited, vertical sync off), measured by the first step.
		// A remote session or a virtual screen can hold it below 60; the limits are then checked against it.
		float GCapacity{ 0.0f };

		// Counts frames until done; then checks the rate is at most InLimit (+ tolerance) and at least
		// InWanted, lowered to what the screen path can give.
		bool MeasureRate(FrameMeter& InMeter, const float InWanted, const float InLimit, const std::string& InWhat)
		{
			if (!InMeter.bCounting)
			{
				if (SecondsSince(GRun.StepStart) >= WarmUpSeconds)
				{
					InMeter.bCounting = true;
					InMeter.Start = Clock::now();
					InMeter.Frames = 0;
				}
				return false;
			}

			++InMeter.Frames;
			const float CurrentElapsed{ SecondsSince(InMeter.Start) };
			if (CurrentElapsed < MeasureSeconds)
			{
				return false;
			}
			const float Rate{ InMeter.Frames / CurrentElapsed };
			GRun.Context->Note(InWhat + ": " + std::to_string(static_cast<int>(Rate + 0.5f)) + " FPS, vertical sync interval "
							   + std::to_string(GetVerticalSyncInterval()));
			if (GCapacity <= 0.0f)
			{
				GCapacity = Rate;
				if (Rate < InWanted)
				{
					GRun.Context->Note("the screen path gives only " + std::to_string(static_cast<int>(Rate + 0.5f))
									   + " FPS here (a remote session or a virtual screen?): the limits are checked against that");
				}
				return true;
			}

			const float Minimum{ std::min(InWanted, GCapacity) * (1 - CapTolerance) };
			const float Maximum{ InLimit > 0.0f ? InLimit * (1 + CapTolerance) : 1.0e9f };
			GRun.Context->Expect(Rate >= Minimum && Rate <= Maximum,
				InWhat + " between " + std::to_string(static_cast<int>(Minimum)) + " and " + std::to_string(static_cast<int>(std::min(Maximum, 99999.0f))) + " FPS");
			return true;
		}

		LevelData QuietLevel()
		{
			LevelData CurrentLevel{ LevelLoader::CreateEmpty() };
			CurrentLevel.Rows[GridRows - 1][GridColumns / 2] = tiles::PlayerSpawn;
			CurrentLevel.Rows[0][0] = tiles::EnemySpawn;
			CurrentLevel.TotalEnemies = 1;
			CurrentLevel.MaxAlive = 1;
			return CurrentLevel;
		}

		void AddLevelRateStep(const int InLimit, const float InWanted, const std::string& InName)
		{
			auto Meter{ std::make_shared<FrameMeter>() };
			Add(InName, [InLimit, Meter](TestContext&)
				{
			*Meter = FrameMeter();
			Settings().FpsLimit = InLimit;
			cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(QuietLevel(), false)); }, [Meter, InLimit, InWanted]()
				{
			if (!RunningScene<view::cocos::GameScene>() || !MeasureRate(*Meter, InWanted, static_cast<float>(InLimit), "a level"))
			{
				return false;
			}
			const int Vsync{ GetVerticalSyncInterval() };
			if (Vsync >= 0)
			{
				const bool bWanted{ Settings().bVerticalSync };
				GRun.Context->Expect((Vsync != 0) == bWanted, std::string("vertical sync is ") + (bWanted ? "on" : "off") + " as set");
			}
			return true; });
		}

		void AddMapScaleSceneStep(const int InPercent, const float InExpectedScale)
		{
			Add("Map scale: a level at " + std::to_string(InPercent) + "% is scaled and kept inside the window", [InPercent](TestContext&)
				{
			Settings().MapScale = InPercent;
			cocos2d::Director::getInstance()->replaceScene(view::cocos::GameScene::CreateForTest(QuietLevel(), false)); }, [InExpectedScale]()
				{
			const auto Game{ RunningScene<view::cocos::GameScene>() };
			if (!Game)
			{
				return false;
			}
			const cocos2d::Vec2 Offset{ Game->GetMapOffset() };
			const float MapWidth{ GridColumns * TileSize * Game->GetMapScale() };
			const float MapHeight{ GridRows * TileSize * Game->GetMapScale() };
			const bool bCovers{ MapWidth <= GridColumns * TileSize + 0.01f || (Offset.x <= 0.01f && Offset.x + MapWidth >= GridColumns * TileSize - 0.01f) };
			const bool bCoversHeight{ MapHeight <= GridRows * TileSize + 0.01f || (Offset.y <= 0.01f && Offset.y + MapHeight >= GridRows * TileSize - 0.01f) };
			return std::fabs(Game->GetMapScale() - InExpectedScale) < 0.001f && bCovers && bCoversHeight; });
		}

		void AddFrameRateSteps()
		{
			AddLevelRateStep(0, FastRateMinimum, "Frame rate: an unlimited level runs as fast as the screen path allows, vertical sync off");
			AddLevelRateStep(30, 30.0f, "Frame rate: a level keeps the 30 FPS limit");
			AddLevelRateStep(120, FastRateMinimum, "Frame rate: a level with the 120 FPS limit runs faster than the menu's 60, vertical sync off");

			auto Meter{ std::make_shared<FrameMeter>() };
			Add("Frame rate: the menu runs at 60 whatever the limit", [Meter](TestContext&)
				{
			*Meter = FrameMeter();
			cocos2d::Director::getInstance()->replaceScene(view::cocos::MenuScene::CreateScene()); }, [Meter]()
				{ return RunningScene<view::cocos::MenuScene>() && MeasureRate(*Meter, static_cast<float>(MenuFps), static_cast<float>(MenuFps), "the menu"); });
		}

		bool WindowIs(const PixelSize& InSize)
		{
			const cocos2d::Size CurrentFrame{ cocos2d::Director::getInstance()->getOpenGLView()->getFrameSize() };
			const PixelSize Client{ GetWindowClientSize() };
			GRun.Detail = "game frame " + std::to_string(static_cast<int>(CurrentFrame.width)) + "x" + std::to_string(static_cast<int>(CurrentFrame.height))
						  + ", window " + std::to_string(Client.Width) + "x" + std::to_string(Client.Height)
						  + ", expected " + std::to_string(InSize.Width) + "x" + std::to_string(InSize.Height);
			return std::fabs(CurrentFrame.width - InSize.Width) <= WindowSizeTolerance && std::fabs(CurrentFrame.height - InSize.Height) <= WindowSizeTolerance;
		}

		void AddMapScaleStep(const int InScale)
		{
			Add("Settings: the map scale " + std::to_string(InScale) + "% is kept and the window stays as it is", [](TestContext& InContext)
				{ Press(InContext, "SETTINGS_MAP_SCALE"); }, [InScale]()
				{ return Settings().MapScale == InScale && WindowIs(GetExpectedWindowedSize()) && HasButton("SETTINGS_MAP_SCALE"); });
		}

		void AddDisplaySettingsSteps()
		{
			Add("Settings: the effects volume goes down in steps and wraps round", [](TestContext& InContext)
				{
			const int Step{ 5 };
			Press(InContext, "SETTINGS_EFFECTS_VOLUME");
			InContext.ExpectEqual(Settings().EffectsVolume, 100 - Step, "one press");
			InContext.ExpectNear(GameContext::Get<AudioManager>().GetVolume(), (100 - Step) / 100.0f, 0.001f, "the volume is applied");
			auto Volume{ FindButton(Text("SETTINGS_EFFECTS_VOLUME") + ": " + std::to_string(Settings().EffectsVolume) + "%") };
			InContext.Expect(Volume != nullptr, "the volume button is found");
			if (Volume)
			{
				Volume->Adjust(1);
				Volume->Adjust(1);
				InContext.ExpectEqual(Settings().EffectsVolume, 100, "Right steps up and stops at the top");
				Volume->Adjust(-1);
				InContext.ExpectEqual(Settings().EffectsVolume, 100 - Step, "Left steps down");
			}
			for (int Index = 0; Index < 100 / Step; ++Index)
			{
				Press(InContext, "SETTINGS_EFFECTS_VOLUME");
			} }, []()
				{ return Settings().EffectsVolume == 100 && HasButton("SETTINGS_EFFECTS_VOLUME"); });

			Add("Settings: vertical sync switches on at once", [](TestContext& InContext)
				{
			Press(InContext, "SETTINGS_VSYNC");
			InContext.Expect(Settings().bVerticalSync && IsVerticalSyncEnabled(), "on in the profile and in the game");
			InContext.Expect(GetVerticalSyncInterval() != 0, "the driver reports it on");
			Press(InContext, "SETTINGS_VSYNC"); }, []()
				{ return !Settings().bVerticalSync && GetVerticalSyncInterval() <= 0 && HasButton("SETTINGS_VSYNC"); });

			Add("Settings: borderless fullscreen covers the screen", [](TestContext& InContext)
				{ Press(InContext, "SETTINGS_WINDOW_MODE"); }, []()
				{ return Settings().CurrentWindowMode == EWindowMode::Borderless && WindowIs(GetScreenSize()) && HasButton("SETTINGS_WINDOW_MODE"); });
			Add("Screen: the design area stays centred where the window's aspect differs", [](TestContext& InContext)
				{
			auto Director{ cocos2d::Director::getInstance() };
			cocos2d::Scene* const Running = Director->getRunningScene();
			const cocos2d::Vec2 Offset{ view::cocos::ToCocos(view::cocos::GetScreenLayout().GetDesignOffset()) };
			InContext.Expect(Offset.length() > 1.0f, "the screen's aspect needs an offset");
			InContext.Expect(Running->getPosition().distance(Offset) < 0.5f, "the scene is shifted by it"); }, []()
				{ return true; });
#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
			Add("Settings: borderless window has no frame, fits the screen and is centred on it", [](TestContext& InContext)
				{ Press(InContext, "SETTINGS_WINDOW_MODE"); }, []()
				{ return Settings().CurrentWindowMode == EWindowMode::BorderlessWindow && IsGameWindowFrameless() && WindowIs(GetExpectedWindowedSize())
						 && HasButton("SETTINGS_WINDOW_MODE"); });
#endif
			Add("Settings: back to a window of the chosen size", [](TestContext& InContext)
				{ Press(InContext, "SETTINGS_WINDOW_MODE"); }, []()
				{ return Settings().CurrentWindowMode == EWindowMode::Windowed && WindowIs(GetExpectedWindowedSize()) && HasButton("SETTINGS_WINDOW_MODE"); });
			Add("Settings: the window has the design proportions again, not the screen's", [](TestContext& InContext)
				{
			const PixelSize Window{ GetExpectedWindowedSize() };
			InContext.ExpectNear(static_cast<float>(Window.Width) / Window.Height, DesignWidth / DesignHeight, 0.01f, "windowed aspect"); }, []()
				{ return true; });
			AddMapScaleStep(140);
			AddMapScaleStep(150);
			AddMapScaleStep(200);
			AddMapScaleStep(0);
			AddMapScaleStep(100);

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
			auto Wanted{ std::make_shared<PixelPoint>(PixelPoint{ 0, 0 }) };
			Add("Settings: the window remembers where the player left it", [Wanted](TestContext& InContext)
				{
			GameContext::Get<ProfileManager>().RememberWindowMoves();
			const PixelPoint Start{ GetWindowPosition() };
			MoveWindowTo({ Start.X + 37, Start.Y + 23 });
			*Wanted = GetWindowPosition();
			// What Windows sends when the player lets go of the dragged window.
			auto View{ CheckedCast<cocos2d::GLViewImpl>(cocos2d::Director::getInstance()->getOpenGLView()) };
			SendMessage(View->getWin32Window(), WM_EXITSIZEMOVE, 0, 0);
			InContext.Expect(Settings().WindowPosition.Has(), "the position is in the profile"); }, [Wanted]()
				{
			const auto& Saved{ Settings().WindowPosition };
			GRun.Detail = Saved ? "saved " + std::to_string(Saved.Get().X) + "," + std::to_string(Saved.Get().Y) : "nothing saved";
			return Saved.Has() && Saved.Get().X == Wanted->X && Saved.Get().Y == Wanted->Y; });
			Add("Settings: through borderless and back the window returns to that place", [](TestContext& InContext)
				{
			Press(InContext, "SETTINGS_WINDOW_MODE");
			InContext.Expect(Settings().CurrentWindowMode == EWindowMode::Borderless, "borderless first");
			Press(InContext, "SETTINGS_WINDOW_MODE");
			InContext.Expect(Settings().CurrentWindowMode == EWindowMode::BorderlessWindow, "borderless window second");
			Press(InContext, "SETTINGS_WINDOW_MODE"); }, [Wanted]()
				{
			const PixelPoint Now{ GetWindowPosition() };
			GRun.Detail = "window at " + std::to_string(Now.X) + "," + std::to_string(Now.Y) + ", expected " + std::to_string(Wanted->X) + "," + std::to_string(Wanted->Y);
			return Settings().CurrentWindowMode == EWindowMode::Windowed && Now.X == Wanted->X && Now.Y == Wanted->Y && HasButton("SETTINGS_WINDOW_MODE"); });
#endif

			Add("Settings: the art style cycles pixel art, classic and 3D look", [](TestContext& InContext)
				{
			const int32 Before{ Settings().ArtStyle };
			for (int Step = 0; Step < ArtStyleCount; ++Step)
			{
				Press(InContext, "SETTINGS_ART_STYLE");
				const ArtStyleDef& Style{ GetArtStyleDef(Settings().ArtStyle) };
				InContext.Expect(GameContext::Get<ResourceManager>().IsSmoothPixels() == Style.bSmooth, "smoothing follows the style at once");
				InContext.Expect(GetTextureQuality() == Style.Textures, "the texture set follows the style");
			}
			InContext.ExpectEqual(Settings().ArtStyle, Before, "a full cycle comes back"); }, []()
				{ return HasButton("SETTINGS_ART_STYLE"); });
		}

		float ButtonHeightOf(const std::string& InId)
		{
			auto CurrentButton{ FindSettingOrButton(InId) };
			return CurrentButton ? CurrentButton->getContentSize().height : 0.0f;
		}

		void AddTextSizeStep(const model::ETextSize InExpected, const std::string& InName)
		{
			auto HeightBefore{ std::make_shared<float>(0.0f) };
			Add("Settings: text size " + InName + ", the buttons follow and stay apart", [HeightBefore](TestContext& InContext)
				{
			*HeightBefore = ButtonHeightOf("SETTINGS_SOUND");
			Press(InContext, "SETTINGS_TEXT_SIZE"); }, [InExpected]()
				{
			const float Height{ ButtonHeightOf("SETTINGS_SOUND") };
			const UiStyle& Style{ GameContext::Get<UiStyle>() };
			const float Full{ Style.GetMenu().Settings.ButtonHeight * Style.GetWidgets().TextScales.Get(InExpected) };
			GRun.Detail = "button height " + std::to_string(Height) + ", full size " + std::to_string(Full);
			if (Settings().CurrentTextSize != InExpected || !RunningScene<view::cocos::SettingsScene>()
				|| Height > Full + 0.5f || Height < Full * Style.GetMenu().Settings.MinFitFactor - 0.5f)
			{
				return false;
			}
			ExpectButtonsApart(*GRun.Context);
			ExpectTitleAboveButtons(*GRun.Context, Text("SETTINGS_TITLE"));
			return true; });
		}

		void AddTextSizeSteps()
		{
			AddTextSizeStep(model::ETextSize::Medium, "Medium");
			AddTextSizeStep(model::ETextSize::Large, "Large");
			AddTextSizeStep(model::ETextSize::Small, "Small");
		}

		void DispatchTouch(const cocos2d::Vec2& InWorld, const cocos2d::EventTouch::EventCode InCode)
		{
			static cocos2d::Touch Finger;
			const cocos2d::Vec2 Ui{ cocos2d::Director::getInstance()->convertToUI(InWorld) };
			Finger.setTouchInfo(0, Ui.x, Ui.y);
			cocos2d::EventTouch Event;
			Event.setEventCode(InCode);
			Event.setTouches({ &Finger });
			cocos2d::Director::getInstance()->getEventDispatcher()->dispatchEvent(&Event);
		}

		void TapWorld(const cocos2d::Vec2& InWorld)
		{
			DispatchTouch(InWorld, cocos2d::EventTouch::EventCode::BEGAN);
			DispatchTouch(InWorld, cocos2d::EventTouch::EventCode::ENDED);
		}

		void TapNode(const cocos2d::Node* const InNode)
		{
			if (Editor() && InNode)
			{
				TapWorld(Editor()->GetWorldCentre(InNode));
			}
		}

		void RightClickWorld(const cocos2d::Vec2& InWorld)
		{
			cocos2d::EventMouse Down(cocos2d::EventMouse::MouseEventType::MOUSE_DOWN);
			Down.setMouseButton(cocos2d::EventMouse::MouseButton::BUTTON_RIGHT);
			Down.setCursorPosition(InWorld.x, InWorld.y);
			cocos2d::Director::getInstance()->getEventDispatcher()->dispatchEvent(&Down);
		}

		void ScrollWorld(const cocos2d::Vec2& InWorld, const float InY)
		{
			cocos2d::EventMouse Wheel(cocos2d::EventMouse::MouseEventType::MOUSE_SCROLL);
			Wheel.setScrollData(0.0f, InY);
			Wheel.setCursorPosition(InWorld.x, InWorld.y);
			cocos2d::Director::getInstance()->getEventDispatcher()->dispatchEvent(&Wheel);
		}

		bool IsCellInView(const model::EditorCell& InCell)
		{
			const auto* const CurrentEditor = Editor();
			const model::Vec2f InView{ CurrentEditor->GetViewport().ContentToView(CurrentEditor->GetViewport().CellCenter(InCell, CurrentEditor->GetTileSize())) };
			return model::RectF(model::Vec2f(0.0f, 0.0f), CurrentEditor->GetLayout().MapView.Size).Contains(InView);
		}

		bool FindCellInView(const TFunction<bool(char)>& InTile, model::EditorCell& OutCell)
		{
			const auto* const CurrentEditor = Editor();
			if (!CurrentEditor)
			{
				return false;
			}
			const model::EditorDocument& Document{ CurrentEditor->GetDocument() };
			for (int Row = static_cast<int>(Document.GetRows().Size()) - 1; Row >= 0; --Row)
			{
				for (int Column = 0; Column < Document.GetColumnCount(); ++Column)
				{
					const model::EditorCell Cell{ Row, Column };
					if (InTile(Document.GetTile(Cell)) && IsCellInView(Cell))
					{
						OutCell = Cell;
						return true;
					}
				}
			}
			return false;
		}

		struct EditorFlow
		{
			model::EditorCell First;
			model::EditorCell Second;
			int Count{ 0 };
			std::size_t CustomBefore{ 0 };
			std::size_t CampaignsBefore{ 0 };
			model::Vec2f ScrollBefore;
			std::string SavedId;
		};

		void AddEditorClickSteps()
		{
			auto Flow{ std::make_shared<EditorFlow>() };
			using EditorType = view::cocos::EditorScene;
			const auto Cond = [](const TFunction<bool(const EditorType&)>& InCheck)
			{
				const auto Check = std::make_shared<const TFunction<bool(const EditorType&)>>(InCheck);
				return [Check]()
				{ return Editor() != nullptr && (*Check)(*Editor()); };
			};

			Add("Editor click: a wide screen keeps every dock open", [](TestContext&)
				{ Editor()->SetAutoCollapse(false); }, Cond([](const EditorType& E)
														   { return !E.IsDockCollapsed(0) && !E.IsDockCollapsed(1) && !E.IsDockCollapsed(2); }));

			for (const int Dock : { EditorType::LeftDock, EditorType::RightDock, EditorType::BottomDock })
			{
				Add("Editor click: a dock handle collapses its dock and stays reachable", [Dock](TestContext& InContext)
					{
				InContext.Expect(Editor()->GetDockHandle(Dock) != nullptr, "the handle exists");
				TapNode(Editor()->GetDockHandle(Dock)); }, Cond([Dock](const EditorType& E)
							 { return E.IsDockCollapsed(Dock) && E.AreDockHandlesReachable(); }));
				Add("Editor click: the handle opens the dock again", [Dock](TestContext&)
					{ TapNode(Editor()->GetDockHandle(Dock)); }, Cond([Dock](const EditorType& E)
																	 { return !E.IsDockCollapsed(Dock) && E.AreDockHandlesReachable(); }));
			}

			Add("Editor click: the Library lists the levels", [](TestContext& InContext)
				{ InContext.Expect(Editor()->GetLibraryRow(0) != nullptr, "a level row exists"); }, []()
				{ return true; });
			Add("Editor click: a campaign level opens from the Library", [](TestContext&)
				{ TapNode(Editor()->GetLibraryRow(1)); }, Cond([](const EditorType& E)
															  { return E.HasOpenedLevel() && E.GetOpenedEntry().Source == model::LibrarySource::Campaign; }));
			Add("Editor click: the mouse wheel scrolls a big map", [Flow](TestContext& InContext)
				{
			Editor()->SetZoom(1.0f);
			InContext.Expect(Editor()->GetViewport().CanScrollX() || Editor()->GetViewport().CanScrollY(), "the opened level is bigger than the view");
			Flow->ScrollBefore = Editor()->GetMapScroll();
			ScrollWorld(Editor()->LayoutToWorld(Editor()->GetLayout().MapView.GetCenter()), -3.0f); }, Cond([Flow](const EditorType& E)
						 {
			const model::Vec2f Now{ E.GetMapScroll() };
			return Now.X != Flow->ScrollBefore.X || Now.Y != Flow->ScrollBefore.Y || !(E.GetViewport().CanScrollX() || E.GetViewport().CanScrollY()); }));
			Add("Editor click: the Custom list is one tap away", [](TestContext& InContext)
				{ Press(InContext, "EDITOR_LIB_CUSTOM"); }, Cond([](const EditorType& E)
																{ return E.GetLibraryGroup() == model::CustomLibrary::DefaultCampaignId; }));
			Add("Editor click: New level starts an empty map", [Flow](TestContext& InContext)
				{
			Flow->CustomBefore = Editor()->GetCustomLibrary().GetLevelIds().Size();
			Press(InContext, "EDITOR_LIB_NEW"); }, Cond([](const EditorType& E)
						 { return !E.HasOpenedLevel() && E.GetHistory().GetSize() == 0; }));
			Add("Editor click: Place paints the empty cell that was tapped", [Flow](TestContext& InContext)
				{
			Editor()->SelectTab(0);
			InContext.Expect(FindCellInView([](const char InTile) { return InTile == tiles::Empty; }, Flow->First), "an empty cell is in view");
			TapWorld(Editor()->CellToWorld(Flow->First)); }, Cond([Flow](const EditorType& E)
						 { return E.GetDocument().GetTile(Flow->First) == tiles::Brick; }));
			Add("Editor click: a right click opens the menu with the object commands", [Flow](TestContext&)
				{ RightClickWorld(Editor()->CellToWorld(Flow->First)); }, Cond([](const EditorType& E)
																			  { return E.IsMenuOpen() && E.GetMenuLine(model::EditorMenuAction::Remove) != nullptr; }));
			Add("Editor click: Remove in the menu clears the cell", [Flow](TestContext&)
				{ TapNode(Editor()->GetMenuLine(model::EditorMenuAction::Remove)); }, Cond([Flow](const EditorType& E)
																						  { return E.GetDocument().GetTile(Flow->First) == tiles::Empty; }));
			Add("Editor click: Undo in the History tab brings the wall back", [](TestContext& InContext)
				{ Press(InContext, "EDITOR_UNDO"); }, Cond([Flow](const EditorType& E)
														  { return E.GetDocument().GetTile(Flow->First) == tiles::Brick; }));
			Add("Editor click: Redo removes it again", [](TestContext& InContext)
				{ Press(InContext, "EDITOR_REDO"); }, Cond([Flow](const EditorType& E)
														  { return E.GetDocument().GetTile(Flow->First) == tiles::Empty; }));
			Add("Editor click: a History row jumps back to the wall", [](TestContext& InContext)
				{
			InContext.Expect(Editor()->GetHistoryRow(1) != nullptr, "the row of the wall exists");
			TapNode(Editor()->GetHistoryRow(1)); }, Cond([Flow](const EditorType& E)
						 { return E.GetDocument().GetTile(Flow->First) == tiles::Brick && E.GetHistory().GetStep() == 1; }));
			Add("Editor click: the first History row jumps to the start", [](TestContext&)
				{ TapNode(Editor()->GetHistoryRow(0)); }, Cond([Flow](const EditorType& E)
															  { return E.GetDocument().GetTile(Flow->First) == tiles::Empty && E.GetHistory().GetStep() == 0; }));

			Add("Editor click: a second wall goes on another empty cell", [Flow](TestContext& InContext)
				{
			Editor()->SelectTab(0);
			Flow->Second = model::EditorCell{ Flow->First.Row, Flow->First.Column + 1 };
			InContext.Expect(Editor()->GetDocument().GetTile(Flow->Second) == tiles::Empty && IsCellInView(Flow->Second), "the cell next to the first one is empty and in view");
			TapWorld(Editor()->CellToWorld(Flow->Second)); }, Cond([Flow](const EditorType& E)
						 { return E.GetDocument().GetTile(Flow->Second) == tiles::Brick; }));
			Add("Editor click: a right click opens the tool menu", [Flow](TestContext&)
				{ RightClickWorld(Editor()->CellToWorld(Flow->First)); }, Cond([](const EditorType& E)
																			  { return E.IsMenuOpen() && E.GetMenuLine(model::EditorMenuAction::ToolEraser) != nullptr; }));
			Add("Editor click: the menu switches to the Eraser", [](TestContext&)
				{ TapNode(Editor()->GetMenuLine(model::EditorMenuAction::ToolEraser)); }, Cond([](const EditorType& E)
																							  { return E.GetTool() == model::EditorTool::Eraser; }));
			Add("Editor click: the Eraser removes a tapped object", [Flow](TestContext&)
				{ TapWorld(Editor()->CellToWorld(Flow->Second)); }, Cond([Flow](const EditorType& E)
																		{ return E.GetDocument().GetTile(Flow->Second) == tiles::Empty; }));
			Add("Editor click: Undo gives the wall back", [](TestContext& InContext)
				{ Press(InContext, "EDITOR_UNDO"); }, Cond([Flow](const EditorType& E)
														  { return E.GetDocument().GetTile(Flow->Second) == tiles::Brick; }));

			Add("Editor click: a right click opens the menu again", [Flow](TestContext&)
				{ RightClickWorld(Editor()->CellToWorld(Flow->Second)); }, Cond([](const EditorType& E)
																			   { return E.IsMenuOpen() && E.GetMenuLine(model::EditorMenuAction::ToolSelect) != nullptr; }));
			Add("Editor click: the menu switches to Select", [](TestContext&)
				{ TapNode(Editor()->GetMenuLine(model::EditorMenuAction::ToolSelect)); }, Cond([](const EditorType& E)
																							  { return E.GetTool() == model::EditorTool::Select; }));
			Add("Editor click: Select jumps the palette to the item of the object", [Flow](TestContext& InContext)
				{
			for (std::size_t Item = 0; Item < 64 && Editor()->GetSelectedTile() == tiles::Brick; ++Item)
			{
				Editor()->SelectItem(Item);
			}
			InContext.Expect(Editor()->GetSelectedTile() != tiles::Brick, "another palette item is selected first");
			TapWorld(Editor()->CellToWorld(Flow->Second)); }, Cond([](const EditorType& E)
						 { return E.GetSelectedTile() == tiles::Brick; }));

			Add("Editor click: a right click opens the menu to go back to Place", [Flow](TestContext&)
				{ RightClickWorld(Editor()->CellToWorld(Flow->First)); }, Cond([](const EditorType& E)
																			  { return E.IsMenuOpen() && E.GetMenuLine(model::EditorMenuAction::ToolPlace) != nullptr; }));
			Add("Editor click: the Place tool is on", [](TestContext&)
				{ TapNode(Editor()->GetMenuLine(model::EditorMenuAction::ToolPlace)); }, Cond([](const EditorType& E)
																							 { return E.GetTool() == model::EditorTool::Place; }));
			Add("Editor click: place a wall to move", [Flow](TestContext&)
				{
			Editor()->SelectTab(0);
			TapWorld(Editor()->CellToWorld(Flow->First)); }, Cond([Flow](const EditorType& E)
						 { return E.GetDocument().GetTile(Flow->First) == tiles::Brick; }));
			Add("Editor click: a right click on the wall offers Move", [Flow](TestContext&)
				{ RightClickWorld(Editor()->CellToWorld(Flow->First)); }, Cond([](const EditorType& E)
																			  { return E.IsMenuOpen() && E.GetMenuLine(model::EditorMenuAction::MoveObject) != nullptr; }));
			Add("Editor click: Move picks the wall up", [Flow](TestContext& InContext)
				{
			TapNode(Editor()->GetMenuLine(model::EditorMenuAction::MoveObject));
			model::EditorCell Other;
			InContext.Expect(FindCellInView([](const char InTile) { return InTile == tiles::Empty; }, Other) && !(Other == Flow->First), "another empty cell is in view");
			Flow->Second = Other; }, Cond([](const EditorType& E)
						 { return E.GetTool() == model::EditorTool::Move; }));
			Add("Editor click: the next tap puts the wall down", [Flow](TestContext&)
				{ TapWorld(Editor()->CellToWorld(Flow->Second)); }, Cond([Flow](const EditorType& E)
																		{ return E.GetDocument().GetTile(Flow->Second) == tiles::Brick && E.GetDocument().GetTile(Flow->First) == tiles::Empty; }));

			Add("Editor click: the Modifiers tab paints water on the floor layer", [Flow](TestContext& InContext)
				{
			const auto& Tabs{ Editor()->GetPalette().GetTabs() };
			for (std::size_t Index = 0; Index < Tabs.Size(); ++Index)
			{
				if (Tabs[Index].Layer == model::PaletteLayer::Floor)
				{
					Editor()->SelectTab(Index);
				}
			}
			InContext.Expect(Editor()->GetActiveLayer() == model::PaletteLayer::Floor, "a tab selects the floor layer");
			Editor()->SelectItem(0);
			TapWorld(Editor()->CellToWorld(Flow->First)); }, Cond([Flow](const EditorType& E)
						 {
			const TArray<std::string>& Ground{ E.GetDocument().GetFloor() };
			return Flow->First.Row < static_cast<int>(Ground.Size()) && Ground[Flow->First.Row][Flow->First.Column] == 'w'; }));
			Add("Editor click: a right click on the floor offers Remove", [Flow](TestContext&)
				{ RightClickWorld(Editor()->CellToWorld(Flow->First)); }, Cond([](const EditorType& E)
																			  { return E.IsMenuOpen() && E.GetMenuLine(model::EditorMenuAction::Remove) != nullptr && E.GetMenuLine(model::EditorMenuAction::MoveObject) == nullptr; }));
			Add("Editor click: Remove clears the floor cell", [](TestContext&)
				{ TapNode(Editor()->GetMenuLine(model::EditorMenuAction::Remove)); }, Cond([](const EditorType& E)
																						  { return E.GetDocument().GetFloor().IsEmpty(); }));
			Add("Editor click: the Points tab places a named point", [Flow](TestContext& InContext)
				{
			const auto& Tabs{ Editor()->GetPalette().GetTabs() };
			for (std::size_t Index = 0; Index < Tabs.Size(); ++Index)
			{
				if (Tabs[Index].Layer == model::PaletteLayer::Points)
				{
					Editor()->SelectTab(Index);
				}
			}
			InContext.Expect(Editor()->GetActiveLayer() == model::PaletteLayer::Points, "a tab selects the points layer");
			Editor()->SelectItem(1);
			TapWorld(Editor()->CellToWorld(Flow->First)); }, Cond([Flow](const EditorType& E)
						 {
			const model::LevelPoint* const Point = E.GetDocument().GetLayers().FindPointAt(Flow->First.Column, Flow->First.Row);
			return Point && Point->Name == E.GetPalette().GetPointNames()[1]; }));
			Add("Editor click: a right click on the point offers Remove", [Flow](TestContext&)
				{ RightClickWorld(Editor()->CellToWorld(Flow->First)); }, Cond([](const EditorType& E)
																			  { return E.IsMenuOpen() && E.GetMenuLine(model::EditorMenuAction::Remove) != nullptr; }));
			Add("Editor click: Remove deletes the point", [Flow](TestContext&)
				{ TapNode(Editor()->GetMenuLine(model::EditorMenuAction::Remove)); }, Cond([Flow](const EditorType& E)
																						  { return E.GetDocument().GetLayers().FindPointAt(Flow->First.Column, Flow->First.Row) == nullptr; }));
			Add("Editor click: back to the Walls tab", [](TestContext&)
				{ Editor()->SelectTab(0); }, Cond([](const EditorType& E)
												 { return E.GetActiveLayer() == model::PaletteLayer::Ground; }));

			Add("Editor click: the Map tab shows the enemy stepper", [](TestContext&)
				{ Editor()->ShowMapTab(); }, Cond([](const EditorType& E)
												 { return E.IsEnemyStepperInsideDock(); }));
			Add("Editor click: Fit shows the whole map without scrolling", [](TestContext& InContext)
				{ Press(InContext, "EDITOR_FIT"); }, Cond([](const EditorType& E)
														 { return E.IsAutoZoom() && !E.GetViewport().CanScrollX() && !E.GetViewport().CanScrollY(); }));
			Add("Editor click: the stepper plus raises the enemy count", [Flow](TestContext& InContext)
				{
			Flow->Count = Editor()->GetEnemyCount();
			TapNode(Editor()->GetEnemyStepperButton(true));
			InContext.Expect(Editor()->GetEnemyCount() == Flow->Count + 1, "one more enemy"); }, []()
				{ return true; });
			Add("Editor click: the stepper minus lowers it back", [Flow](TestContext& InContext)
				{
			TapNode(Editor()->GetEnemyStepperButton(false));
			InContext.Expect(Editor()->GetEnemyCount() == Flow->Count, "the count is back"); }, []()
				{ return true; });

			Add("Editor click: Save keeps the new level as a custom copy", [](TestContext& InContext)
				{ Press(InContext, "EDITOR_SAVE"); }, Cond([Flow](const EditorType& E)
														  { return E.HasOpenedLevel() && E.GetOpenedEntry().Source == model::LibrarySource::Custom && E.GetCustomLibrary().GetLevelIds().Size() == Flow->CustomBefore + 1; }));

			Add("Editor click: the Library tab shows the campaign buttons", [](TestContext&)
				{ Editor()->ShowLibraryTab(); }, Cond([](const EditorType& E)
													 { return E.IsLibraryTabShown(); }));
			Add("Editor click: New campaign adds one and selects it", [Flow](TestContext& InContext)
				{
			Flow->CampaignsBefore = Editor()->GetCustomLibrary().GetCampaigns().Size();
			Press(InContext, "EDITOR_CAMP_NEW"); }, Cond([Flow](const EditorType& E)
						 { return E.GetCustomLibrary().GetCampaigns().Size() == Flow->CampaignsBefore + 1 && !E.GetLibraryGroup().empty() && E.GetCampaignAddRow(0) != nullptr; }));
			Add("Editor click: tapping a level in the add list puts it into the campaign", [](TestContext&)
				{ TapNode(Editor()->GetCampaignAddRow(0)); }, Cond([](const EditorType& E)
																  {
				const model::CampaignDef* const Campaign = E.GetCustomLibrary().FindCampaign(E.GetLibraryGroup());
				return Campaign && Campaign->LevelIds.Size() == 1; }));
			Add("Editor click: the campaign is saved through the storage port", [Flow](TestContext& InContext)
				{
			model::CustomLibrary Stored;
			InContext.Expect(Stored.Load(GameContext::Get().GetStorage()), "the index loads");
			const model::CampaignDef* const Campaign = Stored.FindCampaign(Editor()->GetLibraryGroup());
			InContext.Expect(Campaign && Campaign->LevelIds.Size() == 1, "the stored campaign has the level (group " + Editor()->GetLibraryGroup() + ", campaigns " + std::to_string(Stored.GetCampaigns().Size()) + ", levels " + std::to_string(Campaign ? Campaign->LevelIds.Size() : 99) + ")"); }, []()
				{ return true; });
			Add("Editor click: Delete campaign removes it again", [Flow](TestContext& InContext)
				{ Press(InContext, "EDITOR_CAMP_DELETE"); }, Cond([Flow](const EditorType& E)
																 { return E.GetCustomLibrary().GetCampaigns().Size() == Flow->CampaignsBefore; }));

			Add("Editor click: the Map tab is back for the next edit", [](TestContext&)
				{ Editor()->ShowMapTab(); }, Cond([](const EditorType& E)
												 { return E.IsEnemyStepperInsideDock(); }));
			Add("Editor click: an edit is made on the saved custom level", [Flow](TestContext& InContext)
				{
			Flow->SavedId = Editor()->GetOpenedEntry().Id;
			Flow->Count = Editor()->GetEnemyCount();
			TapNode(Editor()->GetEnemyStepperButton(true));
			InContext.Expect(Editor()->GetEnemyCount() == Flow->Count + 1, "one more enemy"); }, []()
				{ return true; });
			Add("Editor click: the Library tab is back to open a campaign", [](TestContext&)
				{ Editor()->ShowLibraryTab(); }, Cond([](const EditorType& E)
													 { return E.IsLibraryTabShown(); }));
			Add("Editor click: opening a campaign level leaves the edit as a draft", [](TestContext& InContext)
				{ Press(InContext, "EDITOR_LIB_CAMPAIGN"); }, Cond([](const EditorType& E)
																  { return E.GetLibraryGroup() == "main" && E.GetLibraryRow(0) != nullptr; }));
			Add("Editor click: the campaign level opens", [](TestContext&)
				{ TapNode(Editor()->GetLibraryRow(0)); }, Cond([](const EditorType& E)
															  { return E.GetOpenedEntry().Source == model::LibrarySource::Campaign; }));
			Add("Editor click: back in Custom the saved level is listed", [](TestContext& InContext)
				{ Press(InContext, "EDITOR_LIB_CUSTOM"); }, Cond([](const EditorType& E)
																{ return E.GetLibraryGroup() == model::CustomLibrary::DefaultCampaignId; }));
			Add("Editor click: reopening the saved level restores the unsaved edit and its history", [Flow](TestContext& InContext)
				{
			const model::CampaignDef* const Home = Editor()->GetCustomLibrary().FindCampaign(model::CustomLibrary::DefaultCampaignId);
			std::size_t Position{ 0 };
			if (Home)
			{
				Position = static_cast<std::size_t>(std::find(Home->LevelIds.begin(), Home->LevelIds.end(), Flow->SavedId) - Home->LevelIds.begin());
			}
			InContext.Expect(Home && Position < Home->LevelIds.Size(), "the saved level is in Custom");
			TapNode(Editor()->GetLibraryRow(Position)); }, Cond([Flow](const EditorType& E)
						 { return E.GetOpenedEntry().Id == Flow->SavedId && E.GetEnemyCount() == Flow->Count + 1 && E.GetHistory().GetSize() > 0; }));

			Add("Editor click: New level opens an empty draft", [](TestContext& InContext)
				{ Press(InContext, "EDITOR_LIB_NEW"); }, []()
				{ return !Editor()->HasOpenedLevel(); });
			Add("Editor click: the Map tab is shown for the new level", [](TestContext&)
				{ Editor()->ShowMapTab(); }, Cond([](const EditorType& E)
												 { return E.IsEnemyStepperInsideDock(); }));
			Add("Editor click: a new level gets an edit", [Flow](TestContext& InContext)
				{
			Flow->Count = Editor()->GetEnemyCount();
			TapNode(Editor()->GetEnemyStepperButton(true));
			InContext.Expect(Editor()->GetEnemyCount() == Flow->Count + 1, "one more enemy"); }, []()
				{ return true; });
			Add("Editor click: the Library tab is shown again", [](TestContext&)
				{ Editor()->ShowLibraryTab(); }, Cond([](const EditorType& E)
													 { return E.IsLibraryTabShown(); }));
			Add("Editor click: another New level keeps the first one as a draft", [](TestContext& InContext)
				{ Press(InContext, "EDITOR_LIB_NEW"); }, Cond([](const EditorType& E)
															 { return E.GetNewDraftCount() == 1 && E.GetHistory().GetSize() == 0; }));
			Add("Editor click: the draft is listed and opens with its edit", [Flow](TestContext& InContext)
				{
			const model::CampaignDef* const Home = Editor()->GetCustomLibrary().FindCampaign(model::CustomLibrary::DefaultCampaignId);
			InContext.Expect(Home != nullptr, "Custom exists");
			TapNode(Editor()->GetLibraryRow(Home ? Home->LevelIds.Size() : 0)); }, Cond([Flow](const EditorType& E)
						 { return E.GetEnemyCount() == Flow->Count + 1 && E.GetHistory().GetSize() > 0; }));
		}

		void AddEditorSteps()
		{
			Add("Editor: the palette and action panels do not overlap", [](TestContext& InContext)
				{ ExpectButtonsApart(InContext); }, []()
				{ return EditorShowsTab(0); });
			Add("Editor: the bonuses tab shows the bonuses", [](TestContext& InContext)
				{ InContext.Expect(Editor() != nullptr, "the editor runs"); Editor()->SelectTab(2); }, []()
				{ return EditorShowsTab(2) && Editor()->GetSelectedTile() == tiles::Ammo; });
			Add("Editor: a digit key picks an item of the tab", [](TestContext&)
				{ PressKey(cocos2d::EventKeyboard::KeyCode::KEY_2); }, []()
				{ return Editor() && Editor()->GetSelectedTile() == tiles::Repair; });
			Add("Editor: Tab moves to the next tab", [](TestContext& InContext)
				{
			PressKey(cocos2d::EventKeyboard::KeyCode::KEY_TAB);
			ExpectButtonsApart(InContext); }, []()
				{ return EditorShowsTab(3) && Editor()->GetSelectedTile() == 'w'; });
			Add("Editor: back to the walls tab", [](TestContext& InContext)
				{ InContext.Expect(Editor() != nullptr, "the editor runs"); Editor()->SelectTab(0); }, []()
				{ return EditorShowsTab(0) && Editor()->GetSelectedTile() == tiles::Brick; });
			Add("Editor: the Map tab holds the Save button", [](TestContext&)
				{ Editor()->ShowMapTab(); }, []()
				{ return Editor() != nullptr && Editor()->IsEnemyStepperInsideDock(); });
			Add("Editor: saves the map as the custom level", [](TestContext& InContext)
				{ Press(InContext, "EDITOR_SAVE"); }, []()
				{ return LevelLoader::HasCustom(); });
			Add("Editor: the palette tiles sit inside the bottom dock", [](TestContext& InContext)
				{ InContext.Expect(Editor() != nullptr && Editor()->AreTilesInsideDock(), "every tile is inside the dock"); }, []()
				{ return true; });
			Add("Editor: open the Map tab", [](TestContext&)
				{ Editor()->ShowMapTab(); }, []()
				{ return Editor() != nullptr && Editor()->IsEnemyStepperInsideDock(); });
			Add("Editor: the enemy counter fits inside the left dock", [](TestContext& InContext)
				{ InContext.Expect(Editor() != nullptr && Editor()->IsEnemyStepperInsideDock(), "the stepper is inside the dock"); }, []()
				{ return true; });
			Add("Editor: every campaign level opens in the editor", [](TestContext& InContext)
				{
			InContext.Expect(Editor() != nullptr && Editor()->CountLibraryLevelsThatFailToOpen(model::LibrarySource::Campaign) == 0, "no campaign level fails to open");
			InContext.Expect(Editor() != nullptr && Editor()->CountLibraryLevelsThatFailToOpen(model::LibrarySource::Test) == 0, "no test level fails to open"); }, []()
				{ return true; });
			Add("Editor: collapsed docks keep a reachable handle and open again", [](TestContext& InContext)
				{
			InContext.Expect(Editor() != nullptr, "the editor runs");
			if (!Editor())
			{
				return;
			}
			Editor()->SetAllDocksCollapsed(true);
			InContext.Expect(Editor()->AreDockHandlesReachable(), "every handle is visible inside its collapsed dock");
			Editor()->SetAllDocksCollapsed(false);
			InContext.Expect(Editor()->AreTilesInsideDock() && Editor()->AreDockHandlesReachable(), "the docks are back"); }, []()
				{ return true; });
		}

		void AddCampaignPlaySteps()
		{
			auto CampaignId{ std::make_shared<std::string>() };
			Add("Campaign: a custom campaign level starts and the profile stays untouched", [CampaignId](TestContext& InContext)
				{
			ports::IStorage& Storage{ GameContext::Get().GetStorage() };
			LevelData Source;
			InContext.Expect(LevelLoader::Load(LevelLoader::BuiltinId(0), Source), "a shipped level loads");
			model::CustomLibrary Library;
			Library.Load(Storage);
			const std::string LevelId{ "campaign_test_level" };
			Storage.WriteText(model::CustomLibrary::LevelFileName(LevelId), LevelLoader::ToJson(Source));
			Library.AddLevel(LevelId);
			*CampaignId = Library.AddCampaign("Test");
			Library.SetCampaignLevels(*CampaignId, { FPersistentString(LevelId), FPersistentString(LevelId) });
			Library.Save(Storage);
			cocos2d::Scene* const Scene = view::cocos::GameScene::CreateCampaignScene(*CampaignId, 0);
			InContext.Expect(Scene != nullptr, "the campaign level loads from the storage");
			if (Scene)
			{
				cocos2d::Director::getInstance()->replaceScene(Scene);
			} }, []()
				{ return RunningScene<view::cocos::GameScene>() != nullptr; });
			Add("Campaign: the stored test campaign is removed and the menu opens", [CampaignId](TestContext&)
				{
			ports::IStorage& Storage{ GameContext::Get().GetStorage() };
			model::CustomLibrary Library;
			Library.Load(Storage);
			Library.RemoveCampaign(*CampaignId);
			Library.RemoveLevel("campaign_test_level");
			Library.Save(Storage);
			cocos2d::Director::getInstance()->replaceScene(view::cocos::MenuScene::CreateScene()); }, []()
				{ return RunningScene<view::cocos::MenuScene>() != nullptr; });
		}

		void BuildSteps(const bool bInEditorOnly)
		{
			if (bInEditorOnly)
			{
				Add("Editor: opens", [](TestContext&)
					{ cocos2d::Director::getInstance()->replaceScene(view::cocos::EditorScene::CreateScene()); }, []()
					{ return RunningScene<view::cocos::EditorScene>() != nullptr; });
				AddEditorClickSteps();
				Add("Editor: opens again", [](TestContext&)
					{ cocos2d::Director::getInstance()->replaceScene(view::cocos::EditorScene::CreateScene()); }, []()
					{ return RunningScene<view::cocos::EditorScene>() != nullptr; });
				AddEditorSteps();
				AddCampaignPlaySteps();
				return;
			}
			auto OnMenu = []()
			{
				const auto* const Menu = RunningScene<view::cocos::MenuScene>();
				return Menu != nullptr && Menu->IsPreviewLayoutReady();
			};
			auto OnGame = []()
			{ return RunningScene<view::cocos::GameScene>() != nullptr; };
			const auto TankCenter = [](const view::cocos::CocosObjectVisual* const InVisual)
			{
				if (!InVisual || !InVisual->GetNode())
				{
					return cocos2d::Vec2::ZERO;
				}
				const cocos2d::Node* const Tank = InVisual->GetNode();
				const model::Vec2f Size{ InVisual->GetSize() };
				const cocos2d::Vec2 Anchor{ Tank->getAnchorPoint() };
				const cocos2d::Vec2 AnchorOffset((0.5f - Anchor.x) * Size.X, (0.5f - Anchor.y) * Size.Y);
				return Tank->getPosition() + cocos2d::Vec2(AnchorOffset.x * Tank->getScaleX(), AnchorOffset.y * Tank->getScaleY());
			};
			auto ExpectPreviewTanks = [TankCenter](TestContext& InContext)
			{
				const FVehicleHandle Garage = FindPreview("GARAGE_TANK");
				const FVehicleHandle Seat{ FindPreview("SEAT_TANK") };
				InContext.Expect(Garage && Garage->GetColorSlot() == 0 && Garage->IsFrozen() && !Garage->IsUpdating(), "the garage preview uses slot 0 and stays frozen");
				InContext.Expect(Seat && Seat->GetColorSlot() == 1 && Seat->IsFrozen() && !Seat->IsUpdating(), "the seat preview uses slot 1 and stays frozen");
				const model::Attachment* const GarageShadow = Garage ? Garage->GetAttachments().Find("shadow") : nullptr;
				const model::Attachment* const GarageTilt = Garage ? Garage->GetAttachments().Find("tilt") : nullptr;
				const model::Attachment* const SeatShadow = Seat ? Seat->GetAttachments().Find("shadow") : nullptr;
				const model::Attachment* const SeatTilt = Seat ? Seat->GetAttachments().Find("tilt") : nullptr;
				InContext.Expect(GarageShadow && GarageTilt && !GarageShadow->bActive && !GarageTilt->bActive, "the garage preview has no world shadow or tilt");
				InContext.Expect(SeatShadow && SeatTilt && !SeatShadow->bActive && !SeatTilt->bActive, "the seat preview has no world shadow or tilt");
				auto* const Menu = cocos2d::Director::getInstance()->getRunningScene();
				const auto* const GarageStage = Menu ? Menu->getChildByName("MENU_GARAGE_STAGE") : nullptr;
				const auto* const SeatStage = Menu ? Menu->getChildByName("MENU_SEAT_STAGE") : nullptr;
				const auto* const GarageSlot = FindDescendant(Menu, "MENU_GARAGE_SLOT");
				const auto* const SeatSlot = FindDescendant(Menu, "MENU_SEAT_SLOT");
				const auto SlotCenter = [Menu](const cocos2d::Node* const InSlot)
				{
					if (!InSlot || !InSlot->getParent())
					{
						return cocos2d::Vec2::ZERO;
					}
					const cocos2d::Size Size{ InSlot->getContentSize() };
					const cocos2d::Vec2 Anchor{ InSlot->getAnchorPoint() };
					const cocos2d::Vec2 Center((0.5f - Anchor.x) * Size.width, (0.5f - Anchor.y) * Size.height);
					const cocos2d::Vec2 Local{ InSlot->getPosition() + cocos2d::Vec2(Center.x * InSlot->getScaleX(), Center.y * InSlot->getScaleY()) };
					return Menu->convertToNodeSpace(InSlot->getParent()->convertToWorldSpace(Local));
				};
				const cocos2d::Vec2 GarageCenter{ SlotCenter(GarageSlot) };
				const cocos2d::Vec2 SeatCenter{ SlotCenter(SeatSlot) };
				const auto* const GarageVisual = Garage ? static_cast<const view::cocos::CocosObjectVisual*>(Garage->GetVisual()) : nullptr;
				const auto* const SeatVisual = Seat ? static_cast<const view::cocos::CocosObjectVisual*>(Seat->GetVisual()) : nullptr;
				const cocos2d::Vec2 GarageTankCenter{ TankCenter(GarageVisual) };
				const cocos2d::Vec2 SeatTankCenter{ TankCenter(SeatVisual) };
				InContext.Expect(GarageVisual != nullptr, "the garage preview has a visual");
				InContext.Expect(GarageVisual && GarageVisual->GetNode() != nullptr, "the garage preview visual is attached");
				InContext.Expect(GarageVisual && GarageVisual->GetNode() && GarageVisual->GetNode()->isRunning(), "the garage preview visual is running");
				InContext.Expect(GarageVisual && GarageVisual->GetNode() && GarageVisual->GetNode()->isVisible(), "the garage preview visual is visible");
				InContext.Expect(SeatVisual != nullptr, "the seat preview has a visual");
				InContext.Expect(SeatVisual && SeatVisual->GetNode() != nullptr, "the seat preview visual is attached");
				InContext.Expect(SeatVisual && SeatVisual->GetNode() && SeatVisual->GetNode()->isRunning(), "the seat preview visual is running");
				InContext.Expect(SeatVisual && SeatVisual->GetNode() && SeatVisual->GetNode()->isVisible(), "the seat preview visual is visible");
				InContext.Expect(GarageStage && GarageSlot && (GarageStage->getPosition() + cocos2d::Vec2(GarageTankCenter.x * GarageStage->getScaleX(), GarageTankCenter.y * GarageStage->getScaleY())).distance(GarageCenter) < 0.5f,
					"the garage tank is centered in its slot");
				InContext.Expect(SeatStage && SeatSlot && (SeatStage->getPosition() + cocos2d::Vec2(SeatTankCenter.x * SeatStage->getScaleX(), SeatTankCenter.y * SeatStage->getScaleY())).distance(SeatCenter) < 0.5f,
					"the seat tank is centered in its slot");
			};
			auto ExpectPreviewColors = [](TestContext& InContext)
			{
				const FVehicleHandle Garage = FindPreview("GARAGE_TANK");
				const FVehicleHandle Seat{ FindPreview("SEAT_TANK") };
				const auto* const GarageVisual = Garage ? static_cast<const view::cocos::CocosObjectVisual*>(Garage->GetVisual()) : nullptr;
				const auto* const Visual = Seat ? static_cast<const view::cocos::CocosObjectVisual*>(Seat->GetVisual()) : nullptr;
				const auto* const GarageHull = GarageVisual ? static_cast<const cocos2d::Sprite*>(GarageVisual->GetNode()) : nullptr;
				const auto* const Hull = Visual ? static_cast<const cocos2d::Sprite*>(Visual->GetNode()) : nullptr;
				const auto* const Turret = Hull ? static_cast<const cocos2d::Sprite*>(Hull->getChildByName("turret")) : nullptr;
				InContext.Expect(Hull && GarageHull && Hull->getGLProgram() != GarageHull->getGLProgram(), "the seat hull uses the recolor shader without scene lighting");
				InContext.Expect(Turret && Turret->getGLProgram() != GarageHull->getGLProgram(), "the seat turret uses the recolor shader without scene lighting");
			};
			auto ExpectSeatOpacity = [](TestContext& InContext, const float InOpacity)
			{
				const FVehicleHandle Seat = FindPreview("SEAT_TANK");
				const auto* const Visual = Seat ? static_cast<const view::cocos::CocosObjectVisual*>(Seat->GetVisual()) : nullptr;
				const auto* const Hull = Visual ? static_cast<const cocos2d::Sprite*>(Visual->GetNode()) : nullptr;
				InContext.Expect(Hull && std::fabs(Hull->getDisplayedOpacity() - 255.0f * InOpacity) < 2.0f, "the seat tank has the expected availability tint");
			};
			const auto PreviousArtStyle{ std::make_shared<int32>(Settings().ArtStyle) };
			const auto JoinSource{ std::make_shared<MenuJoinSource>() };
			const auto PreviousInputSource{ std::make_shared<ports::IInputSource*>(&GameContext::Get().GetInputSource()) };
			const auto PreviewPositions{ std::make_shared<std::array<cocos2d::Vec2, 2>>() };
			const auto PreviewSnapshots{ std::make_shared<std::array<PreviewSnapshot, 2>>() };

			Add("Menu: the main menu opens", [](TestContext&)
				{ cocos2d::Director::getInstance()->replaceScene(view::cocos::MenuScene::CreateScene()); }, OnMenu);
			Add("Menu: preview tanks keep their slots and remain frozen", ExpectPreviewTanks, []()
				{ return true; });
			Add("Menu: remembers preview tank positions", [PreviewSnapshots](TestContext& InContext)
				{
					const FVehicleHandle Garage{ FindPreview("GARAGE_TANK") };
					const FVehicleHandle Seat{ FindPreview("SEAT_TANK") };
					const auto* const GarageVisual = Garage ? static_cast<const view::cocos::CocosObjectVisual*>(Garage->GetVisual()) : nullptr;
					const auto* const SeatVisual = Seat ? static_cast<const view::cocos::CocosObjectVisual*>(Seat->GetVisual()) : nullptr;
					const auto* const Menu = cocos2d::Director::getInstance()->getRunningScene();
					const auto* const GarageStage = Menu ? Menu->getChildByName("MENU_GARAGE_STAGE") : nullptr;
					const auto* const SeatStage = Menu ? Menu->getChildByName("MENU_SEAT_STAGE") : nullptr;
					InContext.Expect(Garage && Seat && GarageVisual && SeatVisual && GarageStage && SeatStage, "preview tanks and stages exist");
					if (!Garage || !Seat || !GarageVisual || !SeatVisual || !GarageStage || !SeatStage)
					{
						return;
					}
					(*PreviewSnapshots)[0] = { Garage->GetPosition(), GarageVisual->GetNode()->getPosition(), GarageStage->getPosition() };
					(*PreviewSnapshots)[1] = { Seat->GetPosition(), SeatVisual->GetNode()->getPosition(), SeatStage->getPosition() }; }, []()
				{ return true; });
			Add("Menu: preview tanks stay at their recorded positions", [PreviewSnapshots](TestContext& InContext)
				{
					const FVehicleHandle Garage{ FindPreview("GARAGE_TANK") };
					const FVehicleHandle Seat{ FindPreview("SEAT_TANK") };
					const auto* const GarageVisual = Garage ? static_cast<const view::cocos::CocosObjectVisual*>(Garage->GetVisual()) : nullptr;
					const auto* const SeatVisual = Seat ? static_cast<const view::cocos::CocosObjectVisual*>(Seat->GetVisual()) : nullptr;
					const auto* const Menu = cocos2d::Director::getInstance()->getRunningScene();
					const auto* const GarageStage = Menu ? Menu->getChildByName("MENU_GARAGE_STAGE") : nullptr;
					const auto* const SeatStage = Menu ? Menu->getChildByName("MENU_SEAT_STAGE") : nullptr;
					const auto Check = [&InContext](const char* const InLabel, const PreviewSnapshot& InExpected, const model::Vec2f& InModel, const cocos2d::Vec2& InVisual, const cocos2d::Vec2& InStage)
					{
						InContext.Expect(InModel.DistanceTo(InExpected.ModelPosition) < 0.01f, std::string(InLabel) + " model position stays fixed");
						InContext.Expect(InVisual.distance(InExpected.VisualPosition) < 0.01f, std::string(InLabel) + " visual position stays fixed");
						InContext.Expect(InStage.distance(InExpected.StagePosition) < 0.01f, std::string(InLabel) + " stage position stays fixed");
					};
					if (Garage && Seat && GarageVisual && SeatVisual && GarageStage && SeatStage)
					{
						Check("garage preview", (*PreviewSnapshots)[0], Garage->GetPosition(), GarageVisual->GetNode()->getPosition(), GarageStage->getPosition());
						Check("seat preview", (*PreviewSnapshots)[1], Seat->GetPosition(), SeatVisual->GetNode()->getPosition(), SeatStage->getPosition());
					} }, []()
				{ return true; });
			Add("Menu: free seat tank is dimmed", [ExpectSeatOpacity](TestContext& InContext)
				{ ExpectSeatOpacity(InContext, 0.55f); }, []()
				{ return true; });
			Add("Menu: pixel art preview uses slot colours", [PreviousArtStyle](TestContext&)
				{
					Settings().ArtStyle = static_cast<int32>(EArtStyle::PixelArt);
					GameContext::Get<ProfileManager>().ApplySettings();
					cocos2d::Director::getInstance()->replaceScene(view::cocos::MenuScene::CreateScene()); }, OnMenu);
			Add("Menu: pixel art preview tanks are recoloured", ExpectPreviewColors, []()
				{ return true; });
			Add("Menu: classic preview uses slot colours", [](TestContext&)
				{
					Settings().ArtStyle = static_cast<int32>(EArtStyle::Classic);
					GameContext::Get<ProfileManager>().ApplySettings();
					cocos2d::Director::getInstance()->replaceScene(view::cocos::MenuScene::CreateScene()); }, OnMenu);
			Add("Menu: classic preview tanks are recoloured", ExpectPreviewColors, []()
				{ return true; });
			Add("Menu: 3D preview uses the free-seat tint", [](TestContext&)
				{
					Settings().ArtStyle = static_cast<int32>(EArtStyle::Look3D);
					GameContext::Get<ProfileManager>().ApplySettings();
					cocos2d::Director::getInstance()->replaceScene(view::cocos::MenuScene::CreateScene()); }, OnMenu);
			Add("Menu: 3D free seat tank is dimmed", [ExpectSeatOpacity](TestContext& InContext)
				{ ExpectSeatOpacity(InContext, 0.55f); }, []()
				{ return true; });
			Add("Menu: restores the previous art style", [PreviousArtStyle](TestContext&)
				{
					Settings().ArtStyle = *PreviousArtStyle;
					GameContext::Get<ProfileManager>().ApplySettings();
					cocos2d::Director::getInstance()->replaceScene(view::cocos::MenuScene::CreateScene()); }, OnMenu);
			Add("Menu: a pad joins", [JoinSource](TestContext&)
				{
					GameContext::Get().SetInputSource(JoinSource.get());
					GameContext::Get<InputManager>().AttachSource();
					GameContext::Get<InputManager>().StartJoin();
					PressMenuJoinButton(*JoinSource, model::InputButton::FromPad(model::PadButton::A, 2)); }, []()
				{ return GameContext::Get<InputManager>().IsSlotTaken(1); });
			Add("Menu: connected seat tank is full opacity", [ExpectSeatOpacity](TestContext& InContext)
				{ ExpectSeatOpacity(InContext, 1.0f); }, []()
				{ return true; });
			const auto Caption = [](const char* const InId)
			{
				const std::string Full{ Text(InId) };
				return Full.substr(0, Full.find("{0}"));
			};
			const auto Window = []()
			{ return FindDescendant(cocos2d::Director::getInstance()->getRunningScene(), "PROFILE_WINDOW"); };
			const auto Field = []()
			{ return static_cast<cocos2d::TextFieldTTF*>(FindDescendant(cocos2d::Director::getInstance()->getRunningScene(), "PROFILE_NAME_FIELD")); };
			const auto Guest = []() -> PlayerProfile&
			{ return GameContext::Get<ProfileManager>().GetForSeat(1); };
			const auto TurretBefore{ std::make_shared<model::TankSlotColors>() };
			Add("Profile window: opens from the guest card", [Caption](TestContext& InContext)
				{
					auto* const Button{ FindButton(Caption("COOP_PROFILE")) };
					InContext.Expect(Button != nullptr, "the guest card has a profile button");
					if (Button)
					{
						Button->Activate();
					} }, [Window]()
				{ return Window() != nullptr && FindPreview("PROFILE_TANK"); });
			Add("Profile window: an untouched guest cannot be multiplied", [](TestContext& InContext)
				{
					const auto* const New{ FindButton(Text("PROFILE_NEW")) };
					InContext.Expect(New && !New->IsEnabled(), "New profile is disabled"); }, []()
				{ return true; });
			Add("Profile window: a colour step repaints the preview", [Caption, Guest, TurretBefore](TestContext& InContext)
				{
					*TurretBefore = Guest().Colors;
					auto* const Row{ FindButton(Caption("PROFILE_TURRET")) };
					InContext.Expect(Row != nullptr, "there is a turret row");
					if (Row)
					{
						Row->Adjust(1);
					}
					const model::TankSlotColors& Now{ Guest().Colors };
					InContext.Expect(Now.bTurret != TurretBefore->bTurret || Now.Turret.R != TurretBefore->Turret.R || Now.Turret.G != TurretBefore->Turret.G, "the profile's turret changed"); }, []()
				{ return true; });
			Add("Profile window: the preview tank wears it once the old one has left", [](TestContext&) {}, [Guest]()
				{
					const FVehicleHandle Tank{ FindPreview("PROFILE_TANK") };
					const model::TankSlotColors& Now{ Guest().Colors };
					return Tank && Tank->GetColors().bTurret == Now.bTurret && Tank->GetColors().Turret.R == Now.Turret.R && Tank->GetColors().Turret.G == Now.Turret.G; });
			Add("Profile window: the name row opens a text field", [Caption](TestContext&)
				{
					if (auto* const Row{ FindButton(Caption("PROFILE_NAME")) })
					{
						Row->Activate();
					} }, [Field]()
				{ return Field() != nullptr; });
			Add("Profile window: typing is not menu navigation", [JoinSource](TestContext&)
				{
					cocos2d::IMEDispatcher* const Ime{ cocos2d::IMEDispatcher::sharedDispatcher() };
					for (std::size_t Count = 0; Count < ProfileManager::MaxNameLength; ++Count)
					{
						Ime->dispatchDeleteBackward();
					}
					for (const char* const Typed : { "w", "a", "{", "s", "d", " " })
					{
						Ime->dispatchInsertText(Typed, 1);
					}
					for (const model::Key Pressed : { model::Key::Down, model::Key::Space, model::Key::Enter })
					{
						PressMenuJoinButton(*JoinSource, model::InputButton::FromKey(Pressed));
					}
					PressKey(cocos2d::EventKeyboard::KeyCode::KEY_ENTER); }, [Field]()
				{ return Field() == nullptr; });
			Add("Profile window: Enter keeps the typed name", [Guest](TestContext& InContext)
				{ InContext.ExpectEqual(Guest().Name, std::string("wasd"), "the name, without the brace and the last space"); }, []()
				{ return true; });
			Add("Profile window: the name row opens again", [Caption](TestContext&)
				{
					if (auto* const Row{ FindButton(Caption("PROFILE_NAME")) })
					{
						Row->Activate();
					} }, [Field]()
				{ return Field() != nullptr; });
			Add("Profile window: Escape drops the text and keeps the window", [JoinSource](TestContext&)
				{
					cocos2d::IMEDispatcher::sharedDispatcher()->dispatchInsertText("x", 1);
					PressMenuJoinButton(*JoinSource, model::InputButton::FromKey(model::Key::Escape));
					PressKey(cocos2d::EventKeyboard::KeyCode::KEY_ESCAPE); }, [Field, Window]()
				{ return Field() == nullptr && Window() != nullptr; });
			Add("Profile window: the name row opens a third time", [Caption](TestContext&)
				{
					if (auto* const Row{ FindButton(Caption("PROFILE_NAME")) })
					{
						Row->Activate();
					} }, [Field]()
				{ return Field() != nullptr; });
			Add("Profile window: a soft keyboard's Done ends the typing", [](TestContext&)
				{ cocos2d::IMEDispatcher::sharedDispatcher()->dispatchInsertText("\n", 1); }, [Field]()
				{ return Field() == nullptr; });
			Add("Profile window: Back returns to the menu with the new name", [Guest, TurretBefore](TestContext& InContext)
				{
					InContext.ExpectEqual(Guest().Name, std::string("wasd"), "Escape kept the old name");
					GameContext::Get<ProfileManager>().SetColors(Guest().Id.View(), *TurretBefore);
					Press(InContext, "MENU_BACK"); }, [Window]()
				{
					const auto* const Menu{ RunningScene<view::cocos::MenuScene>() };
					return Menu && !Window() && Menu->IsPreviewLayoutReady() && FindButton("Profile: wasd"); });
			Add("Profile window: opens for the owner from the garage", [](TestContext& InContext)
				{ Press(InContext, "PROFILE_OPEN"); }, [Window]()
				{ return Window() != nullptr; });
			Add("Profile window: the owner cannot switch profiles", [](TestContext& InContext)
				{
					InContext.Expect(!HasButton("PROFILE_NEW"), "no New profile button");
					Press(InContext, "MENU_BACK"); }, [Window]()
				{
					const auto* const Menu{ RunningScene<view::cocos::MenuScene>() };
					return Menu && !Window() && Menu->IsPreviewLayoutReady(); });
			Add("Menu: remembers preview positions", [PreviewPositions, TankCenter](TestContext& InContext)
				{
					auto* const Menu = cocos2d::Director::getInstance()->getRunningScene();
					const auto* const Garage = Menu ? Menu->getChildByName("MENU_GARAGE_STAGE") : nullptr;
					const auto* const Seat = Menu ? Menu->getChildByName("MENU_SEAT_STAGE") : nullptr;
					InContext.Expect(Garage != nullptr && Seat != nullptr, "preview stages are named");
					if (Garage && Seat)
					{
						const FVehicleHandle GarageTank{ FindPreview("GARAGE_TANK") };
						const FVehicleHandle SeatTank{ FindPreview("SEAT_TANK") };
						const auto* const GarageVisual = GarageTank ? static_cast<const view::cocos::CocosObjectVisual*>(GarageTank->GetVisual()) : nullptr;
						const auto* const SeatVisual = SeatTank ? static_cast<const view::cocos::CocosObjectVisual*>(SeatTank->GetVisual()) : nullptr;
						const cocos2d::Vec2 GarageTankCenter{ TankCenter(GarageVisual) };
						const cocos2d::Vec2 SeatTankCenter{ TankCenter(SeatVisual) };
						(*PreviewPositions)[0] = Garage->getPosition() + cocos2d::Vec2(GarageTankCenter.x * Garage->getScaleX(), GarageTankCenter.y * Garage->getScaleY());
						(*PreviewPositions)[1] = Seat->getPosition() + cocos2d::Vec2(SeatTankCenter.x * Seat->getScaleX(), SeatTankCenter.y * Seat->getScaleY());
					} }, []()
				{ return true; });
			Add("Menu: starts the joined player level", [](TestContext& InContext)
				{ Press(InContext, "MENU_PLAY"); }, []()
				{ return RunningScene<view::cocos::GameScene>() && GameContext::GetPlayer(1) != nullptr; });
			Add("Game: camera runs for several seconds", [](TestContext&) {}, []()
				{
					const auto* const Game = RunningScene<view::cocos::GameScene>();
					return Game && Game->GetElapsed() >= 3.0f; });
			Add("Game: HUD portraits retain tracks and recolour player tank layers", [](TestContext& InContext)
				{
					auto* const Game = cocos2d::Director::getInstance()->getRunningScene();
					view::cocos::Hud* Hud{ nullptr };
					if (Game)
					{
						for (cocos2d::Node* const Child : Game->getChildren())
						{
							Hud = dynamic_cast<view::cocos::Hud*>(Child);
							if (Hud)
							{
								break;
							}
						}
					}
					const auto* const FirstHull = dynamic_cast<const cocos2d::Sprite*>(FindDescendant(Hud, "HUD_PLAYER_1_PORTRAIT_HULL"));
					const auto* const FirstTurret = dynamic_cast<const cocos2d::Sprite*>(FindDescendant(Hud, "HUD_PLAYER_1_PORTRAIT_TURRET"));
					const auto* const SecondHull = dynamic_cast<const cocos2d::Sprite*>(FindDescendant(Hud, "HUD_PLAYER_2_PORTRAIT_HULL"));
					const auto* const SecondTurret = dynamic_cast<const cocos2d::Sprite*>(FindDescendant(Hud, "HUD_PLAYER_2_PORTRAIT_TURRET"));
					const auto* const FirstLeftTrack = FindDescendant(Hud, "HUD_PLAYER_1_PORTRAIT_TRACK_LEFT");
					const auto* const FirstRightTrack = FindDescendant(Hud, "HUD_PLAYER_1_PORTRAIT_TRACK_RIGHT");
					const auto* const SecondLeftTrack = FindDescendant(Hud, "HUD_PLAYER_2_PORTRAIT_TRACK_LEFT");
					const auto* const SecondRightTrack = FindDescendant(Hud, "HUD_PLAYER_2_PORTRAIT_TRACK_RIGHT");
					InContext.Expect(FirstLeftTrack && FirstRightTrack && SecondLeftTrack && SecondRightTrack, "both portraits include the tank tracks");
					InContext.Expect(FirstHull && FirstTurret && SecondHull && SecondTurret, "both portraits include hull and turret layers");
					if (FirstHull && FirstTurret && SecondHull && SecondTurret)
					{
						InContext.Expect(SecondHull->getGLProgram() != FirstHull->getGLProgram(), "P2 hull uses the colorization shader");
						InContext.Expect(SecondTurret->getGLProgram() != FirstTurret->getGLProgram(), "P2 turret uses the colorization shader");
					} }, []()
				{ return true; });
			Add("Game: pause before leaving", [](TestContext&)
				{ PressKey(cocos2d::EventKeyboard::KeyCode::KEY_ESCAPE); }, []()
				{ return cocos2d::Director::getInstance()->isPaused() && HasButton("PAUSE_MENU"); });
			Add("Game: leave confirmation opens", [](TestContext& InContext)
				{ Press(InContext, "PAUSE_MENU"); }, []()
				{ return HasButton("YES") && HasButton("NO"); });
			Add("Game: returns to the menu", [](TestContext& InContext)
				{ Press(InContext, "YES"); }, []()
				{
					const auto* const Menu = RunningScene<view::cocos::MenuScene>();
					return Menu && Menu->IsPreviewLayoutReady() && !cocos2d::Director::getInstance()->isPaused(); });
			Add("Menu: preview tanks keep their positions", [PreviewPositions, PreviewSnapshots, ExpectPreviewTanks, TankCenter](TestContext& InContext)
				{
					ExpectPreviewTanks(InContext);
					auto* const Menu = cocos2d::Director::getInstance()->getRunningScene();
					const auto* const Garage = Menu ? Menu->getChildByName("MENU_GARAGE_STAGE") : nullptr;
					const auto* const Seat = Menu ? Menu->getChildByName("MENU_SEAT_STAGE") : nullptr;
					const FVehicleHandle GarageTank{ FindPreview("GARAGE_TANK") };
					const FVehicleHandle SeatTank{ FindPreview("SEAT_TANK") };
					const auto* const GarageVisual = GarageTank ? static_cast<const view::cocos::CocosObjectVisual*>(GarageTank->GetVisual()) : nullptr;
					const auto* const SeatVisual = SeatTank ? static_cast<const view::cocos::CocosObjectVisual*>(SeatTank->GetVisual()) : nullptr;
					const cocos2d::Vec2 GarageTankCenter{ TankCenter(GarageVisual) };
					const cocos2d::Vec2 SeatTankCenter{ TankCenter(SeatVisual) };
					const cocos2d::Vec2 GaragePosition{ Garage ? Garage->getPosition() + cocos2d::Vec2(GarageTankCenter.x * Garage->getScaleX(), GarageTankCenter.y * Garage->getScaleY()) : cocos2d::Vec2::ZERO };
					const cocos2d::Vec2 SeatPosition{ Seat ? Seat->getPosition() + cocos2d::Vec2(SeatTankCenter.x * Seat->getScaleX(), SeatTankCenter.y * Seat->getScaleY()) : cocos2d::Vec2::ZERO };
					InContext.Expect(Garage && GaragePosition.distance((*PreviewPositions)[0]) < 0.5f,
						"the garage preview stays in place");
					InContext.Expect(Seat && SeatPosition.distance((*PreviewPositions)[1]) < 0.5f,
						"the seat preview stays in place");
					if (Garage && Seat && GarageVisual && SeatVisual)
					{
						const PreviewSnapshot& GarageSnapshot{ (*PreviewSnapshots)[0] };
						const PreviewSnapshot& SeatSnapshot{ (*PreviewSnapshots)[1] };
						InContext.Expect(GarageTank->GetPosition().DistanceTo(GarageSnapshot.ModelPosition) < 0.01f,
							"the garage preview model stays in place");
						InContext.Expect(SeatTank->GetPosition().DistanceTo(SeatSnapshot.ModelPosition) < 0.01f,
							"the seat preview model stays in place");
						InContext.Expect(GarageVisual->GetNode()->getPosition().distance(GarageSnapshot.VisualPosition) < 0.01f,
							"the garage preview visual stays in place");
						InContext.Expect(SeatVisual->GetNode()->getPosition().distance(SeatSnapshot.VisualPosition) < 0.01f,
							"the seat preview visual stays in place");
					} }, []()
				{ return true; });
			Add("Menu: leaving removes the seat tint", [](TestContext&)
				{ GameContext::Get<InputManager>().SetSolo(); }, []()
				{ return !GameContext::Get<InputManager>().IsSlotTaken(1); });
			Add("Menu: free seat tank is dimmed again", [ExpectSeatOpacity](TestContext& InContext)
				{ ExpectSeatOpacity(InContext, 0.55f); }, []()
				{ return true; });
			Add("Menu: restores the input source", [PreviousInputSource](TestContext&)
				{
					GameContext::Get().SetInputSource(*PreviousInputSource);
					GameContext::Get<InputManager>().AttachSource(); }, []()
				{ return true; });

			Add("Settings: opens from the menu", [](TestContext& InContext)
				{ Press(InContext, "MENU_SETTINGS"); }, []()
				{ return RunningScene<view::cocos::SettingsScene>() != nullptr; });
			{
				const StringsManager& Strings{ GameContext::Get<StringsManager>() };
				std::string Id(Strings.GetLanguageId().View());
				for (size_t Count = 0; Count < Strings.GetLanguages().Size(); ++Count)
				{
					Id = Strings.GetNextLanguageId(Id);
					AddLanguageStep(Id);
				}
			}

			auto SoundBefore{ std::make_shared<bool>(false) };
			Add("Settings: sound turns on and off", [SoundBefore](TestContext& InContext)
				{
			*SoundBefore = Settings().bSoundEnabled;
			Press(InContext, "SETTINGS_SOUND");
			InContext.Expect(Settings().bSoundEnabled != *SoundBefore, "the first press switches the sound");
			Press(InContext, "SETTINGS_SOUND"); }, [SoundBefore]()
				{ return Settings().bSoundEnabled == *SoundBefore && HasButton("SETTINGS_SOUND"); });

			auto FpsBefore{ std::make_shared<int>(0) };
			Add("Settings: the FPS limit goes through its options and back", [FpsBefore](TestContext& InContext)
				{
			*FpsBefore = Settings().FpsLimit;
			bool bChanged{ false };
			for (int Index = 0; Index < MaxFpsPresses; ++Index)
			{
				Press(InContext, "SETTINGS_FPS");
				bChanged = bChanged || Settings().FpsLimit != *FpsBefore;
				if (Settings().FpsLimit == *FpsBefore)
				{
					break;
				}
			}
			InContext.Expect(bChanged, "a press changes the limit");
			InContext.Expect(Settings().FpsLimit == *FpsBefore, "the options come back to the first one"); }, [FpsBefore]()
				{ return Settings().FpsLimit == *FpsBefore && HasButton("SETTINGS_FPS"); });

			AddDisplaySettingsSteps();
			AddTextSizeSteps();

			Add("Settings: back to the menu", [](TestContext& InContext)
				{ Press(InContext, "MENU_BACK"); }, OnMenu);
			Add("Menu: preview tanks refresh after settings", ExpectPreviewTanks, []()
				{ return true; });
			Add("Settings: open again", [](TestContext& InContext)
				{ Press(InContext, "MENU_SETTINGS"); }, []()
				{ return RunningScene<view::cocos::SettingsScene>() != nullptr; });
			Add("Settings: Esc goes back to the menu", [](TestContext&)
				{ PressKey(cocos2d::EventKeyboard::KeyCode::KEY_ESCAPE); }, OnMenu);

			Add("Upgrades: open from the menu", [](TestContext& InContext)
				{
			Profile().Coins = 0;
			Press(InContext, "MENU_UPGRADES"); }, []()
				{ return RunningScene<view::cocos::UpgradesScene>() != nullptr; });

			Add("Upgrades: nothing can be bought without coins", [](TestContext& InContext)
				{
			auto CurrentBuy{ FindButton(Text("UPGRADE_BUY")) };
			InContext.Expect(CurrentBuy != nullptr, "a buy button is shown");
			if (CurrentBuy)
			{
				InContext.Expect(!CurrentBuy->IsEnabled(), "it is disabled");
				CurrentBuy->Activate();
			}
			InContext.Expect(Profile().Upgrades.IsEmpty(), "nothing was bought"); }, []()
				{ return true; });

			Add("Upgrades: back, get coins, come back", [](TestContext& InContext)
				{ Press(InContext, "MENU_BACK"); }, OnMenu);
			Add("Upgrades: open again with coins", [](TestContext& InContext)
				{
			Profile().Coins = 1000;
			Press(InContext, "MENU_UPGRADES"); }, []()
				{ return RunningScene<view::cocos::UpgradesScene>() != nullptr; });

			Add("Upgrades: a purchase spends coins and raises the level", [](TestContext& InContext)
				{
			const auto& First{ GameContext::Get<UpgradeManager>().GetUpgrades().Front() };
			Press(InContext, "UPGRADE_BUY");
			InContext.ExpectEqual(GameContext::Get<UpgradeManager>().GetLevel(Profile(), First.Id.View()), 1, std::string(First.Id.View()) + " level");
			InContext.ExpectEqual(Profile().Coins, 1000 - First.BaseCost, "coins left"); }, []()
				{ return RunningScene<view::cocos::UpgradesScene>() && HasButton("MENU_BACK"); });

			Add("Upgrades: the phone's Back key goes back to the menu", [](TestContext&)
				{ PressKey(cocos2d::EventKeyboard::KeyCode::KEY_BACK); }, OnMenu);

			Add("Audio: a sound loads in the background and unloads with its handle", [](TestContext& InContext)
				{
			GSoundLoad.bAnswered = false;
			GSoundLoad.Handle.Reset();
			GameContext::Get<ResourceManager>().AcquireSoundAsync("sfx.pause", [](SoundHandle InHandle)
			{
				GSoundLoad.Handle = std::move(InHandle);
				GSoundLoad.bAnswered = true;
			});
			InContext.Expect(!GSoundLoad.bAnswered || !GSoundLoad.Handle, "the answer comes later"); }, []()
				{ return GSoundLoad.bAnswered; });
			Add("Audio: the loaded sound is held by the handle", [](TestContext& InContext)
				{
			const bool bHeld{ GameContext::Get<ResourceManager>().IsSoundLoaded("sfx.pause") };
			InContext.Expect(GSoundLoad.Handle ? bHeld : !bHeld, GSoundLoad.Handle ? "loaded while the handle lives" : "no audio device: the load failed cleanly");
			GSoundLoad.Handle.Reset();
			InContext.Expect(!GameContext::Get<ResourceManager>().IsSoundLoaded("sfx.pause"), "unloaded after the handle is released"); }, []()
				{ return true; });

			Add("Game: Continue starts a level", [](TestContext& InContext)
				{ Press(InContext, "MENU_PLAY"); }, OnGame);
			Add("Game: the loading screen left the level's tileset loaded", [](TestContext& InContext)
				{ InContext.Expect(GameContext::Get<ResourceManager>().IsAtlasLoaded(GameContext::Get<ResourceManifest>().GetTilesetAtlas("")), "the tileset atlas is held by the level"); }, []()
				{ return true; });
			Add("Game: Esc pauses the level", [](TestContext&)
				{ PressKey(cocos2d::EventKeyboard::KeyCode::KEY_ESCAPE); }, []()
				{ return cocos2d::Director::getInstance()->isPaused() && HasButton("PAUSE_RESUME"); });
			auto DirectionBefore{ std::make_shared<model::Vec2f>() };
			Add("Game: while paused, keys do not reach the tank", [DirectionBefore](TestContext& InContext)
				{
			auto Player{ GameContext::GetPlayer() };
			InContext.Expect(Player != nullptr, "the player's tank is there");
			*DirectionBefore = Player ? Player->GetDirection() : model::Vec2f();
			InContext.Expect(GameContext::Get<InputManager>().GetActiveContext() == model::InputContext::Menu, "the menu context is on top of gameplay");
			const bool bTurnRight{ DirectionBefore->X <= 0.5f };
			PressKey(bTurnRight ? cocos2d::EventKeyboard::KeyCode::KEY_RIGHT_ARROW : cocos2d::EventKeyboard::KeyCode::KEY_LEFT_ARROW); }, []()
				{ return HasButton("PAUSE_OPTIONS"); });
			Add("Game: Options open over the paused level", [](TestContext& InContext)
				{ Press(InContext, "PAUSE_OPTIONS"); }, []()
				{ return cocos2d::Director::getInstance()->isPaused() && HasButton("SETTINGS_EFFECTS_VOLUME") && !HasButton("PAUSE_RESUME"); });
			Add("Game: settings work over the level", [](TestContext& InContext)
				{
			const int VolumeBefore{ Settings().EffectsVolume };
			Press(InContext, "SETTINGS_EFFECTS_VOLUME");
			InContext.Expect(Settings().EffectsVolume != VolumeBefore, "the volume changes while paused");
			InContext.Expect(FindButton(Text("SETTINGS_EFFECTS_VOLUME") + ": " + std::to_string(Settings().EffectsVolume)) != nullptr, "its caption follows at once");
			const int32 StyleBefore{ Settings().ArtStyle };
			const ETextureQuality TexturesBefore{ GetTextureQuality() };
			for (int Step = 0; Step < ArtStyleCount; ++Step)
			{
				Press(InContext, "SETTINGS_ART_STYLE");
				InContext.Expect(GameContext::Get<ResourceManager>().IsSmoothPixels() == GetArtStyleDef(Settings().ArtStyle).bSmooth, "smoothing switches while paused");
				InContext.Expect(GetTextureQuality() == TexturesBefore, "the texture set waits for the level to end");
			}
			InContext.ExpectEqual(Settings().ArtStyle, StyleBefore, "the style comes back");
			while (Settings().EffectsVolume != VolumeBefore)
			{
				Press(InContext, "SETTINGS_EFFECTS_VOLUME");
			} }, []()
				{ return true; });
			Add("Game: Esc closes the options back to the pause menu", [](TestContext&)
				{ PressKey(cocos2d::EventKeyboard::KeyCode::KEY_ESCAPE); }, []()
				{ return cocos2d::Director::getInstance()->isPaused() && HasButton("PAUSE_RESUME") && !HasButton("SETTINGS_EFFECTS_VOLUME"); });
			Add("Game: Resume continues it", [](TestContext& InContext)
				{ Press(InContext, "PAUSE_RESUME"); }, []()
				{ return !cocos2d::Director::getInstance()->isPaused() && !view::cocos::widgets::Overlay::IsShown(); });
			Add("Game: the key pressed during the pause did not turn the tank", [DirectionBefore](TestContext& InContext)
				{
			auto Player{ GameContext::GetPlayer() };
			InContext.Expect(Player && Player->GetDirection() == *DirectionBefore, "the tank faces where it did before the pause");
			InContext.Expect(GameContext::Get<InputManager>().GetActiveContext() == model::InputContext::Gameplay, "gameplay input is back on top"); }, []()
				{ return true; });

			Add("Game: the result screen appears when the tank is destroyed", [](TestContext& InContext)
				{
			auto Player{ GameContext::GetPlayer() };
			InContext.Expect(Player != nullptr, "the player's tank is there");
			if (Player)
			{
				Player->GetBuffs().Remove("shield");
				Player->RefreshStats();
				Player->ApplyDamage(10000, ETeam::Enemy);
			} }, []()
				{ return view::cocos::widgets::Overlay::IsShown() && HasButton("RESULT_RETRY"); });
			Add("Game: the result screen leads back to the menu", [](TestContext& InContext)
				{ Press(InContext, "PAUSE_MENU"); }, OnMenu);

			Add("Game: a level can be left from the pause menu", [](TestContext& InContext)
				{ Press(InContext, "MENU_PLAY"); }, OnGame);
			Add("Game: the phone's Back key pauses", [](TestContext&)
				{ PressKey(cocos2d::EventKeyboard::KeyCode::KEY_BACK); }, []()
				{ return cocos2d::Director::getInstance()->isPaused() && HasButton("PAUSE_RESUME"); });
			Add("Game: and Back again resumes", [](TestContext&)
				{ PressKey(cocos2d::EventKeyboard::KeyCode::KEY_BACK); }, []()
				{ return !cocos2d::Director::getInstance()->isPaused() && !view::cocos::widgets::Overlay::IsShown(); });
			Add("Game: pause again", [](TestContext&)
				{ PressKey(cocos2d::EventKeyboard::KeyCode::KEY_ESCAPE); }, []()
				{ return cocos2d::Director::getInstance()->isPaused() && HasButton("PAUSE_MENU"); });
			Add("Game: leave confirmation opens", [](TestContext& InContext)
				{ Press(InContext, "PAUSE_MENU"); }, []()
				{ return HasButton("YES") && HasButton("NO"); });
			Add("Game: main menu from the pause", [](TestContext& InContext)
				{ Press(InContext, "YES"); }, []()
				{ return RunningScene<view::cocos::MenuScene>() && !cocos2d::Director::getInstance()->isPaused(); });

			Add("Editor: the custom submenu opens", [](TestContext& InContext)
				{ Press(InContext, "MENU_CUSTOM"); }, []()
				{ return HasButton("MENU_EDITOR"); });
			Add("Editor: opens from the menu", [](TestContext& InContext)
				{ Press(InContext, "MENU_EDITOR"); }, []()
				{ return RunningScene<view::cocos::EditorScene>() != nullptr; });
			AddEditorSteps();
			Add("Editor: back to the menu", [](TestContext& InContext)
				{ Press(InContext, "MENU_BACK"); }, OnMenu);

			Add("Menu: the custom submenu opens", [](TestContext& InContext)
				{ Press(InContext, "MENU_CUSTOM"); }, []()
				{ return HasButton("MENU_CUSTOM_LEVEL"); });
			Add("Menu: the custom level starts", [](TestContext& InContext)
				{ Press(InContext, "MENU_CUSTOM_LEVEL"); }, OnGame);
			Add("Menu: and can be left", [](TestContext&)
				{ PressKey(cocos2d::EventKeyboard::KeyCode::KEY_ESCAPE); }, []()
				{ return cocos2d::Director::getInstance()->isPaused() && HasButton("PAUSE_MENU"); });
			Add("Menu: leave confirmation opens", [](TestContext& InContext)
				{ Press(InContext, "PAUSE_MENU"); }, []()
				{ return HasButton("YES") && HasButton("NO"); });
			Add("Menu: back in the menu", [](TestContext& InContext)
				{ Press(InContext, "YES"); }, []()
				{ return RunningScene<view::cocos::MenuScene>() && !cocos2d::Director::getInstance()->isPaused(); });

			AddMapScaleSceneStep(200, 2.0f);
			AddMapScaleSceneStep(0, 1.0f);
			AddMapScaleSceneStep(50, 1.0f);
			AddFrameRateSteps();
		}

		void Finish()
		{
			cocos2d::Director::getInstance()->getEventDispatcher()->removeEventListener(GRun.Listener);
			GRun.Listener = nullptr;
			auto CurrentOnDone{ GRun.OnDone };
			CurrentOnDone(GRun.Results);
		}

		void Record(const bool bInTimedOut)
		{
			const Step& CurrentStep{ GRun.Steps[GRun.Index] };
			TestResult Result;
			Result.Name = CurrentStep.Name;
			Result.Failures = GRun.Context->GetFailures();
			Result.Notes = GRun.Context->GetNotes();
			if (bInTimedOut)
			{
				Result.Failures.PushBack("the expected screen did not appear in time");
				if (!GRun.Detail.empty())
				{
					Result.Notes.PushBack(GRun.Detail);
				}
			}
			GRun.Detail.clear();
			Result.bPassed = Result.Failures.IsEmpty();
			GRun.Results.PushBack(Result);
		}

		void Tick()
		{
			if (GRun.Index >= GRun.Steps.Size())
			{
				Finish();
				return;
			}

			const Step& CurrentStep{ GRun.Steps[GRun.Index] };
			if (GRun.bActing)
			{
				GRun.Context.Reset(new TestContext(nullptr));
				CurrentStep.Run(*GRun.Context);
				GRun.bActing = false;
				GRun.StepStart = Clock::now();
				return;
			}

			const bool bDone{ CurrentStep.IsDone() };
			if (bDone || SecondsSince(GRun.StepStart) > TimeoutSeconds)
			{
				Record(!bDone);
				++GRun.Index;
				GRun.bActing = true;
				if (!bDone)
				{
					// The screens after a failed step are unknown: stop here rather than report a chain of failures.
					GRun.Index = GRun.Steps.Size();
				}
			}
		}
	}

	void RunMenuTests(const TFunction<void(const TArray<TestResult>&)>& InOnDone, const bool bInEditorOnly)
	{
		GRun = MenuRun();
		GCapacity = 0.0f;
		GRun.OnDone = InOnDone;
		BuildSteps(bInEditorOnly);

		// Ticks after every drawn frame: the scheduler stops while the game is paused, this event does not.
		GRun.Listener = cocos2d::Director::getInstance()->getEventDispatcher()->addCustomEventListener(
			cocos2d::Director::EVENT_AFTER_DRAW, [](cocos2d::EventCustom*)
			{ Tick(); });
	}

} // namespace tests
} // namespace game
