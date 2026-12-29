#include "Stage.h"
#include "Lighting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <numbers>

// Coordinates are local to the building or to the axis of the entry lane.
// ShadeFace keeps a common screen-space light even on a rotated gate.
class OutpostPainter final
{
	public:
		OutpostPainter(ImDrawList* List, ImVec2 Position, double Size, double Angle = 0);

		void Bunker(double Time, bool LeftFlag);
		void Gate(double Time);
		void Reactor(double Time);

	protected:
		static ImU32 Color(int Rgb, int Alpha = 255);
		void Disk(double X, double Y, double R, int Light, int Dark);
		void Face(std::initializer_list<Vec> Shape, int Light, int Dark);
		void Flag(double Time, bool LeftFlag);
		void Plate(double X, double Y, double W, double H, double Cut, int Light, int Dark);
		ImVec2 Point(double X, double Y) const;
		void Stroke(double X, double Y, double U, double V, double Width, int Rgb, int Alpha = 255);

	private:
		ImDrawList* Canvas;
		ImVec2 Origin;
		double Scale;
		double C;
		double S;
		static constexpr int Edge = 0x081924;
		static constexpr int Ice = 0x79ffe1;
};

OutpostPainter::OutpostPainter(ImDrawList* List, ImVec2 Position, double Size, double Angle)
	: Canvas(List), Origin(Position), Scale(Size), C(std::cos(Angle)), S(std::sin(Angle))
{
}

void OutpostPainter::Bunker(double Time, bool LeftFlag)
{
	// The lower face is recessed around the ten life lamps painted by DrawField.
	Plate(0, 12, 100, 70, 10, 0x122634, 0x06101b);
	Plate(2, 14, 96, 65, 9, 0x7791a1, 0x182e40);
	Plate(4, 16, 92, 57, 8, 0x223e50, 0x101f2c);
	Plate(17, 14, 66, 45, 6, 0xc3d6d7, 0x435e70);
	Plate(19, 16, 62, 42, 5, 0x607b8a, 0x2a4357);
	Plate(6, 61, 88, 11, 4, 0x627b84, 0x304655);
	Plate(8, 62, 84, 9, 3, 0x081b24, 0x04111c);
	Stroke(17, 77, 83, 77, 2, Edge);

	for (int Side : {0, 1})
	{
		const double X = Side == 0 ? 3 : 73;
		Plate(X, 19, 24, 42, 5, Edge, 0x07131e);
		Plate(X + 1, 19, 22, 39, 5, 0xdde8e4, 0x4f6679);
		Plate(X + 3, 21, 18, 35, 4, 0x9db4bd, 0x395367);
		Plate(X + 5, 29, 14, 16, 2, 0x0a202f, 0x112834);
		Stroke(X + 6, 22, X + 16, 22, 1, 0xe6f4ee);

		for (int Slot = 0; Slot < 4; ++Slot)
		{
			const double Y = 31 + Slot * 3.5;
			Stroke(X + 7, Y, X + 17, Y, 1.6, 0x557282);
			Stroke(X + 7, Y - 0.6, X + 17, Y - 0.6, 0.6, 0xc4d3cd);
		}

		for (int Pin : {6, 18})
		{
			Disk(X + Pin, 25.6, 1.45, 0x172e3b, Edge);
			Disk(X + Pin, 25.3, 0.9, 0xd4e1da, 0x485965);
		}

		Stroke(X + 7, 50, X + 17, 50, 5, Edge);
		Stroke(X + 8, 50, X + 16, 50, 2.25, Ice);

		for (int Stripe = 0; Stripe < 3; ++Stripe)
		{
			const double Left = X + 7 + Stripe * 5;
			Face({{Left, 73}, {Left + 3, 73}, {Left + 1, 77}, {Left - 2, 77}}, 0xffde79, 0xe59735);
		}
	}

	Stroke(36, 75.5, 64, 75.5, 2.5, 0x253d4d);
	Stroke(42, 75.5, 58, 75.5, 1.2, 0xb7c9c8);
	OutpostPainter Core(Canvas, Point(50, 38), Scale);
	Core.Reactor(Time);
	Flag(Time, LeftFlag);
}

void OutpostPainter::Gate(double Time)
{
	Plate(-11, -15, 21, 30, 4, Edge, 0x08111b);
	Plate(-9, -12, 16, 24, 2, 0x543840, 0x241d2c);

	for (int Side : {-1, 1})
	{
		const double Y = Side * 13.0;
		Plate(-10, Y - 4, 21, 8, 2.6, 0x102634, Edge);
		Plate(-9, Y - 3.2, 19, 5.8, 2, 0xb0bec2, 0x3b5368);
		Stroke(-5, Y, 6, Y, 3, Edge);
		Stroke(-5, Y, 6, Y, 1.8, 0xfb4137);
		Stroke(-5, Y, 0, Y, 0.8, 0xffbb75);
		Disk(-6, Y, 2.1, 0xff6a50, 0xa51621);
		Disk(-6.3, Y - 0.3, 1, 0xffefb2, 0xff5d39);
	}

	for (int Index = 0; Index < 2; ++Index)
	{
		const double X = Index * 7.0 - 6;
		const double Pulse = 0.5 + 0.5 * std::sin(Time * 5.6 - Index * 1.6);
		const int Alpha = static_cast<int>(100 + 155 * Pulse);

		for (int Side : {-1, 1})
		{
			Stroke(X, Side * 5.2, X + 4.6, 0, 4.6, 0xd83234);
			Stroke(X, Side * 5.2, X + 4.6, 0, 1.65, 0xffdeb2, Alpha);
		}
	}
}

void OutpostPainter::Reactor(double Time)
{
	Disk(0, 1.7, 22, 0x172632, 0x0b1722);
	Disk(0, 0, 21.4, 0xf0f4eb, 0x475c71);
	Disk(0, 0, 19, 0x465d6d, 0x152b38);
	Disk(0, 0, 17.1, 0x0a323a, 0x071b28);

	for (int Index = 0; Index < 8; ++Index)
	{
		const double Angle = Index * std::numbers::pi / 4;
		const int Alpha = static_cast<int>(193 + 55 * std::cos(Time * 2.6 - Angle));
		Canvas->PathArcTo(Origin,
			static_cast<float>(15.7 * Scale),
			static_cast<float>(Angle + 0.07),
			static_cast<float>(Angle + 0.71),
			8);
		Canvas->PathStroke(Color(Ice, Alpha), static_cast<float>(2.3 * Scale));
	}

	Disk(0, 0, 13.1, 0x149887, 0x073142);
	Face({{0, -11}, {9, -7}, {8, 2}, {5, 7}, {0, 11}, {-5, 7}, {-8, 2}, {-9, -7}}, 0xeefff9, 0x7ee8d1);
	Face({{0, -8}, {6.5, -5.5}, {5.6, 1.7}, {0, 8}, {-5.6, 1.7}, {-6.5, -5.5}}, 0x11475b, 0x061e30);
	Face({{0, -8}, {6.5, -5.5}, {5.6, 1.7}, {0, 8}}, 0x21c8b2, 0x10726f);
	Stroke(-2, -2, 0, -4, 1.25, Ice);
	Stroke(0, -4, 2, -2, 1.25, Ice);
	Stroke(0, -3, 0, 3, 1.4, Ice);
}

ImU32 OutpostPainter::Color(int Rgb, int Alpha)
{
	return IM_COL32((Rgb >> 16) & 255, (Rgb >> 8) & 255, Rgb & 255, Alpha);
}

void OutpostPainter::Disk(double X, double Y, double R, int Light, int Dark)
{
	const ImVec2 Center = Point(X, Y);
	const int First = Canvas->VtxBuffer.Size;
	Canvas->AddCircleFilled(Center, static_cast<float>(Scale * R), Color(Light));
	ShadeFace(Canvas, Scale, First, Center, R, Light, Dark);
}

void OutpostPainter::Face(std::initializer_list<Vec> Shape, int Light, int Dark)
{
	if (Shape.size() < 3 || Shape.size() > 8)
	{
		return;
	}

	std::array<ImVec2, 8> Corners{};
	int Count = 0;
	Vec Center{};

	for (const Vec Position : Shape)
	{
		Corners[Count++] = Point(Position.X, Position.Y);
		Center.X += Position.X;
		Center.Y += Position.Y;
	}

	Center.X /= Count;
	Center.Y /= Count;
	const int First = Canvas->VtxBuffer.Size;
	Canvas->AddConvexPolyFilled(Corners.data(), Count, Color(Light));
	const double Radius = std::hypot(Shape.begin()->X - Center.X, Shape.begin()->Y - Center.Y);
	ShadeFace(Canvas, Scale, First, Point(Center.X, Center.Y), Radius, Light, Dark);
}

void OutpostPainter::Flag(double Time, bool LeftFlag)
{
	Plate(101, 74, LeftFlag ? 16 : 20, 7, 2, Edge, 0x0b1928);
	Plate(103, 74, LeftFlag ? 12 : 16, 5, 2, 0x708696, 0x253c50);
	Stroke(111, 2, 111, 76, 4.6, Edge);
	Stroke(110.5, 2, 110.5, 76, 1.9, 0xb1cad0);
	Stroke(110.3, 15, 110.3, 59, 0.8, 0xebfffa);
	const double Wave = Time * 4.1;
	const double Fold = 1.15 * std::sin(Wave);
	const double Tip = 2 * std::sin(Wave - 1.6);

	// Penta places the mast at x = 713. Keep it anchored and fly the cloth inwards.
	if (LeftFlag)
	{
		Face({{111, 1}, {111, 13}, {104, 10 + Fold}, {104, 3 + Fold}}, 0xffed98, 0xf39e32);
		Face({{104, 3 + Fold}, {104, 10 + Fold}, {96, 6 + Tip}}, 0xffba4b, 0xc7611e);
		Stroke(110, 1.5, 104, 3 + Fold, 0.9, 0xfff1b2);
	}
	else
	{
		Face({{111, 1}, {118, 3 + Fold}, {118, 10 + Fold}, {111, 13}}, 0xffed98, 0xf39e32);
		Face({{118, 3 + Fold}, {126, 6 + Tip}, {118, 10 + Fold}}, 0xffba4b, 0xc7611e);
		Stroke(112, 1.5, 118, 3 + Fold, 0.9, 0xfff1b2);
	}

	Disk(111, 2, 1.8, 0xfff1ab, 0xd07c25);
}

void OutpostPainter::Plate(double X, double Y, double W, double H, double Cut, int Light, int Dark)
{
	Face({{X + Cut, Y},
			 {X + W - Cut, Y},
			 {X + W, Y + Cut},
			 {X + W, Y + H - Cut},
			 {X + W - Cut, Y + H},
			 {X + Cut, Y + H},
			 {X, Y + H - Cut},
			 {X, Y + Cut}},
		Light,
		Dark);
}

ImVec2 OutpostPainter::Point(double X, double Y) const
{
	return ImVec2(
		static_cast<float>(Origin.x + (X * C - Y * S) * Scale), static_cast<float>(Origin.y + (X * S + Y * C) * Scale));
}

void OutpostPainter::Stroke(double X, double Y, double U, double V, double Width, int Rgb, int Alpha)
{
	Canvas->AddLine(Point(X, Y), Point(U, V), Color(Rgb, Alpha), static_cast<float>(Width * Scale));
}

void Stage::DrawOutpost(const Level& Map, double A, double B, double Factor, bool Preview)
{
	if (Map.Path.empty() || Factor <= 0.05)
	{
		return;
	}

	const Vec Start = Map.Path.front();
	const double BaseX = A + Map.Base.X * Factor;
	const double BaseY = B + Map.Base.Y * Factor;

	if (Preview)
	{
		const double EntryX = A + std::clamp(Start.X * Factor, 3.5, 720 * Factor - 3.5);
		const double EntryY = B + std::clamp(Start.Y * Factor, 3.5, 480 * Factor - 3.5);
		Disc(EntryX, EntryY, 3.25, Ink);
		Disc(EntryX, EntryY, 2.45, Coral);
		Box(BaseX, BaseY + 12 * Factor, 100 * Factor, 70 * Factor, Ink, 2);
		Box(BaseX + 2, BaseY + 12 * Factor + 1.5, 100 * Factor - 4, 70 * Factor - 3, Slate, 1.5);
		Disc(BaseX + 50 * Factor, BaseY + 47 * Factor, 4.25, Mint);
		Disc(BaseX + 50 * Factor, BaseY + 47 * Factor, 2, Ink);
		return;
	}

	double Heading = 0;
	double Segment = 0;

	for (const Vec Point : Map.Path)
	{
		if (Point.X != Start.X || Point.Y != Start.Y)
		{
			Segment = std::hypot(Point.Y - Start.Y, Point.X - Start.X);
			Heading = std::atan2(Point.Y - Start.Y, Point.X - Start.X);
			break;
		}
	}

	const bool FrontPage = Screen == Page::Home;
	const double Time = Screen == Page::Battle ? Game.DisplayTime() : Elapsed;
	const double Length = FrontPage ? 1.52 : 1.0;
	const double C = std::cos(Heading);
	const double S = std::sin(Heading);
	const double Width = (12 * std::abs(C) + 18 * std::abs(S)) * Length;
	const double Height = (12 * std::abs(S) + 18 * std::abs(C)) * Length;
	const double Right = (FrontPage ? 940 : 720) - Width;
	const double Bottom = (FrontPage ? 580 : 480) - Height;

	// Advance along a diagonal road before clamping. Only the drawing moves,
	// leaving the actual spawn point and the editor handles in map coordinates.
	const double OffsetX = std::clamp(Start.X, Width, Right) - Start.X;
	const double OffsetY = std::clamp(Start.Y, Height, Bottom) - Start.Y;
	const double AlongX = std::abs(C) > 0.01 ? OffsetX / C : 0;
	const double AlongY = std::abs(S) > 0.01 ? OffsetY / S : 0;
	const double Shift = std::clamp(std::max(AlongX, AlongY), 0.0, std::min(40.0, Segment));
	const double EntryX = std::clamp(Start.X + C * Shift, Width, Right);
	const double EntryY = std::clamp(Start.Y + S * Shift, Height, Bottom);
	OutpostPainter Entrance(Canvas, Pixel(A + EntryX * Factor, B + EntryY * Factor), Ratio * Factor * Length, Heading);
	Entrance.Gate(Time);

	if (FrontPage)
	{
		Glow(BaseX + 42 * Factor, BaseY + 48 * Factor, 37 * Factor, IM_COL32(43, 234, 201, 108));
		OutpostPainter Hub(Canvas, Pixel(BaseX + 42 * Factor, BaseY + 48 * Factor), Ratio * Factor * 1.36);
		Hub.Reactor(Time);
		return;
	}

	OutpostPainter Fort(Canvas, Pixel(BaseX, BaseY), Ratio * Factor);
	Fort.Bunker(Time, Map.Base.X + 126.5 > 720);
}
