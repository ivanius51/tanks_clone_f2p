#pragma once

#include <map>
#include <string>

#include "model/base/JsonValue.h"
#include "model/base/MathTypes.h"
#include "model/combat/CommandType.h"
#include "templates/TContainers.h"

namespace game::model
{
class IConfigNode;
}

namespace game::model
{
enum class ScriptStepKind
{
	Wait,
	MoveTo,
	Face,
	Shoot,
	Caption,
	Until,
	SetHealth,
	Buff,
	Tactic,
	EndLevel,
	LockInput,
	UnlockInput,
	CameraZoom,
	CameraFocus,
	CameraMove,
	CameraReset,
	Command
};

/** One line of a level "script": what one actor does, or what the scene waits for. */
struct ScriptStep
{
	ScriptStepKind Kind{ ScriptStepKind::Wait };
	std::string Actor;
	float Seconds{ 0.0f };
	Vec2f Cell;
	bool bRelative{ false };
	std::string LineUpWith;
	float Gap{ 4.0f };
	std::string Target;
	int Shots{ 1 };
	float ShotInterval{ 0.5f };
	std::string Text;
	std::string Event;
	float Amount{ 1.0f };
	bool bWin{ true };
	/** Camera steps: true waits for the transition (Seconds) before the next step, false lets the script go on. */
	bool bBlocking{ true };
	/** Command steps: the simulation step the command is sent on, so a recorded game plays back exactly. */
	std::uint32_t Tick{ 0 };
	ECommandType Command{ ECommandType::Undefined };
};

/** A level's "script" block: actor names bound to spawn slots ("enemy#1"), then steps run in order. */
struct Script
{
	TMap<FPersistentString, std::string> Actors;
	TArray<ScriptStep> Steps;

	bool IsEmpty() const;
	static Script FromConfig(const IConfigNode& InNode);
	JsonValue ToJson() const;
};

/** What a script acts on; the game implements it over real tanks, tests over a fake. */
class IScriptWorld
{
public:
	virtual ~IScriptWorld() = default;
	virtual bool HasActor(const std::string& InActor) const = 0;
	virtual bool IsGone(const std::string& InActor) const = 0;
	virtual Vec2f GetCell(const std::string& InActor) const = 0;
	virtual bool IsAt(const std::string& InActor, const Vec2f& InCell) const = 0;
	virtual bool IsFacing(const std::string& InActor, const std::string& InTarget) const = 0;
	virtual bool HasEvent(const std::string& InEvent) const = 0;
	virtual void MoveTo(const std::string& InActor, const Vec2f& InCell) = 0;
	virtual void Face(const std::string& InActor, const std::string& InTarget) = 0;
	virtual void Shoot(const std::string& InActor) = 0;
	virtual void ShowCaption(const std::string& InText) = 0;
	virtual void StopActor(const std::string& InActor) = 0;
	virtual void SetHealth(const std::string& InActor, float InShare)
	{
		(void)InActor;
		(void)InShare;
	}
	virtual void ApplyBuff(const std::string& InActor, const std::string& InBuff)
	{
		(void)InActor;
		(void)InBuff;
	}
	virtual void SetTactic(const std::string& InActor, const std::string& InTactic)
	{
		(void)InActor;
		(void)InTactic;
	}
	virtual void EndLevel(bool bInWin) { (void)bInWin; }
	virtual void SetInputLocked(bool bInLocked) { (void)bInLocked; }
	virtual void CameraZoom(float InZoom, float InSeconds)
	{
		(void)InZoom;
		(void)InSeconds;
	}
	virtual void CameraFocus(const std::string& InActor, float InSeconds)
	{
		(void)InActor;
		(void)InSeconds;
	}
	virtual void CameraMove(const Vec2f& InCell, float InSeconds)
	{
		(void)InCell;
		(void)InSeconds;
	}
	virtual void CameraReset(float InSeconds) { (void)InSeconds; }
	virtual std::uint32_t GetTick() const { return 0; }
	virtual void SendCommand(const std::string& InActor, ECommandType InCommand)
	{
		(void)InActor;
		(void)InCommand;
	}
	virtual int GetCounter(const std::string& InName) const
	{
		(void)InName;
		return 0;
	}
	virtual bool IsPlayerInArea(const Vec2f& InOrigin, const Vec2f& InSize) const
	{
		(void)InOrigin;
		(void)InSize;
		return false;
	}
};

/** Runs a Script one step at a time. A step waits for its actor to spawn (up to ActorWaitTime) and is skipped once the actor is gone; move/face/until give up after their timeout. */
class ScriptPlayer
{
public:
	ScriptPlayer() = default;
	explicit ScriptPlayer(Script InScript);

	void Update(float InDelta, IScriptWorld& InWorld);
	bool IsRunning() const;
	std::size_t GetStepIndex() const;
	const Script& GetScript() const;

private:
	bool RunStep(const ScriptStep& InStep, float InDelta, IScriptWorld& InWorld);
	void NextStep();

	Script Current;
	std::size_t StepIndex{ 0 };
	float StepTime{ 0.0f };
	float ShotTimer{ 0.0f };
	int ShotsFired{ 0 };
	bool bMoveTargetSet{ false };
	Vec2f MoveTarget;
};
} // namespace game::model
