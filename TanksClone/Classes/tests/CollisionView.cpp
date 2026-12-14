// The only file that includes olcPixelGameEngine: its header brings in windows.h and OpenGL, which stay out of the rest of the game.
#define OLC_PGE_APPLICATION
#include "../../third_party/olcPixelGameEngine/olcPixelGameEngine.h"

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "Shlwapi.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "opengl32.lib")

#include "tests/CollisionView.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace game::tests
{
namespace
{
	class CollisionApp : public olc::PixelGameEngine
	{
	public:
		CollisionApp(const std::function<bool(float, CollisionFrame&)>& InNext, const std::function<void(CollisionKey, bool)>& InOnKey)
			: Next(InNext)
			, OnKey(InOnKey)
		{
			sAppName = "TanksClone - collision view";
		}

		bool OnUserCreate() override { return true; }

		bool OnUserUpdate(const float InSeconds) override
		{
			if (OnKey)
			{
				const std::pair<olc::Key, CollisionKey> Keys[] = { { olc::Key::UP, CollisionKey::Up }, { olc::Key::DOWN, CollisionKey::Down }, { olc::Key::LEFT, CollisionKey::Left }, { olc::Key::RIGHT, CollisionKey::Right },
					{ olc::Key::W, CollisionKey::W }, { olc::Key::A, CollisionKey::A }, { olc::Key::S, CollisionKey::S }, { olc::Key::D, CollisionKey::D }, { olc::Key::SPACE, CollisionKey::Space },
					{ olc::Key::Q, CollisionKey::Q }, { olc::Key::E, CollisionKey::E }, { olc::Key::TAB, CollisionKey::Tab }, { olc::Key::SHIFT, CollisionKey::Shift },
					{ olc::Key::K1, CollisionKey::One }, { olc::Key::K2, CollisionKey::Two }, { olc::Key::K3, CollisionKey::Three } };
				for (const auto& [Pressed, Mapped] : Keys)
				{
					const olc::HWButton State{ GetKey(Pressed) };
					if (State.bPressed)
					{
						OnKey(Mapped, true);
					}
					if (State.bReleased)
					{
						OnKey(Mapped, false);
					}
				}
			}
			if (GetKey(olc::Key::ESCAPE).bPressed || !Next(std::min(InSeconds, 0.1f), Frame))
			{
				return false;
			}
			Clear(olc::Pixel(24, 24, 28));
			const float Scale{ std::min(static_cast<float>(ScreenWidth()) / Frame.FieldWidth, static_cast<float>(ScreenHeight()) / Frame.FieldHeight) };
			const auto ToX = [Scale](const float InX)
			{ return static_cast<int>(std::lround(InX * Scale)); };
			const int Bottom{ ScreenHeight() };
			const auto ToY = [Scale, Bottom](const float InY)
			{ return Bottom - static_cast<int>(std::lround(InY * Scale)); };

			// Walls first, so tanks and shells show on top.
			for (const CollisionShape::Kind Order : { CollisionShape::Kind::Wall, CollisionShape::Kind::Pickup, CollisionShape::Kind::Enemy, CollisionShape::Kind::Player, CollisionShape::Kind::Shell })
			{
				for (const CollisionShape& Shape : Frame.Shapes)
				{
					if (Shape.Type != Order)
					{
						continue;
					}
					olc::Pixel Color{ olc::Pixel(150, 150, 150) };
					switch (Shape.Type)
					{
					case CollisionShape::Kind::Player:
						Color = olc::Pixel(80, 220, 80);
						break;
					case CollisionShape::Kind::Enemy:
						Color = olc::Pixel(230, 70, 70);
						break;
					case CollisionShape::Kind::Shell:
						Color = Shape.bOverWalls ? olc::Pixel(255, 60, 255) : olc::Pixel(255, 220, 60);
						break;
					case CollisionShape::Kind::Pickup:
						Color = olc::Pixel(80, 160, 255);
						break;
					default:
						Color = Shape.bUnbreakable ? olc::Pixel(200, 60, 60) : Color;
						break;
					}
					// The picture's size, dark: the box should wrap what the player sees.
					if (Shape.PictureWidth > 0.0f)
					{
						DrawRect(ToX(Shape.CenterX - Shape.PictureWidth * 0.5f), ToY(Shape.CenterY + Shape.PictureHeight * 0.5f),
							std::max(1, ToX(Shape.PictureWidth)), std::max(1, ToX(Shape.PictureHeight)), olc::Pixel(150, 150, 200));
					}
					// A wall is drawn by its standing cells: what is shot away is gone for the physics too.
					if (Shape.CellsPerSide > 0)
					{
						const float Cell{ Shape.Width / static_cast<float>(Shape.CellsPerSide) };
						for (int Row = 0; Row < Shape.CellsPerSide; ++Row)
						{
							for (int Column = 0; Column < Shape.CellsPerSide; ++Column)
							{
								if (Shape.Cells[static_cast<size_t>(Row * Shape.CellsPerSide + Column)] != 0)
								{
									const int CellLeft{ ToX(Shape.X + Column * Cell) };
									const int CellTop{ ToY(Shape.Y + (Row + 1) * Cell) };
									DrawRect(CellLeft, CellTop, std::max(1, ToX((Column + 1) * Cell) - ToX(Column * Cell) - 1), std::max(1, ToX((Row + 1) * Cell) - ToX(Row * Cell) - 1), Color);
								}
							}
						}
						continue;
					}
					const int Left{ ToX(Shape.X) };
					const int Top{ ToY(Shape.Y + Shape.Height) };
					const int Width{ std::max(1, ToX(Shape.Width)) };
					const int Height{ std::max(1, ToX(Shape.Height)) };
					DrawRect(Left, Top, Width, Height, Color);
					if (!Shape.Label.empty())
					{
						DrawString(Left, Top + Height + 2, Shape.Label, Color);
					}
					const int CenterX{ ToX(Shape.CenterX) };
					const int CenterY{ ToY(Shape.CenterY) };
					if (Shape.Type == CollisionShape::Kind::Shell || Shape.Type == CollisionShape::Kind::Player || Shape.Type == CollisionShape::Kind::Enemy)
					{
						DrawCircle(CenterX, CenterY, std::max(1, std::min(Width, Height) / 2), Color);
					}
					DrawLine(CenterX - 2, CenterY, CenterX + 2, CenterY, Color);
					DrawLine(CenterX, CenterY - 2, CenterX, CenterY + 2, Color);
					if (Shape.FacingX != 0.0f || Shape.FacingY != 0.0f)
					{
						const float Reach{ Shape.Width * 0.7f };
						DrawLine(CenterX, CenterY, ToX(Shape.CenterX + Shape.FacingX * Reach), ToY(Shape.CenterY + Shape.FacingY * Reach), Shape.bTurning ? olc::WHITE : Color);
						if (Shape.bTurning)
						{
							DrawString(Left, Top - 10, "turn", olc::WHITE);
						}
					}
				}
			}
			for (size_t Index = 1; Index < Frame.Path.size(); ++Index)
			{
				const auto& [FromX, FromY]{ Frame.Path[Index - 1] };
				const auto& [NextX, NextY]{ Frame.Path[Index] };
				DrawLine(ToX(FromX), ToY(FromY), ToX(NextX), ToY(NextY), olc::Pixel(60, 230, 230));
				FillCircle(ToX(NextX), ToY(NextY), 2, olc::Pixel(60, 230, 230));
			}
			DrawString(6, 4, Frame.Title, olc::WHITE);
			if (GetKey(olc::Key::F12).bPressed || ++Counter == 150)
			{
				SaveBitmap(Counter == 150 ? "collision_view.bmp" : "collision_view_f12.bmp");
			}
			return true;
		}

	private:
		/** Writes the screen as a 24-bit BMP: a picture to keep or to compare, whatever the window shows. */
		void SaveBitmap(const char* InPath)
		{
			const olc::Sprite* const Screen = GetDrawTarget();
			const int Width{ Screen->width };
			const int Height{ Screen->height };
			const int Row{ (Width * 3 + 3) & ~3 };
			const std::uint32_t Size{ static_cast<std::uint32_t>(54 + Row * Height) };
			std::vector<unsigned char> Data(Size, 0);
			Data[0] = 'B';
			Data[1] = 'M';
			const auto Put = [&Data](const int InAt, const std::uint32_t InValue)
			{ for (int Byte = 0; Byte < 4; ++Byte) { Data[InAt + Byte] = static_cast<unsigned char>((InValue >> (8 * Byte)) & 0xFF); } };
			Put(2, Size);
			Put(10, 54);
			Put(14, 40);
			Put(18, static_cast<std::uint32_t>(Width));
			Put(22, static_cast<std::uint32_t>(Height));
			Data[26] = 1;
			Data[28] = 24;
			for (int Y = 0; Y < Height; ++Y)
			{
				for (int X = 0; X < Width; ++X)
				{
					const olc::Pixel P{ Screen->GetPixel(X, Height - 1 - Y) };
					unsigned char* const At = &Data[54 + Y * Row + X * 3];
					At[0] = P.b;
					At[1] = P.g;
					At[2] = P.r;
				}
			}
			if (FILE* Out = std::fopen(InPath, "wb"))
			{
				std::fwrite(Data.data(), 1, Data.size(), Out);
				std::fclose(Out);
			}
		}

		std::function<bool(float, CollisionFrame&)> Next;
		std::function<void(CollisionKey, bool)> OnKey;
		CollisionFrame Frame;
		int Counter{ 0 };
	};
} // namespace

void ShowCollisions(const int InWidth, const int InHeight, const std::function<bool(float, CollisionFrame&)>& InNext, const std::function<void(CollisionKey, bool)>& InOnKey)
{
	CollisionApp App(InNext, InOnKey);
	if (App.Construct(InWidth, InHeight, 1, 1))
	{
		App.Start();
	}
}
} // namespace game::tests
