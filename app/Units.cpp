#include "Stage.h"
#include "Catalog.h"
#include "Lighting.h"
#include "Settings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <stdexcept>

// The platform receives light from the upper left of the board. Moving parts use
// local coordinates in stage pixels, with +X aligned to the projectile path.
class UnitPainter final
{
	public:
		UnitPainter(ImDrawList* List, ImVec2 Center, double Scale, double Degrees, int Opacity);

		void Draw(int Type, double Time, double Age, int Chamber, bool Fused = false);
		void DrawEnemy(int Type, double Time, bool Frozen);

		static void ProbeTowers(ImDrawList* Canvas);

	protected:
		void Accelerator(double Recoil);
		void Artillery(int Type, double Recoil);
		void Beam(double Recoil);
		void Carrier(double Age, int Chamber);
		void Deck(int Type);
		void Discharge(double Time);
		void Emitter(int Type, double Time);
		void Flash(double X, double Y, double Age);
		void Plasma(double Age);

		void Beetle(double Cycle);
		void Eye(double Cycle);
		void Fighter(bool Shuttle, double Cycle);
		void Helmet(double Cycle);
		void Mask(double Cycle);
		void Octopus(double Cycle);
		void Printer(double Cycle);
		void Star(double Cycle);

		void Blood(double X, double Y, double Length);
		void Fang(Vec Base, Vec Bend, Vec Tip, double Radius, int Light, int Dark);
		void Glare(double Side, double X, double Y, double Radius, int Light, int Dark);
		void Lens(double X, double Y, double Radius, double Cycle);
		void Shadow();
		static std::array<ImVec2, 24> ShadowRing();
		void Shell(std::initializer_list<Vec> Corners, int Light, int Dark, double Radius, double Side = 1);

		void Bolt(double X, double Y, double R);
		ImU32 Color(int Rgb, int Alpha = 255) const;
		void DiscAt(double X, double Y, double Radius, int Light, int Dark);
		void Panel(double Left, double Top, double Right, double Bottom, double Cut, int Light, int Dark);
		ImVec2 Point(double X, double Y) const;
		void Stroke(double X, double Y, double U, double V, double Width, int Rgb);
		void Tube(double From, double To, double Y, double Radius, int Top, int Bottom);

	private:
		ImDrawList* Canvas;
		ImVec2 Origin;
		double Scale;
		double C;
		double S;
		int Alpha;
		static constexpr int Black = 0x08151d;
};

UnitPainter::UnitPainter(ImDrawList* List, ImVec2 Center, double Scale, double Degrees, int Opacity)
	: Canvas(List), Origin(Center), Scale(Scale), C(std::cos(Degrees * std::numbers::pi / 180)),
	  S(std::sin(Degrees * std::numbers::pi / 180)), Alpha(Opacity)
{
}

void UnitPainter::Draw(int Type, double Time, double Age, int Chamber, bool Fused)
{
	// Bolts and cross braces stay aligned to the board, even on a fused tower.
	UnitPainter Platform(Canvas, Origin, Scale, 0, Alpha);
	Platform.Deck(Fused ? 15 : Type);

	if (Type == 2)
	{
		Carrier(Age, Chamber);
		return;
	}
	else if (Type == 3)
	{
		Platform.Discharge(Time);
		return;
	}

	const double Recoil = Age >= 0 && Age < 0.2 ? 2.9 * std::sin(std::numbers::pi * std::sqrt(Age / 0.2)) : 0;

	if (Type == 0 || Type == 12)
	{
		Artillery(Type, Recoil);
		Flash(Catalog::Get().Towers[Type].Muzzle - Recoil, 0, Age);
	}
	else if (Type == 1)
	{
		Beam(Recoil);
	}
	else if (Type == 13)
	{
		Plasma(Age);
	}
	else if (Type == 14)
	{
		Accelerator(Recoil);
	}
	else
	{
		Emitter(Type, Time);
	}
}

void UnitPainter::DrawEnemy(int Type, double Time, bool Frozen)
{
	if (Scale <= 0 || Alpha <= 0)
	{
		return;
	}

	const double Cycle = Time * 8.5 + Origin.y * 0.005;
	const int First = Canvas->VtxBuffer.Size;
	Shadow();

	switch (Type)
	{
		case 0:
		{
			Printer(Cycle);
			break;
		}
		case 1:
		{
			Beetle(Cycle);
			break;
		}
		case 2:
		{
			Mask(Cycle);
			break;
		}
		case 3:
		{
			Fighter(false, Cycle);
			break;
		}
		case 4:
		{
			Helmet(Cycle);
			break;
		}
		case 5:
		{
			Fighter(true, Cycle);
			break;
		}
		case 6:
		{
			Star(Cycle);
			break;
		}
		case 7:
		{
			Octopus(Cycle);
			break;
		}
		case 8:
		{
			Eye(Cycle);
			break;
		}
	}

	if (Frozen)
	{
		for (int I = First; I < Canvas->VtxBuffer.Size; ++I)
		{
			ImDrawVert& V = Canvas->VtxBuffer[I];
			const int L = ((V.col & 255) + 2 * ((V.col >> 8) & 255) + ((V.col >> 16) & 255)) / 4;
			V.col = (V.col & IM_COL32_A_MASK) | IM_COL32(L * 2 / 3, 44 + L * 4 / 5, 94 + L * 3 / 5, 0);
		}
	}
}

void UnitPainter::ProbeTowers(ImDrawList* Canvas)
{
	ImDrawList Mesh(Canvas->_Data);
	const ImVector<ImDrawVert>& Vertices = Mesh.VtxBuffer;
	const ImVec2 Center(96, 96);
	UnitPainter Front(&Mesh, Center, 2, 0, 255);
	UnitPainter Turned(&Mesh, Center, 2, 53, 255);

	// Compare an isolated deck with the first layer of each complete tower.
	// Also exercise the four receivers available on the purple combination deck.
	for (int Index = 0; Index < 16 + 4; ++Index)
	{
		Mesh._ResetForNewFrame();
		Mesh._SetPixelDensity(1.0f);
		const bool Fused = Index >= 16;
		const int Type = Fused ? Index - 16 : Index;
		Front.Deck(Fused ? 15 : Type);
		const int Base = Vertices.Size;
		Front.Draw(Type, 0, -1, 0, Fused);
		const int Next = Vertices.Size;
		Turned.Draw(Type, 0, -1, 0, Fused);

		if (Base == 0 || Vertices.Size - Next <= Base ||
			std::memcmp(Vertices.Data, Vertices.Data + Next, Base * sizeof(ImDrawVert)) != 0)
		{
			throw std::runtime_error("Tower deck moved with its receiver");
		}

		const int Count = Next - Base;
		const bool Same = Vertices.Size - Next == Count &&
			std::memcmp(Vertices.Data + Base, Vertices.Data + Next, Count * sizeof(ImDrawVert)) == 0;

		if ((Same && (Type < 3 || (Type >= 11 && Type <= 14))) || (!Same && Type == 3))
		{
			throw std::runtime_error("Unexpected receiver response to target direction");
		}
	}

	const BattleSettings& Options = Settings::Get();
	Mesh._ResetForNewFrame();
	Mesh._SetPixelDensity(1.0f);
	Front.Draw(3, 0, -1, 0);
	const int Count = Vertices.Size;

	if (std::abs(Options.TazerSpin) > std::numeric_limits<double>::epsilon())
	{
		Front.Draw(3, 45 / std::abs(Options.TazerSpin), -1, 0);
		bool Rotated = false;

		// Vertical ball motion alone cannot change the X coordinates.
		for (int I = 0; I < Count && I + Count < Vertices.Size; ++I)
		{
			if (std::abs(Vertices[I].pos.x - Vertices[I + Count].pos.x) > 1)
			{
				Rotated = true;
				break;
			}
		}

		if (!Rotated)
		{
			throw std::runtime_error("Tazer arms stopped when the target direction was constant");
		}
	}

	if (Options.TazerBounceHz > std::numeric_limits<double>::epsilon())
	{
		Front.Draw(3, 0.5 / Options.TazerBounceHz, -1, 0);
		const double Lift = Vertices[Count - 1].pos.y - Vertices.back().pos.y;

		if (std::abs(Lift - 2 * Options.TazerBounce) > 0.001)
		{
			throw std::runtime_error("Tazer ball did not reach its configured height");
		}
	}
}

void UnitPainter::Accelerator(double Recoil)
{
	Panel(-13, -9, 17, 9, 3, 0x333a56, Black);
	Tube(-10, Catalog::Get().Towers[14].Muzzle - Recoil, 0, 5.6, 0xa6a6c3, 0x241f37);

	for (int I = 0; I < 6; ++I)
	{
		const double X = I * 4.5 - Recoil;
		Tube(X, X + 2.1, 0, 6.3, 0xffe88e, 0x896427);
	}

	for (int Side : {-1, 1})
	{
		const double Y = Side * 8.2;
		Panel(-8, Y - 2, 14, Y + 2, 1, 0xb19af3, 0x553483);
		Stroke(-6, Y, 12, Y, 1, 0xffdfb9);
	}

	Panel(-13, -6, -2, 6, 2, 0xd3d9e1, 0x485164);
	DiscAt(-7, 0, 4, Black, Black);
	DiscAt(-7, 0, 3, 0xe8e8ff, 0x6938db);
}

void UnitPainter::Artillery(int Type, double Recoil)
{
	const bool Heavy = Type == 12;
	const double Front = Catalog::Get().Towers[Type].Muzzle - Recoil;

	if (Heavy)
	{
		Tube(-19, Front, 0, 1.6, 0xbbc7c9, 0x273138);
		Tube(-17, 14 - Recoil, 0, 4.1, 0x5b6268, 0x182432);
		Tube(14 - Recoil, 21 - Recoil, 0, 2.7, 0x65737b, 0x151c24);
		Stroke(-12, 0, 1, 0, 2.2, Black);
		Stroke(-10, -3, -10, 3, 1.6, 0x5ba5e3);
		Tube(-20, -17, 0, 5.3, 0x737f88, 0x222a31);
		Bolt(9 - Recoil, 0, 1.65);
		Bolt(17 - Recoil, 0, 1.2);
		return;
	}

	const double Width = 3.4;
	Tube(3, Front, 0, Width, 0xb9c9d5, 0x333e4a);
	Tube(6, Front - 10, 0, Width + 0.9, 0x7891a3, 0x202c34);
	Tube(Front - 5.5, Front, 0, Width + 0.8, 0x98b3c3, 0x243746);
	Stroke(Front - 0.3, -Width + 0.4, Front - 0.3, Width - 0.4, 1, Black);
	Stroke(Front - 4.6, -Width, Front - 4.6, Width, 1.4, 0x38aaed);

	Panel(-12, -10, 9, 10, 3, Black, Black);
	Panel(-11, -9, 7.8, 9, 2.2, 0xa4c5d8, 0x354655);
	Panel(-10, -8, 6.5, 8, 1.7, 0xd6dfe2, 0x5a707e);

	for (int I : {-1, 0, 1})
	{
		const double Y = I * 4.1;
		Stroke(-8, Y + 0.75, 2, Y + 0.75, 1, 0xc4d6e0);
		Stroke(-8, Y, 2, Y, 1.65, 0x132c3b);
	}

	Panel(4, -7, 7, 7, 0.8, 0x4abfff, 0x1561aa);
	Bolt(5.6, 4.7, 0.9);
	Bolt(5.6, -4.7, 0.9);
}

void UnitPainter::Beam(double Recoil)
{
	for (int Side : {-1, 1})
	{
		const double Y = Side * 5.5;
		Stroke(4, Y, 16, Y, 3.8, Black);
		Stroke(4, Y, 16, Y, 2, 0x90afa7);
		Stroke(16, Y, 20, Y * 0.36, 2.8, 0x233d3c);
		Stroke(16, Y, 20, Y * 0.36, 1.2, 0xb5d8cd);
	}

	Tube(4, 24.7 - Recoil * 0.3, 0, 2, 0x6afca0, 0x0da069);
	const double Lens = Catalog::Get().Towers[1].Muzzle;
	Stroke(9, 0, Lens, 0, 1.1, 0xc5ffcc);
	DiscAt(Lens, 0, 1.85, 0xf1ffe5, 0x18f579);
	Panel(-11, -10.6, 6, 10.6, 3, Black, Black);
	Panel(-10, -9.8, 5, 9.8, 2, 0x92ffc2, 0x12734d);
	Panel(-8.8, -8.1, 3.7, 8.1, 1.6, 0x3bed88, 0x0f8656);
	Stroke(-7, -5, -7, 5, 1.6, 0x104333);
	DiscAt(-0.7, 0, 3.6, 0x193c37, 0x38644f);
	DiscAt(-0.7, 0, 2.4, 0xffb380, 0xcf2e2a);
	Bolt(2, -6, 0.9);
	Bolt(2, 6, 0.9);
}

void UnitPainter::Carrier(double Age, int Chamber)
{
	// The four recesses share one armoured cassette. Render the missiles
	// first so the loading stroke passes underneath the front bulkhead.
	Panel(-12.5, -11.5, 9.4, 11.5, 2, 0x33434b, Black);
	const std::array<double, 4>& Ports = Settings::Get().RocketPorts;

	for (int I = 0; I < static_cast<int>(Ports.size()); ++I)
	{
		const double Y = Ports[I];
		const bool Fired = Chamber == I && Age >= 0;
		const double Phase = Fired ? std::clamp((Age - 0.19) / 0.27, 0.0, 1.0) : 1;
		const double Slide = 12 * (1 - Phase * Phase * (3 - 2 * Phase));
		const double X = 16.6 - Slide;
		Panel(1.5, Y - 2.75, 9.5, Y + 2.75, 0.8, Black, 0x293640);
		Stroke(4, Y, 8.5, Y, 0.95, 0x79858a);
		Panel(X - 12, Y - 2.35, X - 4.2, Y + 2.35, 0.4, 0xeff6ee, 0x8f9fa2);
		Stroke(X - 10.7, Y - 1.25, X - 4.6, Y - 1.25, 0.78, 0xffffff);
		Stroke(X - 10.7, Y + 1.79, X - 4.55, Y + 1.79, 0.6, 0x788588);
		Stroke(X - 9.45, Y - 2.2, X - 9.45, Y + 2.2, 0.5, 0x57696e);
		Stroke(X - 5.4, Y - 2.05, X - 5.4, Y + 2.05, 0.85, 0x912e20);
		Canvas->AddTriangleFilled(
			Point(X - 4.55, Y - 2.45), Point(X + 0.4, Y), Point(X - 4.55, Y + 2.45), Color(0x961815));
		Canvas->AddTriangleFilled(
			Point(X - 4.55, Y - 2.45), Point(X + 0.4, Y), Point(X - 4.55, Y + 0.6), Color(0xff4436));
		Stroke(X - 4.3, Y - 1.52, X - 2.6, Y - 0.82, 0.7, 0xffac84);

		if (Fired)
		{
			Flash(Catalog::Get().Towers[2].Muzzle, Y, Age);
		}
	}

	// Cast lip, ribbed cover, diagonal high-visibility band and status lamp.
	Panel(-12.6, -13.1, 5.8, 13.1, 2.6, 0x172024, Black);
	Panel(-11.6, -12.1, 4.9, 12.1, 2.2, 0xc8c895, 0x55583e);
	Panel(-10.6, -11, 0.8, 11, 1.3, 0xb6bb87, 0x666c50);
	Stroke(-10, -10.45, -0.65, -10.45, 0.65, 0xe1e4b8);
	Stroke(-10.2, -9.6, -10.2, 9.6, 0.62, 0x474f40);
	Stroke(-9.6, -0.15, -0.45, -0.15, 0.48, 0x525f44);
	Stroke(-9.6, 0.36, -0.45, 0.36, 0.44, 0xc9cc99);
	Panel(0.2, -12, 5.35, 12, 0.55, 0x363938, 0x22271d);

	for (int I = 0; I < 6; ++I)
	{
		const double Y = I * 3.9 - 11.8;
		const ImVec2 Stripe[] = {Point(0.75, Y), Point(4.95, Y + 1.9), Point(4.95, Y + 4), Point(0.75, Y + 2.1)};
		Canvas->AddConvexPolyFilled(Stripe, 4, Color(0xffca36));
	}

	for (int I = 0; I < 4; ++I)
	{
		const double Y = I * 2.2 - 8.45;
		Stroke(-8.6, Y + 0.75, -1.25, Y + 0.75, 0.7, 0xe2ddaf);
		Stroke(-8.6, Y, -1.25, Y, 1.26, 0x242e26);
	}

	Panel(-8.4, 2.1, -1.4, 9.1, 0.9, 0x2e3729, 0x121a19);
	const bool Loading = Age >= 0 && Age < 0.46;
	DiscAt(-4.9, 5.6, 2.35, Loading ? 0xffed97 : 0xdfff97, Loading ? 0xdf751a : 0x389836);
	DiscAt(-5.35, 5.05, 0.76, 0xffffdb, 0xffffff);
	Bolt(-9.5, 10, 0.75);
	Bolt(-9.5, -10, 0.75);
}

void UnitPainter::Deck(int Type)
{
	static constexpr int Light[] = {0x489eff,
		0x34f573,
		0xff5543,
		0xffdf4a,
		0x3c9e77,
		0xffcb39,
		0xde4432,
		0x39bd88,
		0xec5336,
		0xffb52e,
		0xffb52e,
		0xff6943,
		0x4c70b2,
		0xffbd31,
		0x8a84be,
		0xb888ff};
	static constexpr int Dark[] = {0x104bb0,
		0x0b875a,
		0xb31b26,
		0xce7913,
		0x123a35,
		0x553322,
		0x442e36,
		0x163d32,
		0x3f2635,
		0x5c3829,
		0x5c3829,
		0xb73217,
		0x101c46,
		0x814321,
		0x302249,
		0x50328e};
	Canvas->AddCircleFilled(ImVec2(Origin.x + static_cast<float>(Scale), Origin.y + static_cast<float>(Scale * 2.1)),
		static_cast<float>(Scale * 16.6),
		Color(0x020e16, 155));
	DiscAt(0, 0, 16.15, Black, Black);
	DiscAt(0, 0, 15.25, 0xd3dcd9, 0x384652);
	DiscAt(0, 0, 13.3, 0x192934, 0x0b141e);
	DiscAt(0, 0, 12.25, Light[Type], Dark[Type]);

	if (Type == 0 || Type == 3 || Type == 11 || Type == 12)
	{
		for (int Side : {-1, 1})
		{
			Stroke(-10, -10 * Side, 10, 10 * Side, 3.2, 0x182532);
			Stroke(-10, -10 * Side, 10, 10 * Side, 1.9, 0x8b9ba4);
			Bolt(-10, -10 * Side, 1.9);
			Bolt(10, 10 * Side, 1.9);
		}
	}
	else if (Scale >= 1.25)
	{
		for (int Side : {-1, 1})
		{
			Bolt(0, 14 * Side, 0.82);
			Bolt(14 * Side, 0, 0.82);
		}
	}
}

void UnitPainter::Discharge(double Time)
{
	const BattleSettings& Options = Settings::Get();
	const double Spin = Time * Options.TazerSpin * std::numbers::pi / 180;
	DiscAt(0, 0, 7.1, 0x222b3a, 0x121c26);

	for (int K = 0; K < 3; ++K)
	{
		const double Angle = Spin + 2 * K * std::numbers::pi / 3;
		const double X = std::cos(Angle);
		const double Y = std::sin(Angle);
		Stroke(11 * X, 11 * Y, 4 * X - 5 * Y, 4 * Y + 5 * X, 3.6, 0x465057);
		Stroke(11 * X, 11 * Y, 4 * X + 5 * Y, 4 * Y - 5 * X, 3.6, 0x9fa59c);
		Bolt(11 * X, 11 * Y, 1.6);
	}

	// The ball rises vertically while the three arms rotate beneath it.
	const double Phase = std::fmod(Time * Options.TazerBounceHz, 1.0);
	const double Lift = Options.TazerBounce * 4 * Phase * (1 - Phase);
	DiscAt(0, 0, 5.9, 0xffface, 0xd78c31);
	DiscAt(0, -Lift, 4.2, 0xfdfefe, 0x93c0d2);
	DiscAt(-1, -1 - Lift, 1.7, 0xffffff, 0xe1fdff);
}

void UnitPainter::Emitter(int Type, double Time)
{
	if (Type == 11)
	{
		DiscAt(0, 0, 5.4, 0xd9e0df, 0x26333a);

		for (int I : {-1, 1})
		{
			Stroke(1, 10 * I, 11.5, 0, 1.6, 0xe0e4df);
			Stroke(1, 10 * I, -3, 4 * I, 4, Black);
			Stroke(1, 10 * I, -3, 4 * I, 2.4, 0xdfeaed);
		}

		Canvas->AddBezierCubic(Point(2, -10.0),
			Point(-6.1, -6.8),
			Point(-6.1, 6.8),
			Point(2, 10.0),
			Color(0xb9d2dc),
			static_cast<float>(Scale * 3.2),
			14);
		Canvas->AddBezierCubic(Point(2, -10.0),
			Point(-4.8, -6.8),
			Point(-4.8, 6.8),
			Point(2, 10.0),
			Color(0xf7feff),
			static_cast<float>(Scale * 0.95),
			14);
		DiscAt(11.5, 0, 2.4, 0xffff87, 0xf58019);
		return;
	}

	DiscAt(0, 0, 10.7, Black, 0x192b34);

	if (Type == 4 || Type == 7)
	{
		DiscAt(0, 0, 9.8, 0x153334, 0x1a5442);
		const double T = Time * 1.75;

		for (int I = 0; I < 9; ++I)
		{
			const double R = T - I * 0.135;
			Canvas->AddTriangleFilled(Origin,
				Point(9.5 * std::cos(R - 0.16), 9.5 * std::sin(R - 0.16)),
				Point(9.5 * std::cos(R), 9.5 * std::sin(R)),
				Color(0x64ef8a, 205 - 22 * I));
		}

		for (int I : {3, 6, 9})
		{
			Canvas->AddCircle(
				Origin, static_cast<float>(Scale * I), Color(0x65ed8b), 24, static_cast<float>(0.72 * Scale));
		}

		Stroke(0, 0, 9 * std::cos(T), 9 * std::sin(T), 1.1, 0xd5ffb0);
	}
	else if (Type == 6 || Type == 8)
	{
		for (int I = 0; I < 3; ++I)
		{
			const double Phase = std::fmod(Time * 1.15 + I / 3.0, 1.0);
			Canvas->AddCircle(Origin,
				static_cast<float>(Scale * (2 + 8.3 * Phase)),
				Color(0xff5b49, static_cast<int>(255 - 155 * Phase)),
				24,
				static_cast<float>(1.45 * Scale));
		}

		DiscAt(0, 0, 2.9, 0xffb49e, 0xeb1313);
	}
	else if (Type == 15)
	{
		DiscAt(0, 0, 6.4, 0xf8eaff, 0x6a34ca);

		for (int I : {-1, 1})
		{
			Canvas->AddEllipse(Origin,
				ImVec2(static_cast<float>(12 * Scale), static_cast<float>(4.4 * Scale)),
				Color(0xe9efff),
				static_cast<float>(Time * I * 1.28 + I * 0.75),
				32,
				static_cast<float>(1.3 * Scale));
		}
	}
	else
	{
		const double R = Type == 5 ? 7.7 : 10.1;
		DiscAt(0, 0, R + 0.3, 0xffedab, 0xcc992d);

		for (int Arm = 0; Arm < 3; ++Arm)
		{
			const double T = Time * 0.91 + Arm * 2 * std::numbers::pi / 3;

			for (int I = 0; I <= 8; ++I)
			{
				const double Turn = T + I * std::numbers::pi / 24;
				Canvas->PathLineTo(Point(std::cos(Turn) * R, std::sin(Turn) * R));
			}

			Canvas->PathLineTo(Origin);
			Canvas->PathFillConvex(Color(0x372f29));
		}

		DiscAt(0, 0, 3.5, 0xffd435, 0xdd9529);
		Bolt(0, 0, 2.5);
	}

	if (Type == 6 || Type == 7 || Type == 10)
	{
		for (int Side : {-1, 1})
		{
			const double Start = Side * std::numbers::pi / 2;
			Canvas->PathArcTo(Origin,
				static_cast<float>(13 * Scale),
				static_cast<float>(Start - 1.25),
				static_cast<float>(Start + 1.3),
				20);
			Canvas->PathStroke(Color(0x65ff80), static_cast<float>(2 * Scale));
			Canvas->AddTriangleFilled(
				Point(-9 * Side, 4 * Side), Point(-16 * Side, 4 * Side), Point(-13 * Side, -2 * Side), Color(0x69ff83));
		}
	}
}

void UnitPainter::Flash(double X, double Y, double Age)
{
	const double Duration = Settings::Get().MuzzleDuration;

	if (Age < 0 || Age >= Duration)
	{
		return;
	}

	const double Energy = 1 - Age / Duration;
	Canvas->AddCircleFilled(Point(X, Y), static_cast<float>(Scale * 5 * Energy), Color(0xffb234, 112));
	Canvas->AddCircleFilled(Point(X, Y), static_cast<float>(Scale * 2.3 * Energy), Color(0xffffc2, 232));
}

void UnitPainter::Plasma(double Age)
{
	for (int Side : {-1, 1})
	{
		Stroke(-8, Side * 12, 20, 0, 4.2, Black);
		Stroke(-8, Side * 12, 20, 0, 2.2, 0x7b8488);
		Bolt(-8, 12 * Side, 2.4);
	}

	Stroke(-8, -12, -8, 12, 2.5, 0x3f4851);
	Tube(0, 23, 0, 2.4, 0x859095, 0x151c27);
	DiscAt(0, 0, 7, 0x363937, Black);
	DiscAt(0, 0, 5.8, 0xffffff, 0x596b7c);
	const double T = Age >= 0 && Age < 0.4 ? 1 - Age / 0.4 : 0;
	DiscAt(22, 0, 4 + 2 * T, 0xffcc72, 0xa93413);

	for (int Side : {-1, 1})
	{
		Stroke(20, 0, 25, Side * 8, 2.4, 0x6a3419);
		Stroke(21, 0, 25, Side * 7.5, 1.15, 0xff9844);
	}
}

void UnitPainter::Beetle(double Cycle)
{
	for (double I : {-1.0, 1.0})
	{
		for (int Leg = -1; Leg <= 1; ++Leg)
		{
			const double Swing = 1.35 * std::sin(Cycle * 1.9 + I * Leg * 2.1);
			const double Knee = Leg * 5.4 + Swing;
			const double Heel = Knee + 1.8 * Leg;
			Stroke(I * 4.1, Leg * 2.8, I * 8.1, Knee, 2.1, Black);
			Stroke(I * 4.1, Leg * 2.8, I * 8.1, Knee, 1.18, 0x985844);
			Fang({8.1 * I, Knee}, {11.3 * I, Heel - 1.35}, {10.35 * I, Heel + 2.53}, 1.2, 0xbb624b, 0x4c1326);
			DiscAt(I * 8.1, Knee, 0.81, 0xffbf81, 0x722431);
		}

		Fang({I * 2.8, 6.6}, {I * 5.8, 10.3}, {I * 0.8, 11.45}, 1.45, 0xffd3a4, 0x8b1024);
	}

	DiscAt(0, 5, 5.0, 0x551620, Black);
	DiscAt(0, 5.5, 4.3, 0x38202e, Black);
	DiscAt(0, -1.8, 7.46, Black, 0x280919);

	for (double I : {-1.0, 1.0})
	{
		Shell({{0.38, -8.55}, {3.35, -8.15}, {6.35, -5.1}, {6.95, -0.65}, {5.1, 3.25}, {0.4, 4.85}},
			0xff7252,
			0x67051b,
			1.5,
			I);
		Shell({{0.6, -8.1}, {3.15, -7.85}, {5.95, -4.86}, {5.7, -0.45}, {0.62, 4.0}}, 0xff2c2e, 0x9c001c, 1.15, I);
		Fang({3.1 * I, -6.7}, {5.3 * I, -5.6}, {5.45 * I, -2.2}, 0.68, 0xffca89, 0xff5441);
		DiscAt(I * 2.65, -2.2, 1.33, 0x400817, 0x190e1a);
		DiscAt(I * 4.47, 0.6, 0.75, 0x4c111c, 0x210814);
		Glare(I, 2.05, 6.55, 1.28, 0xfffd93, 0xff6408);
	}

	Blood(-1.53, 10.75, 0.96);
}

void UnitPainter::Eye(double Cycle)
{
	for (int I = -1; I <= 1; ++I)
	{
		const double End = I * 4.45 + std::sin(Cycle + I) * 1.29;
		Fang({-5, I * 3.2},
			{-10, I * 1.42 - std::cos(Cycle * 1.3 + I) * 2.56},
			{-12.1 + std::abs(I), End},
			1.57,
			0xff3447,
			0x6e0c26);
		DiscAt(-12.1 + std::abs(I), End, 0.38, 0xff987c, 0xee1333);
	}

	DiscAt(1, 0, 9.55, 0x5a1321, 0x270719);
	DiscAt(1, 0, 9.0, 0xff3644, 0x7e0b25);
	DiscAt(1, 0, 8.28, 0xff9688, 0x812539);
	DiscAt(1, 0, 7.66, 0xffffe7, 0xf1bbae);
	const double Look = 0.95 * std::sin(Cycle * 0.46);

	for (int I = 0; I < 11; ++I)
	{
		const double T = I * 2 * std::numbers::pi / 11 + 0.23 * std::sin(I * 2.13);
		const double X = std::cos(T);
		const double Y = std::sin(T);
		const double Depth = 5.2 + 0.92 * std::cos(I * 3.4);
		const double Curl = I % 3 == 0 ? -0.78 : 0.58;
		const Vec Fork{1 + 6.52 * X + Y * Curl, 6.52 * Y - X * Curl};
		Fang({1 + 7.9 * X, 7.9 * Y}, {1 + 6.94 * X + Y * Curl, 6.94 * Y - X * Curl}, Fork, 0.44, 0xe71823, 0xad1132);
		Fang(Fork,
			{1 + 6.25 * X, 6.25 * Y},
			{1 + Depth * X + Y * Curl * 0.41, Depth * Y - X * Curl * 0.41},
			0.28,
			0xe63830,
			0xab2241);

		if (Scale > 1.75 && I % 3 != 1)
		{
			Fang(Fork,
				{Fork.X - X * 0.84, Fork.Y - Y * 0.84},
				{1 + 5.41 * X + Y * Curl * 3.62, 5.41 * Y - X * Curl * 3.62},
				0.25,
				0xcf2438,
				0xaf3442);
		}
	}

	DiscAt(2.22, Look, 5.48, 0x2a071c, 0x620e26);
	DiscAt(2.22, Look, 4.86, 0xffb123, 0xdd0025);
	DiscAt(2.22, Look, 3.88, 0xffe964, 0xf43708);

	if (Scale > 1.8)
	{
		for (int I = 0; I < 18; ++I)
		{
			const double T = I * std::numbers::pi / 9;
			const double X = std::cos(T);
			const double Y = std::sin(T);
			const double Inner = I % 2 == 0 ? 2.35 : 3.06;
			Fang({2.22 + 4.43 * X, Look + 4.43 * Y},
				{2.22 + 3.8 * X, Look + 3.8 * Y},
				{2.22 + Inner * X, Look + Inner * Y},
				0.29,
				0xdf3a0a,
				0xffae0f);
		}
	}

	const double Width = 1.24 + 0.23 * std::cos(Cycle * 0.55);
	Shell({{2.2, Look - 4.7},
			  {2.2 + Width, Look - 1.45},
			  {2.2 + Width, Look + 1.45},
			  {2.2, Look + 4.7},
			  {2.2 - Width, Look + 1.45},
			  {2.2 - Width, Look - 1.45}},
		0x350619,
		0x0b0716,
		0.52);
	DiscAt(0.6, Look - 2.2, 1.12, 0xffffff, 0xffeeda);
	DiscAt(4.32, Look + 1.26, 0.55, 0xffc965, 0xffefdc);
	Blood(-2.45, 7.35, 2.95);
	Blood(-0.93, 8.5, 1.07);
}

void UnitPainter::Fighter(bool Shuttle, double Cycle)
{
	const double Sweep = Shuttle ? -6.8 : -1.5;
	const double Aft = Shuttle ? -8.05 : -7.2;
	const int Light = Shuttle ? 0xfff9df : 0xb2d7ec;
	const int Metal = Shuttle ? 0x949b9e : 0x455875;
	const int Stripe = Shuttle ? 0xff6329 : 0xc41234;
	const int Jet = Shuttle ? 0xff722a : 0x31c4ff;
	const double Flame = 0.92 * std::sin(Cycle * 3);
	Panel(-2.55, Aft - 1.1, 2.55, 8.6, 1.2, 0x334257, Black);

	for (double I : {-1.0, 1.0})
	{
		Shell({{0.4, -7.65}, {11.6, Sweep - 1.2}, {10.55, Sweep + 2.25}, {1.8, 9.15}}, Black, 0x070e1e, 1.0, I);
		Shell({{1, -6.8}, {10.7, Sweep - 0.45}, {9.97, Sweep + 1.8}, {1.7, 8.22}}, Light, Metal, 0.7, I);
		Shell({{2, -5.3}, {9.1, Sweep + 0.3}, {3.65, 3.32}}, 0x4e647a, 0x17253d, 0.38, I);
		Shell({{4.25, 4.4}, {9.65, Sweep + 0.63}, {9.15, Sweep + 2.18}, {3.55, 6.23}}, Stripe, 0x94122b, 0.4, I);
		const double X = I * (Shuttle ? 4.8 : 3.25);
		Fang({X, Aft}, {X, Aft - 1.6}, {X, Aft - 3.4 + Flame}, 1.28, Jet, Jet);
		Fang({X, Aft}, {X, Aft - 0.5}, {X, Aft - 1.88 + 0.42 * Flame}, 0.73, 0xffffe7, 0xffde9a);
		Panel(X - 1.78, Aft - 0.52, X + 1.78, -0.62, 0.7, Black, 0x192434);
		Panel(X - 1.32, Aft + 0.41, X + 1.32, -1.17, 0.74, Light, Metal);
		Panel(X - 0.85, Aft + 1.18, X + 0.85, Aft + 3.78, 0.34, 0x36455a, Black);
		Stroke(X - 0.66, Aft + 1.7, X + 0.66, Aft + 1.7, 0.65, Jet);

		if (Shuttle)
		{
			const double Edge = I * 9.48;
			Fang({Edge, -3.01}, {I * 8.59, 1.29}, {I * 6.62, 4.17}, 1.04, 0xffc241, 0xa82b1a);
			Panel(Edge - 1.34, -8.05, Edge + 1.34, -0.8, 0.87, Black, 0x253543);
			Panel(Edge - 0.92, -7.62, Edge + 0.92, -1.72, 0.62, Light, Metal);
			Stroke(Edge, -6.4, Edge, -3.85, 0.95, Stripe);
			DiscAt(Edge, -1.35, 0.71, 0xffba56, 0xff401f);
		}
		else
		{
			Shell({{3.68, -6.55}, {6.61, -9.24}, {5.89, -3.7}, {3.1, -0.3}}, 0x90b2c4, 0x142234, 0.5, I);
			Panel(8.7 * I - 0.88, -2.29, 8.7 * I + 0.88, 3.55, 0.47, 0x22354c, Black);
			DiscAt(8.7 * I, 3.14, 0.62, 0xffd87e, 0xff1531);
		}
	}

	Shell({{-1.7, -6.1}, {1.7, -6.1}, {3.92, 1.2}, {3.4, 6.45}, {0, 11.87}, {-3.4, 6.45}, {-3.92, 1.2}},
		Black,
		0x091322,
		1.34);
	Shell({{-1.17, -5.4}, {1.17, -5.4}, {3.31, 1.55}, {2.7, 6.26}, {0, 10.9}, {-2.7, 6.26}, {-3.31, 1.55}},
		Light,
		Metal,
		0.94);
	Stroke(0, -6.91, 0, -2.5, 1.39, Stripe);

	if (Shuttle)
	{
		for (double I : {-1.0, 1.0})
		{
			Shell({{0.68, 5.36}, {3.43, 4.09}, {1.92, 8.5}, {0.69, 10.12}}, 0xff8d2f, 0xb83a10, 0.43, I);
		}
	}

	Shell({{-3.35, 0.58}, {0, -1.05}, {3.35, 0.58}, {2.32, 4.22}, {0, 6.46}, {-2.32, 4.22}}, 0x273245, 0x080816, 0.78);
	Shell({{-2.89, 0.95}, {0, 1.72}, {2.89, 0.95}, {1.89, 3.45}, {0, 4.2}, {-1.89, 3.45}}, 0xdd0d23, 0x8e0017, 0.52);
	Lens(0, 2.63, 1.46, Cycle);
}

void UnitPainter::Helmet(double Cycle)
{
	Panel(-9.37, -9.64, 9.37, 9.85, 5.5, 0x452122, Black);
	Panel(-8.66, -9.1, 8.66, 9.13, 5.29, 0xffed7b, 0xc7740e);
	Panel(-7.87, -8.66, 7.87, 5.34, 4.25, 0xffcc35, 0x99441a);
	Panel(-8.02, -4.68, 8.02, 6.87, 3.25, 0x533124, 0x3a1922);
	Panel(-7.49, -4.02, 7.49, 6.32, 3.0, 0x495463, 0x151721);
	Panel(-7.0, -3.29, 7.0, 5.8, 2.88, 0x161e2a, 0x0b0719);
	const double Glint = std::sin(Cycle * 0.7);

	for (double I : {-1.0, 1.0})
	{
		Shell({{1.24, -8.82}, {3.15, -8.82}, {4.1, -4.71}, {2.05, -4.71}}, 0x6c3923, 0x261c22, 0.52, I);
		Shell({{0.78, 0.31}, {6.48, -2.18}, {5.3, 1.45}, {1.25, 2.48}}, 0xff4024, 0x9b0015, 0.46, I);
		Stroke(I * 1.68, 1.05, I * (4.77 + 0.63 * Glint), -0.18, 0.84, 0xffdb55);
		Panel(I * 8.37 - 1.56, -3.25, I * 8.37 + 1.56, 3.88, 1.1, 0x5e361c, Black);
		Panel(I * 8.37 - 0.98, -2.49, I * 8.37 + 0.98, 2.88, 0.67, 0xffde47, 0xb34e11);
		Fang({6.28 * I, 3.6}, {5.28 * I, 8.1}, {3.72 * I, 9.72}, 1.4, 0xfff6cb, 0x921022);
	}

	Panel(-4.8, 3.26, 4.8, 8.77, 1.98, 0xf39017, 0x783617);
	Panel(-4.12, 3.84, 4.12, 8.16, 1.75, 0x60606a, Black);

	for (int I = -1; I <= 1; ++I)
	{
		Stroke(I * 2.09, 4.8, I * 1.8, 7.25, 1.16, 0x080e1b);
	}

	Blood(3.83, 8.02, 2.79);
}

void UnitPainter::Mask(double Cycle)
{
	const double Jaw = 0.41 + 0.65 * std::sin(Cycle);

	for (double I : {-1.0, 1.0})
	{
		Shell({{6.05, -2.9}, {11.94, -4.95}, {10.2, 0.85}, {7.25, 2.66}}, 0xe45336, 0x581022, 0.9, I);
		Fang({6.3 * I, -4.5}, {10.8 * I, -7.32}, {8.48 * I, -11.97}, 2.49, 0x451224, 0x1b0d1c);
		Fang({6.21 * I, -4.64}, {10.51 * I, -7.21}, {8.63 * I, -11.39}, 1.96, 0xffeb96, 0xb03e14);
		Fang({5.98 * I, -5.21}, {9.41 * I, -7.93}, {8.76 * I, -10.68}, 0.81, 0xfffae4, 0xeea244);
	}

	Shell({{-3.5, -8.7},
			  {3.5, -8.7},
			  {9.17, -4.14},
			  {9, 2.62},
			  {4.5, 8.48 + Jaw},
			  {-4.5, 8.48 + Jaw},
			  {-9, 2.62},
			  {-9.17, -4.14}},
		0x8c0b20,
		0x2a0716,
		2.13);
	Panel(-8.48, -7.81, 8.48, 7.46, 5.14, 0xff4022, 0x850a23);
	Panel(-6.67, 0.65, 6.67, 7.32 + Jaw, 2.59, 0x420922, 0x16081b);
	Panel(-3.95, 4.77 + Jaw, 3.95, 6.8 + Jaw, 0.96, 0xc61839, 0x8d0b27);

	for (double I : {-1.0, 1.0})
	{
		Glare(I, 3.91, -2.02, 1.92, 0xfff3ad, 0xff820c);
		Fang({I * 1.34, -3.95}, {I * 4.93, -6.32}, {I * 8.44, -5.55}, 0.93, 0xff9255, 0xe41422);
		Fang({I * 5.1, 1.49}, {I * 5.79, 4.34}, {I * 3.75, 6.37 + Jaw}, 1.46, 0xffefcc, 0xcf9e76);
		Fang({I * 2.41, 1.4}, {I * 2.41, 3.34}, {I * 1.62, 4.42}, 1.14, 0xfff1c7, 0xdc8b7a);
		Fang({I * 1.27, 6.23 + Jaw}, {I * 1.1, 5.72 + Jaw}, {I * 1.54, 4.94 + Jaw}, 0.7, 0xf7b38d, 0xb5403d);
		Fang({I * 5.55, 6.34 + Jaw}, {I * 9.54, 4.25}, {I * 8.5, -0.93}, 1.91, 0x87152b, 0x460819);
		Fang({I * 5.55, 6.21 + Jaw}, {I * 9.45, 4.22}, {I * 8.39, -0.41}, 1.5, 0xfff4c2, 0xf1ae69);
	}

	Shell({{-2.57, 0.7}, {0, -2.23}, {2.57, 0.7}, {1.36, 2.34}, {-1.36, 2.34}}, 0xff7850, 0xa00a22, 1.02);
	DiscAt(-0.95, 1.03, 0.55, 0x740e24, 0x3e0d1b);
	DiscAt(0.95, 1.03, 0.55, 0x740e24, 0x3e0d1b);
	Blood(-4.11, 4.82 + Jaw, 4.82);
	Blood(-2.55, 6.48 + Jaw, 1.91);
}

void UnitPainter::Octopus(double Cycle)
{
	for (int I = -2; I <= 2; ++I)
	{
		const double Swing = 1.06 * std::sin(Cycle + I * 1.36);
		const double End = 10.9 - std::abs(I) * 1.73 + std::cos(Cycle * 0.84 + I);
		const double Root = I * 2.47;
		const double X = 4.79 * I + Swing;
		const double Curve = Root + (I == 0 ? -2.3 : I * 0.38) - 1.75 * Swing;
		const Vec Curl{X * 0.96, End - 0.36};
		Fang({Root, 0.5}, {Curve, End + 1.7}, Curl, 3.01, 0x7e215f, 0x1f0926);
		Fang({Root, 0.38}, {Curve, End + 1.22}, Curl, 2.45, 0xed9cff, 0x681483);
		Fang({Root + 0.53, 0.56}, {Curve + 0.44, End + 0.93}, Curl, 0.97, 0xff5d91, 0x9c0d53);

		if (Scale > 1.78)
		{
			for (int Suction = 0; Suction < 3; ++Suction)
			{
				const double T = 0.4 + 0.13 * Suction;
				const double U = 1 - T;
				const double SpotX = (Root + 0.53) * U * U + 2 * (Curve + 0.44) * T * U + Curl.X * T * T;
				const double SpotY = 0.56 * U * U + 2 * (End + 0.93) * T * U + Curl.Y * T * T;
				DiscAt(SpotX, SpotY, 0.45 - Suction * 0.07, 0xffc8c4, 0xd5648c);
			}
		}
	}

	DiscAt(0, -2.61, 8.18, 0x461447, 0x240a33);
	DiscAt(0, -2.87, 7.5, 0xd180fe, 0x581a84);
	DiscAt(-1.4, -5.02, 4.93, 0xd373f6, 0x7c2eb4);
	DiscAt(-3.3, -7.11, 1.27, 0xfbe1ff, 0xde96fc);
	DiscAt(-0.74, -8.19, 0.62, 0xf3b2ff, 0xbe5ad9);
	DiscAt(0, 3.37, 3.55, 0x901855, 0x260e30);
	DiscAt(0, 3.51, 2.77, 0x4e031c, 0x1d061b);

	for (double I : {-1.0, 1.0})
	{
		Glare(I, 3.4, -1.29, 1.97, 0xfffa7c, 0xf54b17);
		Fang({I * 1.47, -3.34}, {I * 5.43, -4.51}, {I * 6.52, -5.96}, 0.78, 0xcf69f3, 0x7f3091);
		Fang({I * 1.68, 1.69}, {I * 2.42, 3.2}, {I * 0.65, 4.73}, 1.13, 0xffffd8, 0xc47583);
		Fang({I * 1.18, 5.63}, {I * 1.12, 4.91}, {I * 1.63, 4.12}, 0.8, 0xffdcba, 0xae3b5e);
	}

	Blood(-0.88, 4.8, 2.42);
}

void UnitPainter::Printer(double Cycle)
{
	const double Feed = 0.81 * std::sin(Cycle * 0.67);
	Panel(-9.13, -6.63, 9.13, 8.87, 3.28, 0x324153, Black);
	Panel(-8.43, -6.14, 8.43, 7.84, 2.94, 0x6a7f92, 0x13202e);
	Panel(-7.42, -6.86, 7.42, 1.1, 1.98, 0xfff7df, 0x758da0);
	Panel(-6.09, -6.62, 6.09, -3.64, 0.64, 0x111827, 0x263844);
	Panel(-4.79, -10.74 - Feed, 4.79, -4.79, 0.45, 0xffffee, 0xabbcca);
	Stroke(-3.15, -8.93 - Feed, 2.88, -8.93 - Feed, 0.55, 0x72808f);
	Stroke(-3.15, -7.48 - Feed, 0.66, -7.48 - Feed, 0.64, 0x72808f);
	Panel(-7.89, -3.35, 7.89, 3.31, 1.91, 0xedf3ef, 0x7791a3);
	Panel(-6.97, -2.58, 6.97, 2.32, 1.82, 0x263247, Black);
	Shell({{-5.9, -1.61}, {0, -0.81}, {5.9, -1.61}, {4.93, 0.79}, {0, 1.57}, {-4.93, 0.79}}, 0xff1a33, 0x80001a, 0.5);
	Lens(0, 0, 1.86, Cycle);
	Panel(-5.94, 3.41, 5.94, 7.61, 0.98, Black, 0x141220);
	Panel(-3.45, 5.44, 3.45, 9.17 + Feed, 0.48, 0xecf4ea, 0x8396a3);

	for (double I : {-1.0, 1.0})
	{
		const double X = I * 8.78;
		Panel(X - 1.68, -2.23, X + 1.68, 5.0, 1.05, Black, 0x141e2f);
		Panel(X - 1.15, -1.78, X + 1.15, 3.73, 0.85, 0xc3d2d4, 0x5c7889);
		Stroke(X, 0.16, X, 2.02, 0.96, 0xff3c21);
		Fang({I * 5.99, 4.1}, {I * 6.51, 8.07}, {I * 4.19, 9.49}, 1.28, 0xe4f5ff, 0x721125);
		Fang({I * 3.26, 3.91}, {I * 3.26, 5.41}, {I * 2.83, 6.61}, 0.96, 0xffefe1, 0x791225);
		Fang({I * 1.08, 3.91}, {I * 1.22, 5.11}, {I * 1.11, 6.29}, 0.88, 0xe2edee, 0x721528);
	}

	Blood(-1.44, 6.99, 3.21 + Feed);
	Blood(0.11, 6.42, 1.24 + 0.32 * Feed);
}

void UnitPainter::Star(double Cycle)
{
	for (int I = 0; I < 5; ++I)
	{
		const double T = I * 2 * std::numbers::pi / 5 - std::numbers::pi / 2 + std::sin(Cycle * 0.5) * 0.11;
		const double X = std::cos(T);
		const double Y = std::sin(T);
		Fang({X * 3.71, Y * 3.71},
			{X * 8.67 - Y * 1.1, Y * 8.67 + X * 1.1},
			{X * 12.18 + Y * 1.67, Y * 12.18 - X * 1.67},
			4.43,
			0x5b251a,
			Black);
		Fang(
			{X * 3.8, Y * 3.8}, {X * 8.46 - Y, Y * 8.46 + X}, {X * 11.59 + Y, Y * 11.59 - X}, 3.82, 0xfff15d, 0xe3620d);
		Fang({X * 5.66 + Y, Y * 5.66 - X},
			{X * 8.88 + Y * 0.45, Y * 8.88 - X * 0.45},
			{X * 11.49 + Y, Y * 11.49 - X},
			1.14,
			0xfffbbb,
			0xffab1b);
	}

	DiscAt(0, 0, 6.74, 0xffb916, 0xb33c0c);
	DiscAt(0, -0.22, 6.07, 0xffeb64, 0xfa940f);

	if (Scale > 1.5)
	{
		Fang({-1.64, -2.62}, {-1.92, -5.05}, {-3.25, -6.31}, 0.43, 0xbd5011, 0x610d16);
		Fang({-2.77, -4.02}, {-1.84, -4.31}, {-1.21, -4.76}, 0.31, 0xa43c0e, 0x540d17);
	}

	Shell({{-5.1, 0.38}, {0, 1.81}, {5.1, 0.38}, {3.25, 4.53}, {0, 5.86}, {-3.25, 4.53}}, 0x840619, 0x280c1b, 1.2);

	for (double I : {-1.0, 1.0})
	{
		Glare(I, 2.41, -1.46, 1.45, 0xff9f2a, 0xfc0718);
		Fang({I * 2.92, 1.54}, {I * 2.74, 3.09}, {I * 2, 4.34}, 0.95, 0xffffde, 0xf3ad92);
		Fang({I * 0.91, 1.82}, {I * 0.94, 2.76}, {I * 0.74, 3.42}, 0.76, 0xffefcd, 0xedafa2);
	}

	Blood(1.66, 3.96, 3.09);
}

void UnitPainter::Blood(double X, double Y, double Length)
{
	const double R = 0.49;
	Fang({X, Y}, {X - 0.14, Y + 0.8}, {X, Y + Length}, 0.51, 0xa40024, 0x740d26);
	DiscAt(X, Y + Length, R, 0xff3440, 0x9d0014);
}

// Sweep a tapered quadratic curve along its chord. Keep the two banks apart
// even on sharply bent tips and leave a short, blunt end for the AA fringe.
void UnitPainter::Fang(Vec Base, Vec Bend, Vec Tip, double Radius, int Light, int Dark)
{
	const double Dx = Tip.X - Base.X;
	const double Dy = Tip.Y - Base.Y;
	const double Length = std::sqrt(Dx * Dx + Dy * Dy);

	if (Length < 0.01)
	{
		return;
	}

	const double Tx = Dx / Length;
	const double Ty = Dy / Length;
	const double Nx = Ty;
	const double Ny = -Tx;
	const double Along = (Bend.X - Base.X) * Tx + (Bend.Y - Base.Y) * Ty;
	const double Adjustment = std::clamp(Along, 0.09 * Length, 0.91 * Length) - Along;
	Bend.X += Tx * Adjustment;
	Bend.Y += Ty * Adjustment;
	const double Bow = std::abs((Bend.X - Base.X) * Nx + (Bend.Y - Base.Y) * Ny) * Scale;
	const int Steps = Bow < 0.43 ? 1 : Bow < 2.5 ? 3 : Bow < 6 ? 5 : Bow < 15 ? 7 : 10;
	const double TipWidth = std::min(Radius, std::max(0.19, 0.48 / Scale));
	std::array<ImVec2, 22> Rim{};
	const int Last = Steps * 2 + 1;

	// Evaluate only the interior. At the endpoints T is exactly zero or one.
	Rim[0] = Point(Base.X + Radius * Nx, Base.Y + Radius * Ny);
	Rim[Last] = Point(Base.X - Radius * Nx, Base.Y - Radius * Ny);
	Rim[Steps] = Point(Tip.X + TipWidth * Nx, Tip.Y + TipWidth * Ny);
	Rim[Steps + 1] = Point(Tip.X - TipWidth * Nx, Tip.Y - TipWidth * Ny);

	for (int I = 1; I < Steps; ++I)
	{
		const double T = static_cast<double>(I) / Steps;
		const double U = 1 - T;
		const double X = Base.X * U * U + 2 * Bend.X * T * U + Tip.X * T * T;
		const double Y = Base.Y * U * U + 2 * Bend.Y * T * U + Tip.Y * T * T;
		const double Width = std::fma(T, TipWidth - Radius, Radius);
		Rim[I] = Point(X + Width * Nx, Y + Width * Ny);
		Rim[Last - I] = Point(X - Width * Nx, Y - Width * Ny);
	}

	const int First = Canvas->VtxBuffer.Size;

	if (Steps == 1)
	{
		Canvas->AddConvexPolyFilled(Rim.data(), Last + 1, Color(Light));
	}
	else
	{
		Canvas->AddConcavePolyFilled(Rim.data(), Last + 1, Color(Light));
	}

	ShadeFace(Canvas, Scale, First, Point((Base.X + Tip.X) * 0.5, (Base.Y + Tip.Y) * 0.5), Length * 0.54, Light, Dark);
}

void UnitPainter::Glare(double Side, double X, double Y, double Radius, int Light, int Dark)
{
	DiscAt(Side * X, Y, Radius + 0.43, 0x260b20, Black);
	DiscAt(Side * X, Y, Radius, Light, Dark);
	const double Iris = Side * (X - 0.28 * Radius);
	DiscAt(Iris, Y + Radius * 0.11, Radius * 0.53, 0x561126, Black);

	if (Scale > 1.65)
	{
		DiscAt(Iris - 0.24 * Radius, Y - 0.14 * Radius, Radius * 0.23, 0xfff6d1, 0xfff6d1);
	}

	const double End = X + Radius * 1.34;
	const double Inner = X - Radius * 1.24;
	Shell({{Inner, Y - Radius * 0.65}, {End, Y - 1.58 * Radius}, {End, Y - 0.84 * Radius}, {Inner, Y + Radius * 0.26}},
		0x421125,
		0x120c1c,
		0.24,
		Side);
}

void UnitPainter::Lens(double X, double Y, double Radius, double Cycle)
{
	const double Scan = std::sin(Cycle * 0.71);
	const double Beam = X + 0.45 * Radius * Scan;
	Canvas->AddCircleFilled(Point(Beam, Y), static_cast<float>(Radius * Scale * 1.38), Color(0xff0d29, 75));
	DiscAt(Beam, Y, Radius, 0xff4652, 0xb00016);
	DiscAt(Beam, Y, 0.54 * Radius, 0xffffe0, 0xffad54);

	if (Scale >= 1.4)
	{
		Stroke(X - Radius * 1.9, Y, X + Radius * 1.9, Y, 0.32, 0xff6b5d);
		DiscAt(Beam, Y, 0.32 * Radius, 0xffffea, 0xffedbc);
	}
}

void UnitPainter::Shadow()
{
	// Use the same ImGui stroke as AddEllipse. AddPolyline omits the inner limit for tiny shadows.
	static const std::array<ImVec2, 24> Ring = ShadowRing();
	const ImVec2 Center(Origin.x + static_cast<float>(Scale), Origin.y + static_cast<float>(Scale * 1.7));
	const float Rx = std::max(0.01f, static_cast<float>(Scale * 8.9));
	const float Ry = std::max(0.01f, static_cast<float>(Scale * 7.9));
	std::array<ImVec2, 24> Outline{};

	for (std::size_t I = 0; I < Ring.size(); ++I)
	{
		Outline[I] = ImVec2(Center.x + Ring[I].x * Rx, Center.y + Ring[I].y * Ry);
	}

	Canvas->_AddPolyline(Outline.data(),
		static_cast<int>(Outline.size()),
		Color(Black, 118),
		static_cast<float>(Scale * 2.8),
		ImDrawFlags_Closed | ImDrawFlags_JoinMiter | ImDrawFlags_StrokeInside,
		Ry);
}

std::array<ImVec2, 24> UnitPainter::ShadowRing()
{
	std::array<ImVec2, 24> Ring{};
	constexpr float End = std::numbers::pi_v<float> * 2 * (Ring.size() - 1) / Ring.size();

	for (std::size_t I = 0; I < Ring.size(); ++I)
	{
		const float Angle = static_cast<float>(I) / (Ring.size() - 1) * End;
		Ring[I] = ImVec2(std::cos(Angle), std::sin(Angle));
	}

	return Ring;
}

// Round hard corners locally, before rotation. Mirroring a plate reverses
// its winding; ImGui requires clockwise contours for outward antialiasing.
void UnitPainter::Shell(std::initializer_list<Vec> Corners, int Light, int Dark, double Radius, double Side)
{
	if (Corners.size() < 3 || Corners.size() > 10)
	{
		return;
	}

	const int Count = static_cast<int>(Corners.size());
	const Vec* P = Corners.begin();
	std::array<ImVec2, 30> Outline{};
	int Used = 0;
	double SignedArea = 0;
	bool Concave = false;
	double Orientation = 0;
	double Left = P->X;
	double Right = P->X;
	double Top = P->Y;
	double Bottom = P->Y;
	Vec In{P[Count - 1].X - P[0].X, P[Count - 1].Y - P[0].Y};
	double Incoming = std::sqrt(In.X * In.X + In.Y * In.Y);

	for (int I = 0; I < Count; ++I)
	{
		const Vec B = P[I];
		const Vec D = P[I + 1 == Count ? 0 : I + 1];
		Left = std::min(Left, B.X);
		Right = std::max(Right, B.X);
		Top = std::min(Top, B.Y);
		Bottom = std::max(Bottom, B.Y);
		SignedArea += B.X * D.Y - B.Y * D.X;
		const Vec Out{D.X - B.X, D.Y - B.Y};
		const double Cross = Out.X * In.Y - Out.Y * In.X;
		Concave = Concave || Cross * Orientation < 0;

		if (Cross != 0)
		{
			Orientation = Cross;
		}

		const double Outgoing = std::sqrt(Out.X * Out.X + Out.Y * Out.Y);
		const double Reach = std::min(Radius, 0.44 * std::min(Incoming, Outgoing));

		if (Reach <= 0)
		{
			return;
		}

		const double U = Reach / Incoming;
		const double V = Reach / Outgoing;
		Outline[Used++] = Point((B.X + U * In.X) * Side, B.Y + U * In.Y);

		if (Reach * Scale >= 1.1)
		{
			Outline[Used++] = Point((B.X + (U * In.X + V * Out.X) * 0.25) * Side, B.Y + (U * In.Y + V * Out.Y) * 0.25);
		}

		Outline[Used++] = Point((B.X + V * Out.X) * Side, B.Y + V * Out.Y);
		In = {-Out.X, -Out.Y};
		Incoming = Outgoing;
	}

	if (Side * SignedArea < 0)
	{
		std::reverse(Outline.begin(), Outline.begin() + Used);
	}

	const int First = Canvas->VtxBuffer.Size;

	if (Concave)
	{
		Canvas->AddConcavePolyFilled(Outline.data(), Used, Color(Light));
	}
	else
	{
		Canvas->AddConvexPolyFilled(Outline.data(), Used, Color(Light));
	}

	ShadeFace(Canvas,
		Scale,
		First,
		Point(Side * (Left + Right) * 0.5, (Top + Bottom) * 0.5),
		0.51 * std::max(Right - Left, Bottom - Top),
		Light,
		Dark);
}

void UnitPainter::Bolt(double X, double Y, double R)
{
	DiscAt(X, Y, R, 0x1d3037, Black);
	DiscAt(X, Y, R * 0.69, 0xebf1ee, 0x536679);
}

ImU32 UnitPainter::Color(int Rgb, int Strength) const
{
	return IM_COL32((Rgb >> 16) & 255, (Rgb >> 8) & 255, Rgb & 255, Alpha * Strength / 255);
}

void UnitPainter::DiscAt(double X, double Y, double Radius, int Light, int Dark)
{
	const ImVec2 Center = Point(X, Y);
	const int First = Canvas->VtxBuffer.Size;
	Canvas->AddCircleFilled(Center, static_cast<float>(Scale * Radius), Color(Light));
	ShadeFace(Canvas, Scale, First, Center, Radius, Light, Dark);
}

void UnitPainter::Panel(double Left, double Top, double Right, double Bottom, double Cut, int Light, int Dark)
{
	const ImVec2 Shape[] = {Point(Left + Cut, Top),
		Point(Right - Cut, Top),
		Point(Right, Top + Cut),
		Point(Right, Bottom - Cut),
		Point(Right - Cut, Bottom),
		Point(Left + Cut, Bottom),
		Point(Left, Bottom - Cut),
		Point(Left, Top + Cut)};
	const int First = Canvas->VtxBuffer.Size;
	Canvas->AddConvexPolyFilled(Shape, 8, Color(Light));
	ShadeFace(Canvas,
		Scale,
		First,
		Point((Left + Right) * 0.5, (Top + Bottom) * 0.5),
		std::max(Right - Left, Bottom - Top) * 0.53,
		Light,
		Dark);
}

ImVec2 UnitPainter::Point(double X, double Y) const
{
	return ImVec2(
		Origin.x + static_cast<float>((C * X - S * Y) * Scale), Origin.y + static_cast<float>((S * X + C * Y) * Scale));
}

void UnitPainter::Stroke(double X, double Y, double U, double V, double Width, int Rgb)
{
	Canvas->AddLine(Point(X, Y), Point(U, V), Color(Rgb), static_cast<float>(Width * Scale));
}

void UnitPainter::Tube(double From, double To, double Y, double Radius, int Top, int Bottom)
{
	Panel(From - 0.5, Y - Radius - 0.5, To + 0.5, Y + Radius + 0.5, 0.6, Black, Black);
	Panel(From, Y - Radius, To, Y + Radius, 0.6, Top, Bottom);
	Stroke(From + 0.25, Y - 0.38 * Radius, To - 0.25, Y - 0.38 * Radius, 0.28 * Radius, 0xd4e1e7);
	Stroke(From + 0.25, Y + 0.64 * Radius, To - 0.25, Y + 0.64 * Radius, 0.2 * Radius, Bottom);
}

void Stage::AnimateTower(const Tower& Gun, double A, double B, double Time)
{
	// A fused weapon keeps the purple deck but uses the original full-size
	// receiver, so its ports align with the combat model's muzzle positions.
	const bool Fused = Gun.Type == 15 && Gun.ComboId >= 0 && Gun.ComboId < static_cast<int>(Combat::Recipes().size());
	const int Type = Fused ? Combat::Recipes()[Gun.ComboId].Color : Gun.Type;
	const double Age = Gun.Shots > 0 || Gun.Combos > 0 ? (Game.IsFiringFrame(Gun) ? 0.0 : Time - Gun.LastShot) : -1;
	const int Chamber = (Gun.Shots + Gun.Combos + 3) % 4;
	UnitPainter Painter(Canvas, Pixel(A, B), Ratio, Game.DisplayAngle(Gun), Gun.Enabled ? 255 : 145);
	Painter.Draw(Type, Time, Age, Chamber, Fused);
}

void Stage::DrawTurret(
	int Type, double A, double B, double Size, double Angle, ImU32 Tint, double Time, double Fire, int Chamber)
{
	if (Type >= 0 && Type < 16 && Size > 0)
	{
		UnitPainter Painter(Canvas, Pixel(A, B), Size * Ratio, Angle, static_cast<int>(Tint >> IM_COL32_A_SHIFT));
		Painter.Draw(Type, Time, Fire, Chamber);
	}
}

void Stage::ProbeTowers()
{
	UnitPainter::ProbeTowers(Canvas);
}

void EnemySprite::Paint(ImDrawList* List) const
{
	const double Rotation = Type == 0 || Type == 2 || Type == 6 ? 0 : Type == 8 ? Angle : Angle - 90;
	UnitPainter Painter(List, Center, Scale, Rotation, Alpha);
	Painter.DrawEnemy(Type, Time, Frozen);
}

void Stage::Invader(int Type, double A, double B, double Size, double Angle, ImU32 Tint, double Time)
{
	const int Alpha = static_cast<int>(Tint >> IM_COL32_A_SHIFT);
	const EnemySprite Sprite{Pixel(A, B), Size * Ratio, Angle, Time, Type, Alpha, (Tint & 255) != 255};
	Sprite.Paint(Canvas);
}
