#include "Combat.h"
#include "Session.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

static void Require(bool Pass, const std::string& Message)
{
	if (!Pass)
	{
		throw std::runtime_error(Message);
	}
}

// The archived scenarios supply just four inputs. No original frame,
// random tape, target selection or expected outcome enters the simulation.
class ClockTests final
{
	public:
		static void Boundaries();
		static void Pacing(const std::string& Name, bool Trace);

	protected:
		static std::string Snapshot(const Session& Game);
};

void ClockTests::Boundaries()
{
	EventWindow Window(0, FrameClock::StepSize());
	Window.Consider(0.013);
	Window.Consider(0.004);
	Window.Consider(0.005);
	Window.Consider(0);
	Require(Window.GetEnd() == 240000, "minimum positive deadline");
	Session Game;
	SessionRules Rules;
	Rules.Mode = GameMode::SuperSandbox;
	Rules.Mods = {{"GameSettings.attacker_spacing", 103},
		{"GameSettings.attacker_energy", 1000000},
		{"TurretGreen.weapon_rate", 220},
		{"TurretGreen.weapon_must_face", 0},
		{"TurretGreen.weapon_range", 800}};
	Require(Game.Start(Session::Maps().front(), Rules), "open clock test");
	const int Id = Game.Build(1, {160, 310});
	Require(Id > 0 && Game.SendWave(), "clock test inputs");
	Game.Step(4.0 / 60);
	Require(Game.FindTower(Id)->LastUpdate == 0, "no early scan");
	Game.Step(1.0 / 60);
	Require(std::abs(Game.FindTower(Id)->LastUpdate - 0.070) < 1e-10, "70 ms scan inside tick five");
	Game.Step(10.0 / 60);
	const World& State = Game.GetWorld();
	Require(State.Enemies.size() == 1 && State.Enemies[0].SpawnTime == 0.2, "precise first spawn");
	Game.Step(0.1);
	Require(
		State.Enemies.size() == 2 && std::abs(State.Enemies[1].SpawnTime - 0.303) < 1e-10, "non-grid mod spawn period");
	Require(Game.FindTower(Id)->Shots == 1 && std::abs(Game.FindTower(Id)->LastShot - 60.0 / 220) < 1e-8,
		"exact reload while locked");
	Game.Step(0.65);
	Require(Game.FindTower(Id)->Shots == 3 && std::abs(Game.FindTower(Id)->LastShot - 180.0 / 220) < 3e-8,
		"noninteger cooldown cadence");
	Require(std::abs(Game.FindTower(Id)->LastUpdate - 0.98) < 1e-9, "independent scan phase");
	Game.Pause(true);
	Game.Step(30);
	Require(State.Time == 1, "pause accumulated simulation debt");
	Game.Pause(false);
	Game.Step(1.0 / 120);
	Require(State.Time == 1 && std::abs(Game.DisplayTime() - 121.0 / 120) < 1e-10,
		"sub-step rendering without gameplay advancement");
	Game.Step(1.0 / 120);
	Require(State.Time == 61.0 / 60, "resume fixed clock");
	const Vec End = State.Enemies.front().Pos;
	const Vec Start = Game.DisplayPosition(State.Enemies.front());
	Game.Step(1.0 / 120);
	const Vec Middle = Game.DisplayPosition(State.Enemies.front());
	Require(
		std::abs(End.X - Start.X) > 0.01 && std::abs(2 * Middle.X - Start.X - End.X) < 1e-8, "render interpolation");
	Session Cannon;
	Rules.Mods["TurretBlue.weapon_must_face"] = 0;
	Rules.Mods["TurretBlue.weapon_range"] = 800;
	Require(Cannon.Start(Session::Maps().front(), Rules) && Cannon.Build(0, {160, 310}) > 0 && Cannon.SendWave(),
		"cannon scene");
	Cannon.Step(41.0 / 60);
	const World& Battle = Cannon.GetWorld();
	Require(Battle.Rounds.size() == 1 && std::abs(Battle.Rounds.front().Birth - 60.0 / 88) < 1e-8, "sub-step launch");
	const Vec Origin = Combat::FirePoint(Battle.Towers.front());
	const Vec Shell = Cannon.DisplayPosition(Battle.Rounds.front());
	Require(std::hypot(Shell.X - Origin.X, Shell.Y - Origin.Y) < 1e-8, "interpolate from the muzzle");
	double Angle = -179;
	const double West = Combat::Bearing({100, 100}, {70, 100});
	Require(Combat::Turn(Angle, West, 6), "shortest turn across west");
	Angle = 179;
	Require(Combat::Turn(Angle, -179, 2) && Angle == -179, "rotation ends on exact angular budget");
	Tower Launcher;
	Launcher.Type = 2;
	Launcher.Pos = {160, 310};
	Launcher.Shots = 1;
	Launcher.Angle = -117;
	const Vec Port = Combat::FirePoint(Launcher);
	Require(std::abs(Port.X - 145.9) <= 0.051 && std::abs(Port.Y - 302.25) <= 0.051, "muzzle orientation");
}

void ClockTests::Pacing(const std::string& Name, bool Trace)
{
	std::ifstream Source(Name + ".csv");
	std::string Line;
	std::getline(Source, Line);
	std::getline(Source, Line);
	Source.close();
	std::replace(Line.begin(), Line.end(), ',', ' ');
	std::istringstream Input(Line);
	SessionRules Rules;
	int Build = 0;
	int Wave = 0;
	int Type = 0;
	Require(static_cast<bool>(Input >> Rules.Seed >> Build >> Wave >> Type) && Build >= 0 && Wave >= Build &&
			(Type == 0 || Type == 2),
		Name + " bad scenario");
	Session Initial;
	Require(Initial.Start(Session::Maps().front(), Rules), Name + " cannot start");
	Initial.Step(Build / 1000.0);
	Require(Initial.Build(Type, {160, 310}) > 0, Name + " cannot build");
	Initial.Step((Wave - Build) / 1000.0);
	Require(Initial.SendWave(), Name + " cannot send wave");
	const double Start = Initial.GetWorld().Time;
	std::vector<std::string> Reference;

	for (const int Fps : {60, 30, 144, 165, 240, 0})
	{
		Session Game = Initial;
		const World& State = Game.GetWorld();
		const int Frames = Fps == 0 ? 15 : Fps;
		int Shots = 0;
		int Kills = 0;

		for (int Second = 0; Second < 12; ++Second)
		{
			for (int Frame = 0; Frame < Frames; ++Frame)
			{
				// A long render hitch followed by short frames, in groups of eight ticks.
				Game.Step(Fps == 0 ? (Frame % 3 == 0 ? 10 : 1) / 60.0 : 1.0 / Fps);

				if (Trace && Fps == 60 && (State.Shots != Shots || State.Kills != Kills))
				{
					const Tower& Gun = State.Towers.front();
					std::cout << Name << ',' << State.Shots << ',' << State.Kills << ',' << std::setprecision(12)
							  << (Gun.LastShot - Start) * 1000 << ',' << (State.Time - Start) * 1000 << ','
							  << State.Seed << '\n';
					Shots = State.Shots;
					Kills = State.Kills;
				}
			}

			Require(std::abs(State.Time - Start - Second - 1) < 1e-8, Name + " elapsed");
			const std::string Sample = Snapshot(Game);

			if (Fps == 60)
			{
				Reference.push_back(Sample);
			}
			else
			{
				Require(Sample == Reference[Second], Name + " differs at " + std::to_string(Fps) + " Hz");
			}
		}

		Require(State.Shots > 0 && State.Kills > 0 && State.Seed == Rules.Seed, Name + " inactive battle");
	}
}

std::string ClockTests::Snapshot(const Session& Game)
{
	const World& State = Game.GetWorld();
	std::ostringstream Out;
	Out << std::hexfloat << State.Time << ' ' << State.Seed << ' ' << State.Cash << ' ' << State.Lives << ' '
		<< State.Shots << ' ' << State.Kills << ' ' << State.Wave << ' ' << State.Combos;

	for (const Tower& Gun : State.Towers)
	{
		Out << " T " << Gun.Angle << ' ' << Gun.TargetId << ' ' << Gun.NextShot << ' ' << Gun.LastUpdate;
	}

	for (const Enemy& Unit : State.Enemies)
	{
		Out << " E " << Unit.Id << ' ' << Unit.Pos.X << ' ' << Unit.Pos.Y << ' ' << Unit.Hp << ' ' << Unit.Goal.X << ' '
			<< Unit.Goal.Y << ' ' << Unit.Waypoint << ' ' << Unit.Slow << ' ' << Unit.Progress;
	}

	for (const World::Round& Shot : State.Rounds)
	{
		Out << " P " << Shot.Pos.X << ' ' << Shot.Pos.Y << ' ' << Shot.Angle << ' ' << Shot.Target << ' ' << Shot.Birth;
	}

	for (const Effect& Item : State.Effects)
	{
		Out << " V " << Item.Type << ' ' << Item.From.X << ' ' << Item.From.Y << ' ' << Item.Start << ' ' << Item.End;
	}

	return Out.str();
}

int main(int Count, char** Arguments)
{
	try
	{
		ClockTests::Boundaries();
		const bool Trace = Count > 1 && std::string(Arguments[1]) == "--standalone";
		const int First = Trace ? 2 : 1;
		Require(Count > First, "missing scenario");

		if (Trace)
		{
			std::cout << "Case,Shots,Kills,ShotMs,SampleMs,Seed\n";
		}

		for (int Index = First; Index < Count; ++Index)
		{
			ClockTests::Pacing(Arguments[Index], Trace);
		}

		if (!Trace)
		{
			std::cout << Count - First << " scenarios at five display rates and uneven frame pacing passed\n";
		}
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << '\n';
		return 1;
	}

	return 0;
}
