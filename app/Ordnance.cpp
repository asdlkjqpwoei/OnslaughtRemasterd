#include "Stage.h"
#include "Lighting.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string_view>

// Local +X follows the projectile. All dimensions include the same transform,
// including trails, orbit radii and the collapse into a black hole.
class OrdnancePainter final
{
	public:
		OrdnancePainter(ImDrawList* List, ImVec2 Center, double Scale, double Angle, double Fade);
		void Draw(const World::Round& Shot, int Upgrade, double Age);

	protected:
		void Cluster(std::string_view Key, double Age);
		void Mine(std::string_view Key, double Age);
		void Rocket(std::string_view Key, int Level, bool Fragment, double Age);
		void Shell(int Level, double Travel);
		void Sphere(std::string_view Key, double Age);

		void Band(double Radius, double Start, double Length, double Thickness, int Rgb, int Alpha = 255);
		ImU32 Color(int Rgb, int Alpha) const;
		void Dot(double X, double Y, double Radius, int Rgb, int Alpha = 255);
		void Flare(double Radius, int Rgb);
		void Lens(double X, double Y, double Radius, int Top, int Bottom);
		ImVec2 Point(double X, double Y) const;
		void Ring(double Radius, double Thickness, int Rgb, int Alpha = 255);
		void Stroke(double X, double Y, double U, double V, double Width, int Rgb, int Alpha = 255);

	private:
		ImDrawList* Canvas;
		ImVec2 Origin;
		double Scale;
		double C;
		double S;
		double Fade;
		static constexpr double Cycle = 2 * std::numbers::pi;
		static constexpr int Shadow = 0x08141e;
};

OrdnancePainter::OrdnancePainter(ImDrawList* List, ImVec2 Center, double Scale, double Angle, double Fade)
	: Canvas(List), Origin(Center), Scale(Scale), C(std::cos(Angle)), S(std::sin(Angle)), Fade(Fade)
{
}

void OrdnancePainter::Draw(const World::Round& Shot, int Upgrade, double Age)
{
	using Kind = World::Round::Kind;
	std::string_view Key;

	if (Shot.Combo >= 0 && Shot.Combo < static_cast<int>(Combat::Recipes().size()))
	{
		Key = Combat::Recipes()[Shot.Combo].Key;
	}

	const int Level = std::clamp(Upgrade, 0, 9);

	if (Shot.Type == Kind::Shell)
	{
		Shell(Level, std::clamp(Age * Shot.Speed, 0.0, 13.0));
	}
	else if (Shot.Type == Kind::Rocket && Key.ends_with("bfg"))
	{
		Sphere(Key, Age);
	}
	else if (Shot.Type == Kind::Rocket)
	{
		// Child rockets have no recipe. The emitting BFG also increments its
		// own Fragment counter and must retain its sphere.
		const bool Fragment = Shot.Combo < 0 && Shot.Fragment > 0;
		Rocket(Fragment && Shot.Laser > 0 ? "laser_rocket" : Key, Level, Fragment, Age);
	}
	else if (Shot.Type == Kind::Cluster)
	{
		Cluster(Key, Age);
	}
	else if (Shot.Type == Kind::Mine)
	{
		Mine(Key, Age);
	}
}

void OrdnancePainter::Cluster(std::string_view Key, double Age)
{
	const bool Big = Key.starts_with("big_");
	const bool Laser = Key.find("laser") != std::string_view::npos;
	const int Accent = Laser ? 0x6aff9e : Key.starts_with("sparky") ? 0xffe05e : 0xf692ff;
	const double R = Big ? 9.2 : 7;
	const int Count = Big ? 6 : 4;
	Flare(R * 0.78, 0xe24cf9);
	Dot(0, 0, R, Shadow);
	Lens(0, 0, R - 0.58, 0xf8ffff, 0x334051);
	Dot(0, 0, R - 1.46, 0x301638);
	Lens(0, 0, R - 2, 0xae5199, 0x311738);

	for (int I = 0; I < Count; ++I)
	{
		const double Phase = Age * 6 + I * Cycle / Count;
		const double X = R * 0.59 * std::cos(Phase);
		const double Y = R * 0.59 * std::sin(Phase);
		Dot(X, Y, R * 0.246, Shadow);
		Lens(X, Y, R * 0.179, 0xfea8ff, 0x991694);
		Dot(X, Y, R * 0.085, 0xffe5ff);
		Band(R * 0.88, Phase - 0.24, 0.48, 0.8, Accent);
	}

	Dot(0, 0, R * 0.357, Shadow);
	Lens(0, 0, R * 0.277, 0xffffff, Accent);
	Dot(0, 0, R * 0.142, Accent);
	Dot(-0.42, -0.6, 0.63, 0xffffff);
}

void OrdnancePainter::Mine(std::string_view Key, double Age)
{
	const bool Large = Key != "landmine";
	const bool Laser = Key == "big_laser_cluster_landmine";
	const bool Spark = Key == "sparky_landmine";
	const bool Clustered = Key == "big_cluster_landmine";
	const int Rim = Laser ? 0x4eee6e : Spark ? 0xffde3b : Clustered ? 0xe754d8 : 0xafbdc5;
	const int Plate = Laser ? 0x136936 : Spark ? 0x9f6d0c : Clustered ? 0x731570 : 0x586670;
	const double Flight = std::clamp(Age, 0.0, 1.0);
	const double Deploy = std::clamp((Age - 0.75) * 4, 0.0, 1.0);
	const double Rotation = Cycle * Flight;
	const double Radius = (Large ? 8.7 : 6.2) * (0.77 + Deploy * 0.23);
	const double Lift = std::sin(Flight * std::numbers::pi);
	const bool Armed = Age >= 1;
	const int Ready = Laser ? 0x507aff : Spark ? 0xfffce4 : 0x4aff55;
	const int Lamp = Armed ? Ready : Laser || Spark ? 0xff932c : 0xff3432;
	const double Pulse = Armed ? 0.5 + 0.5 * std::cos((Age - 1) * Cycle / 0.6) : 0;
	Dot(0.8, 1.4 + Lift * 4, Radius + 0.8, Shadow, static_cast<int>(138 - 80 * Lift));
	Dot(0, 0, Radius + 0.7, Shadow);
	Lens(0, 0, Radius - 0.12, 0xecf5f7, 0x374350);
	Dot(0, 0, Radius - 1.2, Shadow);
	Lens(0, 0, Radius - 1.65, Rim, Plate);
	Ring(Radius - 1.6, 0.66, Rim);
	Band(Radius - 1, 3.5, 1.6, 0.9, 0xffffff, 180);

	for (int I = 0; I < 4; ++I)
	{
		const double Phase = Rotation + Cycle * (I + 0.5) / 4;
		const double X = std::cos(Phase);
		const double Y = std::sin(Phase);
		const double End = Radius + (Large ? 1.9 : 1.2) * Deploy;
		Stroke(X * (Radius - 3), Y * (Radius - 3), X * End, Y * End, 2.6, Shadow);
		Stroke(X * (Radius - 2.2), Y * (Radius - 2.2), X * End, Y * End, 1.1, Rim);
		Dot(X * (Radius - 1), Y * (Radius - 1), 0.59, 0xc8d1d7);
		const double Mid = Phase + Cycle / 8;
		const double U = std::cos(Mid);
		const double V = std::sin(Mid);

		if (Clustered || Laser)
		{
			Dot(U * 5.5, V * 5.5, 1.18, Shadow);
			Lens(U * 5.5, V * 5.5, 0.86, 0xe8f2f4, Plate);
		}
		else if (Spark)
		{
			Stroke(U * 4.6, V * 4.6, U * 8.4, V * 8.4, 1.3, Shadow);
			Dot(U * 8.4, V * 8.4, 0.87, 0xfff3a9);
		}
		else
		{
			Band(Radius - 2.5, Mid - 0.26, 0.52, 0.74, Shadow, 174);
		}
	}

	const double Core = Large ? 3.6 : 2.5;
	Dot(0, 0, Core + 1, Shadow);
	Dot(0, 0, Core * (1.2 + 0.4 * Pulse), Lamp, 80);
	Lens(0, 0, Core * 0.86, Lamp, Armed ? Laser ? 0x2428bc : Spark ? 0xff9d04 : 0x036329 : 0xae1715);
	Dot(-0.6, -0.7, Core * (0.25 + 0.18 * Pulse), 0xffffff, 207);
}

void OrdnancePainter::Rocket(std::string_view Key, int Level, bool Fragment, double Age)
{
	struct Livery
	{
		int Body;
		int Cone;
		int Fin;
		double Length;
		double Radius;
	};

	static constexpr Livery Stages[] = {{0x97a4ae, 0xee3b27, 0x748592, 13, 2.1},
		{0x9faeb8, 0xee3b27, 0x748592, 13.8, 2.2},
		{0x1a54ed, 0xff3422, 0x2679ff, 14, 2.3},
		{0xf9322b, 0x326eff, 0x326eff, 14.5, 2.4},
		{0x28313e, 0xf52f22, 0xc72020, 15, 2.5},
		{0x192331, 0x33435a, 0x283647, 15.5, 2.6},
		{0x192331, 0x34445a, 0x283647, 17, 2.6},
		{0x192331, 0xf23627, 0xdf3020, 17.5, 2.6},
		{0xef3327, 0xff4e32, 0xde1e12, 18, 2.5},
		{0xff2415, 0xff4b2d, 0xe83016, 20.5, 1.9}};
	const bool Nuke = Key == "nuke";
	const bool Napalm = Key == "napalm";
	const bool Poison = Key == "poison_rocket";
	const bool Tazer = Key == "tazer_rocket";
	const bool Laser = Key == "laser_rocket";
	const bool Dart = Tazer || Laser || (Key.empty() && Level == 9 && !Fragment);
	Livery Paint = Stages[Level];

	if (Nuke)
	{
		Paint = {0xeef2f1, 0xff3324, 0xabb3b8, 21, 3.4};
	}
	else if (Napalm)
	{
		Paint = {0xffdc20, 0x2777dd, 0x267be2, 18, 2.8};
	}
	else if (Poison)
	{
		Paint = {0x39e63b, 0xf1392d, 0x60ea1a, 16, 3.5};
	}
	else if (Tazer)
	{
		Paint = {0xffe024, 0xec3be2, 0xffb414, 21, 2.1};
	}
	else if (Laser)
	{
		Paint = {0x079dea, 0x47f964, 0x007ad4, 21, 2.1};
	}

	if (Fragment)
	{
		Paint = Laser ? Livery{0x138ce2, 0x69ff8a, 0x2b8df6, 10, 1.65} : Livery{0xa1acb9, 0xff532b, 0xdc3623, 10, 1.7};
	}

	const double Back = -Paint.Length * 0.45;
	const double Tip = Back + Paint.Length;
	const double Shoulder = Tip - Paint.Radius * 1.45;
	const double R = Paint.Radius;
	const double Heat = 0.83 + 0.17 * std::sin(Age * Cycle * 13);
	const double Plume = Back - (Fragment ? 4 : 6.8) * Heat;
	Canvas->AddTriangleFilled(
		Point(Plume - 1.5, 0), Point(Back + 1, -1.95), Point(Back + 1, 1.95), Color(0xff8834, 188));
	Canvas->AddTriangleFilled(Point(Plume, 0), Point(Back + 1, -1.3), Point(Back + 1, 1.3), Color(0xffde74, 235));
	Stroke(std::lerp(Plume, Back, 0.38), 0, Back + 1, 0, 1.04, 0xfff6c8, 242);
	Dot(Back, 0, R * 1.3, 0xff9825, 120);
	Dot(Back, 0, R * 0.78, 0xfff5b4);

	if (!Dart || Fragment)
	{
		const int Pairs = !Fragment && (Napalm || (Key.empty() && Level >= 6)) ? 2 : 1;

		for (int Pair = 0; Pair < Pairs; ++Pair)
		{
			const double Tail = Back + Pair * Paint.Length * 0.3;
			const double Fin = R * (Pair == 0 ? 1.85 : 1.62);
			const int Tint = Napalm && Pair ? 0xf04a24 : Paint.Fin;
			const ImVec2 Shape[] = {
				Point(Tail, -Fin), Point(Tail + 1.6 * R, -R * 0.7), Point(Tail + 1.6 * R, R * 0.7), Point(Tail, Fin)};
			Canvas->AddConvexPolyFilled(Shape, 4, Color(Tint, 255));
			Stroke(Tail, -Fin, Tail, Fin, 0.85, Shadow, 215);
		}
	}

	Stroke(Back, 0, Shoulder, 0, R * 2 + 1.3, Shadow);
	const int First = Canvas->VtxBuffer.Size;
	Stroke(Back + 0.45, 0, Shoulder, 0, R * 2, Paint.Body);
	ShadeFace(Canvas, Scale, First, Point(0, 0), R * 1.6, Paint.Body, Shadow);
	Stroke(Back + 0.5, 0.65 * R, Shoulder, 0.65 * R, 0.58 * R, Shadow, 117);
	Stroke(Back + 0.55, -0.58 * R, Shoulder, -0.58 * R, 0.38 * R, 0xffffff, 135);
	Stroke(Back + 0.6, -R, Back + 0.6, R, 1.35, Shadow);
	Stroke(Back + 0.7, -0.88 * R, Back + 0.7, 0.56 * R, 0.74, 0x91abba);
	Stroke(Shoulder - 1.14, -R, Shoulder - 1.14, R, 0.66, Shadow, 185);
	Stroke(Shoulder - 0.72, -R, Shoulder - 0.72, R * 0.37, 0.53, 0xfeefbf, 210);
	Canvas->AddTriangleFilled(
		Point(Shoulder - 0.5, -R - 0.6), Point(Tip + 0.9, 0), Point(Shoulder - 0.5, R + 0.6), Color(Shadow, 255));
	Canvas->AddTriangleFilled(Point(Shoulder, -R), Point(Tip, 0), Point(Shoulder, R), Color(Paint.Cone, 255));
	Canvas->AddTriangleFilled(Point(Shoulder, 0), Point(Tip, 0), Point(Shoulder, R), Color(Shadow, 84));
	Stroke(Shoulder, -0.72 * R, Tip - 0.7, 0, 0.64, 0xfff4db, 182);

	if (Nuke)
	{
		for (int X : {-2, 2})
		{
			Stroke(X, -R, X, R, 1.75, 0xc82318);
			Stroke(X, -R, X, -R * 0.32, 1.75, 0xf74b3c);
		}
	}
	else if (Poison)
	{
		Stroke(1, -R, 1, R, 3.5, 0xbdc619);
		Stroke(1, -R, 1, 0, 3.5, 0xeaff65);
		Dot(1, 0, 1.18, Shadow);
		Dot(1, 0, 0.49, 0xecff47);
	}
	else if (Tazer || Laser)
	{
		Stroke(Back + 2, 0, Shoulder - 2, 0, 1.6, Shadow);
		Stroke(Back + 2.2, 0, Shoulder - 2.3, 0, 0.88, Paint.Cone);

		for (int I = 0; I < 3; ++I)
		{
			const double X = Back + 3 + 1.65 * I;
			Stroke(X, -R, X + 0.8, R, 0.74, 0x2b4054);
			Stroke(X + 0.2, -R, X + 0.5, -0.16, 0.51, 0xf5fce9);
		}
	}
	else if (Napalm || (!Fragment && Level == 1))
	{
		Stroke(Back + R, -R, Back + R, R, 1.5, Napalm ? 0xff5426 : 0xc83c29);
	}
}

void OrdnancePainter::Shell(int Level, double Travel)
{
	static constexpr double Sizes[] = {2.5, 2.8, 3.15, 3.45, 3.7, 3.95, 4.25, 4.6, 5, 5.6};
	static constexpr int Jackets[] = {
		0x343d47, 0x455365, 0x516876, 0xb4c5cb, 0x101821, 0x9e160d, 0xe62a10, 0xff5516, 0xff6e2a, 0xff3417};
	const double Radius = Sizes[Level];
	const double Core = 1.6 + Level * 0.13;
	Stroke(-Travel, 0, 0, 0, Core * 1.9, 0xffa540, 132);
	Stroke(-Travel * 0.65, 0, 0, 0, Core, 0xffe99f, 235);
	Dot(0, 0, Core * 2.2, 0xff9227, 82);

	if (Level == 9)
	{
		for (int I = 0; I < 8; ++I)
		{
			const double Phase = I * Cycle / 8;
			Stroke(0, 0, 7 * std::cos(Phase), 7 * std::sin(Phase), 1.8, 0xff2d14);
		}
	}

	Dot(0, 0, Radius, Level == 8 ? 0xfff0cf : Shadow);
	Dot(0, 0, Radius - 0.65, Jackets[Level]);
	Band(Radius - 0.86, 3.4, 1.25, 0.8, 0xfff4e0, 195);

	if (Level >= 5)
	{
		Dot(0, 0, Radius * 0.68, Level > 6 ? 0xffc228 : 0xff4020);
	}

	Dot(0, 0, Core * (Level >= 5 ? 0.7 : 0.84), 0xfff9d5);
}

void OrdnancePainter::Sphere(std::string_view Key, double Age)
{
	const bool Tazer = Key == "tazer_bfg";
	const bool Launcher = Key == "rocket_bfg";
	const double Pulse = std::sin(Age * Cycle * 2.2);
	const double R = 13.5 + 0.7 * Pulse;
	const int Aura = Tazer ? 0xffc51d : 0x77ff5a;
	const int Core = Tazer ? 0xffb128 : 0x50ffbf;
	Flare(R, Aura);
	Dot(0, 0, R + 0.5, Shadow);
	Lens(0, 0, R, 0xe9f6fa, 0x435367);
	Dot(0, 0, R * 0.89, Shadow);
	Lens(0, 0, R * 0.81, Tazer ? 0xff600c : 0x25bda1, Tazer ? 0x591828 : 0x0c365a);

	for (int I = 0; I < 6; ++I)
	{
		const double A = I * Cycle / 6 + Age * 1.64;
		Band(R * 0.91, A, 0.78, 1.65, Shadow);
		Band(R * 0.91, A + 0.05, 0.68, 0.84, Aura);
		const double D = R * (0.61 + 0.10 * std::sin(A * 3 + Age * 15));
		const double X = D * std::cos(A);
		const double Y = D * std::sin(A);
		const double U = R * 0.32 * std::cos(A + 0.65);
		const double V = R * 0.32 * std::sin(A + 0.65);
		Stroke(0, 0, U, V, 1.75, Core, 163);
		Stroke(U, V, X, Y, 0.83, Core);
		Dot(X, Y, 1.06, 0xf6ffff);
	}

	Dot(0, 0, R * 0.53, Core, 69);
	Lens(0, 0, R * (0.39 + 0.05 * Pulse), 0xffffff, Core);
	Dot(0, 0, R * 0.23, 0xfffdef);
	Band(R * 0.77, 3.6, 1.05, 1.2, 0xffffff, 196);

	// Sweep continuously through the three original independent orbit periods.
	const double Blue = Age * Cycle / 1.4;
	const double Red = std::numbers::pi - Age * Cycle / (38.0 / 30);
	const double Green = Age * Cycle / (64.0 / 30);
	Band(16.4, Blue, 2.35, 3.2, 0x1743cd);
	Band(16.4, Blue + 0.1, 2.1, 1, 0x70e4ff);
	Band(18.4, Red, 2.35, 3, 0xbb3037);
	Band(18.4, Red + 0.1, 2.1, 1, 0xff9076);
	const double X = 21.5 * std::cos(Green);
	const double Y = 21.5 * std::sin(Green);
	Band(21.5, Green - 1.4, 1.4, 2, 0x41e478, 152);
	Dot(X, Y, 4.2, 0x39ff68, 75);
	Dot(X, Y, 2.8, 0x74ff88);
	Dot(X - 0.3, Y - 0.5, 1.4, 0xedfff9);

	if (Launcher)
	{
		for (int I = 0; I < 3; ++I)
		{
			const double Phase = Cycle * I / 3 - Age * 2.4;
			const double U = std::cos(Phase);
			const double V = std::sin(Phase);
			Stroke(11 * U, 11 * V, 17 * U, 17 * V, 4, Shadow);
			Stroke(12 * U, 12 * V, 17 * U, 17 * V, 2.6, 0xeff5ee);
			Dot(17 * U, 17 * V, 1.7, 0xff3c22);
		}
	}
}

void OrdnancePainter::Band(double Radius, double Start, double Length, double Thickness, int Rgb, int Alpha)
{
	const int Steps = std::max(4, static_cast<int>(std::ceil(Length * 7)));

	for (int I = 0; I <= Steps; ++I)
	{
		const double Angle = Start + Length * I / Steps;
		Canvas->PathLineTo(Point(Radius * std::cos(Angle), Radius * std::sin(Angle)));
	}

	Canvas->PathStroke(Color(Rgb, Alpha), static_cast<float>(Thickness * Scale));
}

ImU32 OrdnancePainter::Color(int Rgb, int Alpha) const
{
	return IM_COL32((Rgb >> 16) & 255, (Rgb >> 8) & 255, Rgb & 255, static_cast<int>(Alpha * Fade + 0.5));
}

void OrdnancePainter::Dot(double X, double Y, double Radius, int Rgb, int Alpha)
{
	Canvas->AddCircleFilled(Point(X, Y), static_cast<float>(Radius * Scale), Color(Rgb, Alpha));
}

void OrdnancePainter::Flare(double Radius, int Rgb)
{
	Dot(0, 0, Radius * 1.68, Rgb, 22);
	Dot(0, 0, Radius * 1.42, Rgb, 42);
	Dot(0, 0, Radius * 1.2, Rgb, 70);
}

void OrdnancePainter::Lens(double X, double Y, double Radius, int Top, int Bottom)
{
	const int First = Canvas->VtxBuffer.Size;
	Dot(X, Y, Radius, Top);
	ShadeFace(Canvas, Scale, First, Point(X, Y), Radius, Top, Bottom);
}

ImVec2 OrdnancePainter::Point(double X, double Y) const
{
	return ImVec2(
		Origin.x + static_cast<float>((C * X - S * Y) * Scale), Origin.y + static_cast<float>((S * X + C * Y) * Scale));
}

void OrdnancePainter::Ring(double Radius, double Thickness, int Rgb, int Alpha)
{
	Canvas->AddCircle(
		Origin, static_cast<float>(Radius * Scale), Color(Rgb, Alpha), 0, static_cast<float>(Thickness * Scale));
}

void OrdnancePainter::Stroke(double X, double Y, double U, double V, double Width, int Rgb, int Alpha)
{
	Canvas->AddLine(Point(X, Y), Point(U, V), Color(Rgb, Alpha), static_cast<float>(Width * Scale));
}

void Stage::DrawRound(const World::Round& Shot, Vec Position, int Upgrade, double Time, double Scale, double Fade)
{
	if (Scale <= 0 || Fade <= 0 || Ratio <= 0)
	{
		return;
	}

	const double Angle = Shot.Angle * std::numbers::pi / 180;
	OrdnancePainter Painter(Canvas, Pixel(Position.X, Position.Y), Scale * Ratio, Angle, std::min(1.0, Fade));
	Painter.Draw(Shot, Upgrade, std::max(0.0, Time - Shot.Birth));
}
