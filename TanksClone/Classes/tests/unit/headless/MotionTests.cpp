#include "tests/unit/headless/MotionTests.h"

#include <cmath>

#include "model/render/BulletTrail.h"
#include "model/render/HullMotion.h"
#include "model/render/PointLights.h"
#include "model/render/ShadowCast.h"
#include "model/render/Shockwaves.h"
#include "model/replay/GhostTrack.h"
#include "model/render/ScreenShake.h"
#include "tests/framework/TestFramework.h"

namespace game::tests
{
namespace
{
	void Run(model::HullMotion& InOutMotion, const float InSeconds, const model::Vec2f& InVelocity, const float InStep = 1.0f / 60.0f)
	{
		for (float Time = 0.0f; Time < InSeconds - InStep * 0.5f; Time += InStep)
		{
			InOutMotion.Update(InStep, InVelocity);
		}
	}
}

void AddMotionTests(TestSuite& InSuite)
{
	InSuite.Add("HullMotion: a shot throws the body back against the shot, then it returns", [](TestContext& InContext)
		{
		for (const model::Vec2f Direction : { model::Vec2f(1.0f, 0.0f), model::Vec2f(-1.0f, 0.0f), model::Vec2f(0.0f, 1.0f), model::Vec2f(0.0f, -1.0f) })
		{
			model::HullMotion Motion;
			Motion.Kick(Direction);
			const model::Vec2f Offset{ Motion.GetOffset() };
			InContext.Expect(Offset.X * Direction.X + Offset.Y * Direction.Y < -0.05f, "pushed backwards");
			Run(Motion, 1.0f, model::Vec2f(0.0f, 0.0f));
			InContext.Expect(std::hypot(Motion.GetOffset().X, Motion.GetOffset().Y) < 0.001f, "back in place");
		} });

	InSuite.Add("HullMotion: setting off leaves the body behind, braking carries it forward", [](TestContext& InContext)
		{
		model::HullMotion Motion;
		Run(Motion, 0.05f, model::Vec2f(0.0f, 3.0f));
		InContext.Expect(Motion.GetOffset().Y < -0.02f, "behind while setting off");
		Run(Motion, 1.5f, model::Vec2f(0.0f, 3.0f));
		InContext.Expect(std::abs(Motion.GetOffset().Y) < 0.001f, "level at a steady speed");
		Run(Motion, 0.05f, model::Vec2f(0.0f, 0.0f));
		InContext.Expect(Motion.GetOffset().Y > 0.02f, "forward while braking"); });

	InSuite.Add("HullMotion: the same lean at 30 and 144 frames a second, and a jump is ignored", [](TestContext& InContext)
		{
		model::HullMotion Slow;
		model::HullMotion Fast;
		Run(Slow, 0.1f, model::Vec2f(3.0f, 0.0f), 1.0f / 30.0f);
		Run(Fast, 0.1f, model::Vec2f(3.0f, 0.0f), 1.0f / 140.0f);
		InContext.Expect(std::abs(Slow.GetOffset().X - Fast.GetOffset().X) < 0.005f, "frame rate does not change it");
		model::HullMotion Jumped;
		Jumped.Update(1.0f / 60.0f, model::Vec2f(500.0f, 0.0f));
		InContext.Expect(Jumped.GetOffset().X == 0.0f, "a teleport is not driving"); });

	InSuite.Add("ShadowCast: only the far side of a block casts, and nothing out of reach", [](TestContext& InContext)
		{
		TArray<model::ShadowQuad> Quads;
		model::AppendShadowQuads(model::Vec2f(0.0f, 5.0f), 100.0f, model::RectF(10.0f, 0.0f, 10.0f, 10.0f), Quads);
		InContext.Expect(Quads.Size() == 1, "one far edge for a light level with the block");
		InContext.Expect(!Quads.IsEmpty() && Quads[0].Points[0].X == 20.0f && Quads[0].Points[2].X > 100.0f, "from the far edge, away from the light");
		Quads.Clear();
		model::AppendShadowQuads(model::Vec2f(0.0f, 0.0f), 100.0f, model::RectF(10.0f, 10.0f, 10.0f, 10.0f), Quads);
		InContext.Expect(Quads.Size() == 2, "two far edges for a light at a corner");
		Quads.Clear();
		model::AppendShadowQuads(model::Vec2f(0.0f, 0.0f), 5.0f, model::RectF(10.0f, 10.0f, 10.0f, 10.0f), Quads);
		model::AppendShadowQuads(model::Vec2f(15.0f, 15.0f), 100.0f, model::RectF(10.0f, 10.0f, 10.0f, 10.0f), Quads);
		InContext.Expect(Quads.IsEmpty(), "out of reach or around the light"); });

	InSuite.Add("BulletTrail: keeps the last stretch of the way and starts over after a jump", [](TestContext& InContext)
		{
		model::BulletTrail Trail;
		for (int Index = 0; Index <= 10; ++Index)
		{
			Trail.Add(model::Vec2f(static_cast<float>(Index) * 10.0f, 0.0f), 25.0f, 50.0f);
		}
		InContext.Expect(Trail.GetPoints().Size() == 4 && Trail.GetPoints()[0].X == 100.0f, "newest first");
		InContext.Expect(std::abs(Trail.GetPoints()[3].X - 75.0f) < 0.001f, "cut at the length");
		Trail.Add(model::Vec2f(500.0f, 0.0f), 25.0f, 50.0f);
		InContext.Expect(Trail.GetPoints().Size() == 1, "a reused bullet starts over"); });

	InSuite.Add("Shockwaves: a ring spreads, weakens and goes", [](TestContext& InContext)
		{
		model::Shockwaves Waves;
		model::ShockwaveDef Def;
		Def.RadiusTiles = 2.0f;
		for (int Index = 0; Index < model::Shockwaves::MaxWaves + 2; ++Index)
		{
			Waves.Spawn(Def, model::Vec2f(0.0f, 0.0f));
		}
		InContext.Expect(Waves.GetCount() == model::Shockwaves::MaxWaves, "no more than the slots");
		Waves.Tick(Def.Life * 0.5f);
		InContext.Expect(Waves.Get(0).GetRadiusTiles() > 1.0f && Waves.Get(0).GetPushTiles() < Def.PushTiles, "wider and weaker");
		Waves.Tick(Def.Life);
		InContext.Expect(Waves.GetCount() == 0, "gone"); });

	InSuite.Add("PointLights: a flash pushes shadows away from itself", [](TestContext& InContext)
		{
		model::PointLights Lights;
		model::PointLightDef Def;
		Def.RadiusTiles = 2.0f;
		Def.Intensity = 1.0f;
		Def.Life = 1.0f;
		Lights.Spawn(Def, model::Vec2f(0.0f, 0.0f), 100.0f);
		InContext.Expect(Lights.GetShadowPush(model::Vec2f(20.0f, 0.0f)).X > Lights.GetShadowPush(model::Vec2f(80.0f, 0.0f)).X, "stronger nearby");
		InContext.Expect(Lights.GetShadowPush(model::Vec2f(0.0f, -20.0f)).Y < 0.0f, "away from the flash");
		InContext.Expect(Lights.GetShadowPush(model::Vec2f(200.0f, 0.0f)).X == 0.0f, "not past its reach"); });

	InSuite.Add("GhostTrack: finds the place at a time and nothing outside the attempt", [](TestContext& InContext)
		{
		model::GhostTrack Track;
		for (int Index = 0; Index <= 100; ++Index)
		{
			Track.Add(static_cast<float>(Index) * 0.01f, model::Vec2f(static_cast<float>(Index), 0.0f));
		}
		const model::GhostSample* const Middle = Track.Find(0.5f);
		InContext.Expect(Middle && Middle->Position.X > 40.0f && Middle->Position.X <= 50.0f, "the sample at or just before the time");
		InContext.Expect(!Track.Find(-1.0f) && !Track.Find(5.0f), "nothing outside"); });

	InSuite.Add("ScreenShake: still at rest, stronger hits shake more, and it dies out", [](TestContext& InContext)
		{
		model::ScreenShake Weak;
		model::ScreenShake Strong;
		InContext.Expect(Weak.GetOffset().X == 0.0f && Weak.GetOffset().Y == 0.0f, "no shake at rest");
		Weak.Add(0.3f);
		Strong.Add(2.0f);
		InContext.Expect(Strong.GetTrauma() == 1.0f, "capped");
		Weak.Update(0.01f);
		Strong.Update(0.01f);
		InContext.Expect(std::hypot(Strong.GetOffset().X, Strong.GetOffset().Y) > std::hypot(Weak.GetOffset().X, Weak.GetOffset().Y), "stronger shakes more");
		Strong.Update(1.0f);
		InContext.Expect(Strong.GetTrauma() == 0.0f && Strong.GetOffset().X == 0.0f, "gone"); });
}
} // namespace game::tests
