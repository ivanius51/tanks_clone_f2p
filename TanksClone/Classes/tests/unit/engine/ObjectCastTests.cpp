#include "tests/unit/engine/ObjectCastTests.h"
#include "tests/NodeOf.h"

#include "2d/CCNode.h"
#include "2d/CCScene.h"

#include "core/GameConstants.h"
#include "core/GameContext.h"
#include "core/ObjectCast.h"
#include "game/ObjectsFactory.h"
#include "game/ResourceManifest.h"
#include "game/objects/GameObject.h"
#include "game/objects/MovableObject.h"
#include "game/objects/PhysicsObject.h"
#include "game/objects/Vehicle.h"
#include "game/objects/Wall.h"
#include "scenes/MenuScene.h"
#include "scenes/SettingsScene.h"
#include "services/ResourceHolder.h"
#include "tests/framework/EngineSandbox.h"
#include "tests/framework/TestFramework.h"
#include "tests/unit/engine/UnitTestHelpers.h"
#include "ui/Widgets.h"
#include "view/cocos/CocosObjectVisual.h"
#include "viewmodel/GameObjectState.h"

namespace game::tests
{
void AddObjectCastTests(TestSuite& InSuite)
{
	InSuite.Add("ObjectCast: casts by the object type, without dynamic_cast", [](TestContext& InContext)
		{
			const ResourceHolder CurrentTileset({ GameContext::Get<ResourceManifest>().GetTilesetAtlas("field") });
			Vehicle* Player = CreateTank(InContext, PlayerTankPath());
			Wall* Brick = CreateWall(InContext, "configs/objects/spawnables/walls/brick.json", cocos2d::Vec2(TileSize / 2, TileSize / 2));
			if (!Player || !Brick)
			{
				return;
			}
			GameObjectState* PlayerObject = Player;
			GameObjectState* WallObject = Brick;
			const GameObjectState* ConstWallObject = Brick;
			InContext.Expect(ObjectCast<Vehicle>(PlayerObject) == Player, "a tank is a tank");
			InContext.Expect(ObjectCast<MovableObject>(PlayerObject) != nullptr, "a tank is movable");
			InContext.Expect(ObjectCast<PhysicsObject>(WallObject) != nullptr, "a wall is a physics object");
			InContext.Expect(ObjectCast<Vehicle>(WallObject) == nullptr, "a wall is not a tank");
			InContext.Expect(ObjectCast<MovableObject>(ConstWallObject) == nullptr, "a wall is not movable (const)");
			InContext.Expect(ObjectCast<Wall>(static_cast<GameObjectState*>(nullptr)) == nullptr, "nullptr stays nullptr");

			const THandle<GameObjectState> PlayerHandle(Player);
			const THandle<GameObjectState> WallHandle(Brick);
			const THandle<Vehicle> PlayerTankHandle = ObjectCast<Vehicle>(PlayerHandle);
			const THandle<Vehicle> WallTankHandle = ObjectCast<Vehicle>(WallHandle);
			InContext.Expect(PlayerTankHandle.Get() == Player, "a tank handle casts to a tank handle");
			InContext.Expect(WallTankHandle == nullptr, "a wall handle does not cast to a tank handle"); });

	InSuite.Add("SceneCast: casts the running scene by its kind tag", [](TestContext& InContext)
		{
			cocos2d::Scene* Settings = view::cocos::SettingsScene::create();
			cocos2d::Scene* Plain = cocos2d::Scene::create();
			InContext.Expect(view::cocos::SceneCast<view::cocos::SettingsScene>(Settings) == Settings, "a settings scene is a settings scene");
			InContext.Expect(view::cocos::SceneCast<view::cocos::MenuScene>(Settings) == nullptr, "a settings scene is not a menu scene");
			InContext.Expect(view::cocos::SceneCast<view::cocos::MenuScene>(Plain) == nullptr, "a plain (transition) scene is no game scene");
			InContext.Expect(view::cocos::SceneCast<view::cocos::MenuScene>(nullptr) == nullptr, "nullptr stays nullptr"); });

	InSuite.Add("Button::FromNode: finds buttons without dynamic_cast", [](TestContext& InContext)
		{
			auto CurrentButton = view::cocos::widgets::Button::create("ok", cocos2d::Size(100.0f, 30.0f), []() {});
			auto PlainNode = cocos2d::Node::create();
			InContext.Expect(view::cocos::widgets::Button::FromNode(CurrentButton) == CurrentButton, "a button is found");
			InContext.Expect(view::cocos::widgets::Button::FromNode(PlainNode) == nullptr, "a plain node is not a button");
			InContext.Expect(view::cocos::widgets::Button::FromNode(nullptr) == nullptr, "nullptr stays nullptr"); });

	InSuite.Add("ObjectsFactory: typed search looks only at the type asked for", [](TestContext& InContext)
		{
			Vehicle* Player = CreateTank(InContext, PlayerTankPath());
			if (!Player)
			{
				return;
			}
			InContext.Expect(GameContext::Get<ObjectsFactory>().FindObject<Vehicle>(PlayerName.View()) != nullptr, "the player is found as a tank");
			InContext.Expect(GameContext::Get<ObjectsFactory>().FindObject<Wall>(PlayerName.View()) == nullptr, "the player is not found as a wall");
			int TankCount = 0;
			GameContext::Get<ObjectsFactory>().ForEachObject<Vehicle>([&TankCount](Vehicle&) { ++TankCount; });
			InContext.Expect(TankCount >= 1, "ForEachObject<Tank> visits the tank"); });

	InSuite.Add("GameObjectState: visual mirrors position, rotation and visibility", [](TestContext& InContext)
		{
			class TestState final : public viewmodel::GameObjectState
			{
			public:
				bool Build() override { return true; }
			};

			THandle<TestState> State(new TestState());
			cocos2d::Node* Node = cocos2d::Sprite::create();
			GetSandbox(InContext)->addChild(Node);

			view::cocos::CocosObjectVisual Visual;
			Visual.Attach(Node);
			State->SetVisual(&Visual);

			State->SetPosition(model::Vec2f(120.0f, 240.0f));
			State->SetRotation(90.0f);
			InContext.ExpectNear(Node->getPositionX(), 120.0f, 0.01f, "node X matches state");
			InContext.ExpectNear(Node->getPositionY(), 240.0f, 0.01f, "node Y matches state");
			InContext.ExpectNear(Node->getRotation(), 90.0f, 0.01f, "node rotation matches state");

			Visual.SetVisible(false);
			InContext.Expect(!Node->isVisible(), "visual hides node");

			State->SetVisual(nullptr);
			Node->removeFromParent(); });

	InSuite.Add("GameObjectState: swapping visuals applies current model transform to the new node", [](TestContext& InContext)
		{
			class TestState final : public viewmodel::GameObjectState
			{
			public:
				bool Build() override { return true; }
			};

			THandle<TestState> State(new TestState());
			cocos2d::Node* FirstNode = cocos2d::Sprite::create();
			cocos2d::Node* SecondNode = cocos2d::Sprite::create();
			GetSandbox(InContext)->addChild(FirstNode);
			GetSandbox(InContext)->addChild(SecondNode);

			view::cocos::CocosObjectVisual FirstVisual;
			FirstVisual.Attach(FirstNode);
			State->SetVisual(&FirstVisual);
			State->SetPosition(model::Vec2f(64.0f, 96.0f));
			State->SetRotation(180.0f);

			view::cocos::CocosObjectVisual SecondVisual;
			SecondVisual.Attach(SecondNode);
			State->SetVisual(&SecondVisual);

			InContext.Expect(State->GetVisual() == &SecondVisual, "state points to new visual");
			InContext.ExpectNear(SecondNode->getPositionX(), 64.0f, 0.01f, "new node gets model X");
			InContext.ExpectNear(SecondNode->getPositionY(), 96.0f, 0.01f, "new node gets model Y");
			InContext.ExpectNear(SecondNode->getRotation(), 180.0f, 0.01f, "new node gets model rotation");

			State->SetVisual(nullptr);
			FirstNode->removeFromParent();
			SecondNode->removeFromParent(); });

	InSuite.Add("GameObject: removing visual node from parent destroys object and unregisters from factory", [](TestContext& InContext)
		{
			Vehicle* CurrentTank = CreateTank(InContext, PlayerTankPath());
			if (!CurrentTank)
			{
				return;
			}
			cocos2d::Node* VisualNode = tests::NodeOf(*CurrentTank);
			InContext.Expect(VisualNode != nullptr, "tank has a visual node");
			InContext.Expect(GameContext::Get<ObjectsFactory>().FindObject<Vehicle>(PlayerName.View()) != nullptr, "tank is in factory");

			VisualNode->removeFromParent();

			InContext.Expect(CurrentTank->IsDestroying(), "removing node marks GameObjectState destroying");
			InContext.Expect(CurrentTank->GetVisual() == nullptr, "visual pointer cleared on detach");
			InContext.Expect(GameContext::Get<ObjectsFactory>().FindObject<Vehicle>(PlayerName.View()) == nullptr, "tank unregistered from factory"); });

	InSuite.Add("ObjectsFactory: UpdateAll skips objects whose visual node is not running", [](TestContext& InContext)
		{
			cocos2d::Node* DetachedParent = cocos2d::Node::create();
			DetachedParent->retain();

			Vehicle* OffscreenTank = GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(PlayerTankPath(), DetachedParent).Get();
			InContext.Expect(OffscreenTank != nullptr, "tank created under unattached parent");
			if (OffscreenTank)
			{
				OffscreenTank->SetPosition(model::Vec2f(100.0f, 100.0f));
				OffscreenTank->Move();
				GameContext::Get<ObjectsFactory>().UpdateAll(0.1f);
				InContext.ExpectNear(OffscreenTank->GetPosition().Y, 100.0f, 0.01f, "tank with non-running visual does not advance");
				OffscreenTank->Destroy();
			}
			DetachedParent->release(); });

	InSuite.Add("GameObjectState & CocosObjectVisual: transform sync, visual swap, and detachment lifecycle", [](TestContext& InContext)
		{
					class TestState final : public viewmodel::GameObjectState
					{
					public:
						bool Build() override { return true; }
					};

					THandle<TestState> State(new TestState());
					cocos2d::Node* FirstNode = cocos2d::Sprite::create();
					cocos2d::Node* SecondNode = cocos2d::Sprite::create();
					GetSandbox(InContext)->addChild(FirstNode);
					GetSandbox(InContext)->addChild(SecondNode);

					view::cocos::CocosObjectVisual FirstVisual;
					FirstVisual.Attach(FirstNode);
					State->SetVisual(&FirstVisual);
					State->SetPosition(model::Vec2f(120.0f, 240.0f));
					State->SetRotation(90.0f);

					InContext.ExpectNear(FirstNode->getPositionX(), 120.0f, 0.01f, "first node X matches model");
					InContext.ExpectNear(FirstNode->getPositionY(), 240.0f, 0.01f, "first node Y matches model");
					InContext.ExpectNear(FirstNode->getRotation(), 90.0f, 0.01f, "first node rotation matches model");

					// Swapping visuals copies current model transform to the new node
					view::cocos::CocosObjectVisual SecondVisual;
					SecondVisual.Attach(SecondNode);
					State->SetVisual(&SecondVisual);
					InContext.ExpectNear(SecondNode->getPositionX(), 120.0f, 0.01f, "second node receives model X");
					InContext.ExpectNear(SecondNode->getPositionY(), 240.0f, 0.01f, "second node receives model Y");
					InContext.ExpectNear(SecondNode->getRotation(), 90.0f, 0.01f, "second node receives model rotation");

					// Removing node detaches standalone GameObjectState without destroying it
					SecondNode->removeFromParent();
					InContext.Expect(State->GetVisual() == nullptr, "visual cleared when node exits scene");
					InContext.Expect(!State->IsDestroying(), "standalone GameObjectState survives visual detachment");
					InContext.ExpectNear(State->GetPosition().X, 120.0f, 0.01f, "model position preserved after detach");

					FirstNode->removeFromParent(); });

	InSuite.Add("GameObject & ObjectsFactory: node removal unregisters object and non-running visuals do not tick", [](TestContext& InContext)
		{
					Vehicle* CurrentTank = CreateTank(InContext, PlayerTankPath());
					if (!CurrentTank)
					{
						return;
					}
					cocos2d::Node* VisualNode = tests::NodeOf(*CurrentTank);
					InContext.Expect(GameContext::Get<ObjectsFactory>().FindObject<Vehicle>(PlayerName.View()) != nullptr, "tank registered in factory");

					VisualNode->removeFromParent();
					InContext.Expect(CurrentTank->IsDestroying(), "GameObject enters destroying state on visual detach");
					InContext.Expect(GameContext::Get<ObjectsFactory>().FindObject<Vehicle>(PlayerName.View()) == nullptr, "GameObject removed from factory");

					// Offscreen parent not attached to scene -> IsRunning() is false -> UpdateAll skips it
					cocos2d::Node* DetachedParent = cocos2d::Node::create();
					DetachedParent->retain();
					Vehicle* OffscreenTank = GameContext::Get<ObjectsFactory>().CreateFromConfig<Vehicle>(PlayerTankPath(), DetachedParent).Get();
					if (OffscreenTank)
					{
						OffscreenTank->SetPosition(model::Vec2f(100.0f, 100.0f));
						OffscreenTank->Move();
						GameContext::Get<ObjectsFactory>().UpdateAll(0.1f);
						InContext.ExpectNear(OffscreenTank->GetPosition().Y, 100.0f, 0.01f, "UpdateAll skips object with non-running visual");
						OffscreenTank->Destroy();
					}
					DetachedParent->release(); });
}
} // namespace game::tests
