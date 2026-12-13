#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/AiTests.h"
#include "model/ai/ShotSolver.h"

#include "core/GameConstants.h"
#include "core/JsonConfigNode.h"
#include "game/ai/AiQueries.h"
#include "game/ai/AiSettings.h"
#include "game/ai/AiSettingsLoader.h"
#include "tests/framework/TestFramework.h"

namespace game::tests
{
void AddAiTests(TestSuite& InSuite)
{
	InSuite.Add("AI: tank AI profiles come from configs/ai/tank_ai.json", [](TestContext& InContext)
		{
			const TankAiSettings Wander{ AiSettingsLoader::LoadTankAi(EAiType::Wander) };
			const TankAiSettings Hunter{ AiSettingsLoader::LoadTankAi(EAiType::Hunter) };
			InContext.ExpectNear(Wander.GetThinkIntervalMin(), 0.8f, 0.001f, "wander think interval min");
			InContext.ExpectNear(Wander.GetThinkIntervalMax(), 2.2f, 0.001f, "wander think interval max");
			InContext.ExpectNear(Wander.GetFocusOnPlayerChance(), 0.0f, 0.001f, "a wanderer never heads for the player");
			InContext.ExpectNear(Hunter.GetThinkIntervalMin(), 0.5f, 0.001f, "hunter think interval min");
			InContext.ExpectNear(Hunter.GetFocusOnPlayerChance(), 0.7f, 0.001f, "hunter focus");
			InContext.ExpectNear(Hunter.GetAimTolerance(), 0.45f * TileSize, 0.01f, "aim tolerance is given in tiles");
			InContext.Expect(Hunter.GetRandomFireRate() > 0.0f && Hunter.GetMaxTurnWait() > 0.0f && Hunter.GetCellCenterTolerance() > 0.0f,
				"every key of the profile is read"); });

	InSuite.Add("AI: player bot settings come from configs/ai/player_bot.json", [](TestContext& InContext)
		{
			const PlayerBotSettings Settings{ AiSettingsLoader::LoadPlayerBot() };
			InContext.ExpectNear(Settings.GetThinkInterval(), 0.25f, 0.001f, "think interval");
			InContext.ExpectNear(Settings.GetHoldDistance(), 7.0f * TileSize, 0.01f, "hold distance in tiles");
			InContext.ExpectNear(Settings.GetHomeHeight(), 3.0f * TileSize, 0.01f, "home rows in tiles");
			InContext.ExpectNear(Settings.GetFacingAlignment(), 0.9f, 0.001f, "facing alignment");
			InContext.Expect(Settings.GetStuckTime() > 0.0f && Settings.GetAbilityRange() > 0.0f && Settings.GetAimTolerance() > 0.0f,
				"every key is read"); });

	InSuite.Add("AI: settings keep their values in range", [](TestContext& InContext)
		{
			TankAiSettings Settings;
			Settings.SetThinkInterval(2.0f, 1.0f);
			InContext.ExpectNear(Settings.GetThinkIntervalMin(), 1.0f, 0.001f, "a swapped interval is ordered");
			InContext.ExpectNear(Settings.GetThinkIntervalMax(), 2.0f, 0.001f, "a swapped interval is ordered (max)");
			Settings.SetFocusOnPlayerChance(1.5f);
			InContext.ExpectNear(Settings.GetFocusOnPlayerChance(), 1.0f, 0.001f, "a chance is at most 1");
			Settings.SetRandomFireRate(-1.0f);
			InContext.ExpectNear(Settings.GetRandomFireRate(), 0.0f, 0.001f, "a rate is never negative");

			const auto Partial{ JsonConfigNode::Parse(R"({"think_interval":[0.1,0.3]})", "test") };
			const TankAiSettings FromPartial{ AiSettingsLoader::ReadTankAi(*Partial) };
			InContext.ExpectNear(FromPartial.GetThinkIntervalMax(), 0.3f, 0.001f, "present keys are read");
			InContext.ExpectNear(FromPartial.GetAimTolerance(), 0.0f, 0.001f, "missing keys give 0"); });

	InSuite.Add("AI: random moves are move commands only", [](TestContext& InContext)
		{
			bool bOnlyMoves{ true };
			for (int Index = 0; Index < 200; ++Index)
			{
				const ECommandType Move{ AiQueries::RandomMove() };
				bOnlyMoves = bOnlyMoves && (Move == ECommandType::MoveForward || Move == ECommandType::MoveBack
					|| Move == ECommandType::MoveLeft || Move == ECommandType::MoveRight);
			}
			InContext.Expect(bOnlyMoves, "200 random moves"); });

	InSuite.Add("AI: a shot is judged after the turn, the reload and the flight", [](TestContext& InContext)
		{
			model::ShotQuery Query;
			Query.Direction = model::Vec2f(0.0f, 1.0f);
			Query.Target = model::Vec2f(0.0f, 320.0f);
			Query.ShellSpeed = 640.0f;
			Query.HalfWidth = 30.0f;
			InContext.Expect(model::ShotSolver::Solve(Query).bHits, "a still target ahead");
			InContext.ExpectNear(model::ShotSolver::Solve(Query).Seconds, 0.5f, 0.001f, "flight time");
			Query.TargetVelocity = model::Vec2f(150.0f, 0.0f);
			InContext.Expect(!model::ShotSolver::Solve(Query).bHits, "a crossing target leaves the line");
			Query.Target = model::Vec2f(-75.0f, 320.0f);
			InContext.Expect(model::ShotSolver::Solve(Query).bHits, "led: it arrives in the line");
			Query.ReloadSeconds = 1.0f;
			InContext.Expect(!model::ShotSolver::Solve(Query).bHits, "too late after a long reload");
			Query.ReloadSeconds = 0.0f;
			Query.TargetVelocity = model::Vec2f();
			Query.Target = model::Vec2f(0.0f, -320.0f);
			InContext.Expect(!model::ShotSolver::Solve(Query).bHits, "a target behind");
			InContext.ExpectNear(model::ShotSolver::ImpactSeconds({ 0.0f, 0.0f }, 30.0f, { 0.0f, 320.0f }, { 0.0f, -640.0f }), 0.5f, 0.001f, "a shell coming");
			InContext.Expect(model::ShotSolver::ImpactSeconds({ 0.0f, 0.0f }, 30.0f, { 0.0f, 320.0f }, { 0.0f, 640.0f }) < 0.0f, "a shell leaving"); });

	InSuite.Add("AI: moves along the longer or the shorter axis", [](TestContext& InContext)
		{
			InContext.Expect(AiQueries::MoveAlongMajorAxis(model::Vec2f(10.0f, 2.0f)) == ECommandType::MoveRight, "major: right");
			InContext.Expect(AiQueries::MoveAlongMajorAxis(model::Vec2f(-1.0f, -5.0f)) == ECommandType::MoveBack, "major: down");
			InContext.Expect(AiQueries::MoveAlongMinorAxis(model::Vec2f(10.0f, 2.0f)) == ECommandType::MoveForward, "minor: up");
			InContext.Expect(AiQueries::MoveAlongMinorAxis(model::Vec2f(-1.0f, -5.0f)) == ECommandType::MoveLeft, "minor: left"); });
}
} // namespace game::tests
