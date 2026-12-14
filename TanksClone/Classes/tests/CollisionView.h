#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace game::tests
{
/** One thing to draw, in world units (y runs up). */
struct CollisionShape
{
	enum class Kind
	{
		Wall,
		Pickup,
		Player,
		Enemy,
		Shell
	};

	Kind Type{ Kind::Wall };
	// The collision box: lower left corner and size.
	float X{ 0.0f };
	float Y{ 0.0f };
	float Width{ 0.0f };
	float Height{ 0.0f };
	// The picture's size around the position (the center of the box).
	float PictureWidth{ 0.0f };
	float PictureHeight{ 0.0f };
	float CenterX{ 0.0f };
	float CenterY{ 0.0f };
	// The way it faces (a unit vector), 0 when it has none.
	float FacingX{ 0.0f };
	float FacingY{ 0.0f };
	// A wall: how many cells it has per side and which still stand (row by row from the bottom), 1 for standing.
	int CellsPerSide{ 0 };
	std::vector<unsigned char> Cells;
	// Turning: it cannot shoot; its facing line is drawn in white.
	bool bTurning{ false };
	// A wall no shot breaks: drawn red.
	bool bUnbreakable{ false };
	// A tank's kind, written under it.
	std::string Label;
	// A shell that flies over walls (mortar): drawn magenta.
	bool bOverWalls{ false };
};

/** What one screen shows. */
struct CollisionFrame
{
	float FieldWidth{ 1.0f };
	float FieldHeight{ 1.0f };
	std::string Title;
	std::vector<CollisionShape> Shapes;
	// The bot's path: x, y of the tank and then of every cell centre ahead.
	std::vector<std::pair<float, float>> Path;
};

/** The keys the window reports: the arrows and WASD for driving, space for the shot. */
enum class CollisionKey
{
	Up,
	Down,
	Left,
	Right,
	W,
	A,
	S,
	D,
	Space,
	Q,
	E,
	Tab,
	Shift,
	One,
	Two,
	Three
};

/**
 * A window (olcPixelGameEngine, kept in its own source file) that draws the collision boxes of a running level, circles for
 * shells and tanks, the picture's size as a dark outline and a cross on each position. Calls Next with the real seconds since
 * the last screen, on the window's thread, until it returns false or the window is closed.
 */
void ShowCollisions(int InWidth, int InHeight, const std::function<bool(float InSeconds, CollisionFrame& OutFrame)>& InNext, const std::function<void(CollisionKey, bool bPressed)>& InOnKey = nullptr);
} // namespace game::tests
