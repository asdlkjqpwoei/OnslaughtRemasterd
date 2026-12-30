#include "TestSuites.h"
#include "Catalog.h"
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
		static void Approach();
		static void Boundaries();
		static void Firing();
		static void Pacing(const std::string& Name, bool Trace);
		static void RapidFire();
		static void Turning();

	protected:
		static std::string Snapshot(const Session& Game);
};

void ClockTests::Approach()
{
	Session Game;
	SessionRules Rules;
	Rules.Mode = GameMode::SuperSandbox;
	Require(Game.Start(Session::Maps().front(), Rules) && Game.Build(0, {160, 310}) > 0, "build idle cannon");
	Game.Step(2);
	Require(Game.SendWave(), "send approaching enemy");
	const Tower& Gun = Game.GetWorld().Towers.front();
	const double Ready = Gun.NextShot;
	double Previous = Game.DisplayAngle(Gun);
	int Turns = 0;

	for (int Frame = 0; Frame < 180 && Gun.Shots == 0; ++Frame)
	{
		Game.Step(1.0 / 60);
		const double Angle = Game.DisplayAngle(Gun);
		const double Travel = std::abs(std::remainder(Angle - Previous, 360.0));
		Require(Travel <= Gun.TurnSpeed / 60 + 1e-6, "approach avoids a first-shot snap");

		if (Gun.Shots == 0 && Travel > 0)
		{
			Require(Gun.TargetId < 0 && Gun.NextShot == Ready, "pre-turn cannot lock or reload");
			++Turns;
		}

		Previous = Angle;
	}

	Require(Turns > 1 && Gun.Shots == 1 && std::abs(Gun.LastShot - Gun.LastUpdate) < FrameClock::Precision(),
		"fire on first eligible scan");

	Combat::Approach Incoming;
	Incoming.Horizon = 1;
	Tower Idle;
	Idle.Range = 100;
	Idle.LastUpdate = 0;
	Enemy Unit;
	Unit.LegDuration = 1;
	Unit.LegSpeed = 100;
	Unit.Pos = {100, -50};
	Unit.Goal = {100, 50};
	Combat::ConsiderApproach(Incoming, Idle, Unit, Combat::Distance(Idle.Pos, Unit.Pos), 0);
	Require(Incoming.Delay < 0, "ignore an enemy tangent to range");
	Unit.Pos = {101, 0};
	Unit.Goal = {1, 0};
	Combat::ConsiderApproach(Incoming, Idle, Unit, 101, 0);
	Unit.Pos = {0, 106};
	Unit.Goal = {0, 6};
	Combat::ConsiderApproach(Incoming, Idle, Unit, 106, 0);
	Require(Incoming.Delay == Settings::Get().ScanPeriod && Incoming.Angle == 0, "keep earliest entry within a scan");

	Incoming = {};
	Incoming.Horizon = 1;
	Unit.Pos = {0, 117};
	Unit.Goal = {0, 17};
	Combat::ConsiderApproach(Incoming, Idle, Unit, 117, 0);
	Require(std::abs(Incoming.Delay - 0.21) < 1e-8 && Incoming.Angle == 90,
		"spread a pre-turn over all three scans before a legal shot");
}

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
		{"TurretGreen.weapon_must_face", 1},
		{"TurretGreen.weapon_rotate", 1},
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
	Rules.Mods["TurretBlue.weapon_rotate"] = 1;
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

void ClockTests::Firing()
{
	SessionRules Rules;
	Rules.Mode = GameMode::SuperSandbox;
	Rules.Mods = {{"GameSettings.attacker_energy", 1000000},
		{"TurretBlue.weapon_range", 800},
		{"TurretGreen.weapon_range", 800},
		{"TurretRed.weapon_range", 800}};

	for (int Fps : {30, 60, 144, 180, 240})
	{
		for (int Type : {0, 1, 2, 12, 13, 14})
		{
			Session Game;
			Require(Game.Start(Session::Maps().front(), Rules) && Game.Build(Type, {160, 310}) > 0 && Game.SendWave(),
				"open firing test");
			const Tower& Gun = Game.GetWorld().Towers.front();
			const double Muzzle = Catalog::Get().Towers[Type].Muzzle;
			const int Required = Type == 2 ? 4 : 1;

			for (int I = 0; I < Fps * 8 && Gun.Shots < Required; ++I)
			{
				const int Previous = Gun.Shots;
				Game.Step(1.0 / Fps);

				if (Previous == Gun.Shots)
				{
					continue;
				}

				const double Visible = Game.DisplayAngle(Gun);
				Require(Game.IsFiringFrame(Gun) && Visible == Gun.FireAngle, "first firing frame faces the launch");
				Vec Tip = Combat::Forward(Gun.Pos, Visible, Muzzle);

				if (Type == 2)
				{
					Tip = Combat::Forward(Tip, Visible + 90, Settings::Get().RocketPorts[Gun.Shots - 1]);
				}

				Require(Combat::Distance(Tip, Gun.LastMuzzle) < 1e-8, "visible muzzle coincides with launch port");

				for (const World::Round& Shot : Game.GetWorld().Rounds)
				{
					if (Shot.Owner == Gun.Id && Shot.Birth == Gun.LastShot && Shot.LastMotion == 0)
					{
						Require(std::abs(std::remainder(Shot.Angle - Visible, 360.0)) < 1e-8,
							"new projectile leaves along the barrel");
					}
				}
			}

			Require(Gun.Shots >= Required, "firing test must exercise each weapon");
		}
	}

	for (const bool MustFace : {false, true})
	{
		Tower Launcher;
		Launcher.Type = 2;
		Launcher.Angle = -90;
		Launcher.TurnSpeed = 1;
		Launcher.MustFace = MustFace;
		Launcher.NextShot = 1.25;
		Enemy Target;
		Target.Pos = {0, 100};
		Combat::Aim(Launcher, Target, 1);
		Require(std::abs(Combat::FacingAt(Launcher, 1.125)) < 1e-8, "half-turn uses the remaining reload");
		Require(Combat::FacingAt(Launcher, Launcher.NextShot) == 90, "aimed before the firing event");

		Target.Pos = {-100, 0};
		Combat::Aim(Launcher, Target, 1.125);
		Require(std::abs(Combat::FacingAt(Launcher, 1.125)) < 1e-8, "retarget without jumping");
		Require(Combat::FacingAt(Launcher, 1.1875) == 90, "retarget doubles the turn speed");
		Require(Combat::FacingAt(Launcher, Launcher.NextShot) == 180, "retarget keeps the same deadline");

		Target.Pos = {100, 0};
		Require(Combat::Aim(Launcher, Target, Launcher.NextShot) && Launcher.Angle == 0 &&
				Combat::FacingAt(Launcher, Launcher.NextShot) == 0,
			"a new target on the firing event cannot delay a loaded weapon");
	}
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

void ClockTests::RapidFire()
{
	Session Game;
	SessionRules Rules;
	Rules.Mode = GameMode::SuperSandbox;
	Rules.Mods = {{"GameSettings.attacker_energy", 1000000},
		{"TurretBlue.weapon_rate", 1200},
		{"TurretBlue.weapon_range", 800},
		{"TurretBlue.weapon_rotate", 1}};
	Require(Game.Start(Session::Maps().front(), Rules), "open rapid fire test");
	const int Id = Game.Build(0, {160, 310});
	Require(Id > 0 && Game.ToggleLock(Id) && Game.SendWave(), "enable reacquisition");
	const Tower& Gun = *Game.FindTower(Id);

	for (int Frame = 0; Frame < 120; ++Frame)
	{
		const int Previous = Gun.Shots;
		Game.Step(1.0 / 60);

		if (Gun.Shots != Previous)
		{
			Require(std::abs(Gun.LastShot - (0.21 + Previous * 0.05)) < 1e-8, "reload faster than scan period");
			Require(Game.DisplayAngle(Gun) == Gun.FireAngle, "rapid shot still faces the muzzle");
		}
	}

	Require(Gun.Shots == 36, "reacquisition cannot skip a reload");
}

void ClockTests::Turning()
{
	Tower Gun;
	Gun.Angle = 179;
	Combat::SetFacing(Gun, -179, 1);
	const double Half = 1 + Settings::Get().ScanPeriod / 2;
	const double Middle = Combat::FacingAt(Gun, Half);
	Require(std::abs(std::abs(Middle) - 180) < 1e-8 && Gun.Angle == -179, "wrap via west without changing aim");
	Combat::SetFacing(Gun, 140, Half);
	Require(std::abs(Combat::FacingAt(Gun, Half) - Middle) < 1e-8, "retarget from the current visible pose");
	Require(std::abs(Combat::FacingAt(Gun, Half + Settings::Get().ScanPeriod) - 140) < 1e-8, "finish the new turn");

	Session Smooth;
	SessionRules Rules;
	Rules.Mode = GameMode::SuperSandbox;
	Require(Smooth.Start(Session::Maps().front(), Rules), "open turn test");
	const int Id = Smooth.Build(11, {160, 310});
	Require(Id > 0, "build idle targeter");
	const Tower& Targeter = *Smooth.FindTower(Id);
	Require(Smooth.DisplayAngle(Targeter) == -90, "initial pose");
	Smooth.Step(0.25);
	Session Coarse = Smooth;
	double Previous = Smooth.DisplayAngle(Targeter);
	int Crossings = 0;

	// Four and a fraction simulation steps separate scans. All intervening frames must move.
	for (int Frame = 0; Frame < 540; ++Frame)
	{
		Smooth.Step(1.0 / 180);
		const double Angle = Smooth.DisplayAngle(Targeter);
		const double Advance = std::remainder(Angle - Previous, 360.0);
		Require(std::abs(Advance - 0.5) < 1e-6, "smooth 180 Hz idle turn through scan deadlines");

		if (Angle < Previous)
		{
			++Crossings;
		}

		if (Frame == 42)
		{
			Smooth.Pause(true);
			Smooth.Step(3);
			Require(Smooth.DisplayAngle(Targeter) == Angle, "pause freezes the in-between pose");
			Smooth.Pause(false);
		}

		Previous = Angle;
	}

	Coarse.Step(3);
	const Tower& Other = *Coarse.FindTower(Id);
	Require(Crossings == 1 && std::abs(Smooth.DisplayAngle(Targeter) - Coarse.DisplayAngle(Other)) < 1e-8 &&
			Targeter.Angle == Other.Angle,
		"turning is independent of render pacing");

	Session Cannon;
	Rules.Mods = {{"TurretBlue.weapon_range", 800}, {"GameSettings.attacker_energy", 1000000}};
	Require(Cannon.Start(Session::Maps().front(), Rules) && Cannon.Build(0, {160, 310}) > 0 && Cannon.SendWave(),
		"open tracking test");
	Cannon.Step(0.25);
	const Tower& Tracked = Cannon.GetWorld().Towers.front();
	const double Initial = Cannon.DisplayAngle(Tracked);
	const double Aim = Tracked.Angle;
	Cannon.Step(1.0 / 120);
	Require(Tracked.Angle == Aim && Cannon.DisplayAngle(Tracked) != Initial, "tracking between simulation ticks");
}

std::string ClockTests::Snapshot(const Session& Game)
{
	const World& State = Game.GetWorld();
	std::ostringstream Out;
	Out << std::hexfloat << State.Time << ' ' << State.Seed << ' ' << State.Cash << ' ' << State.Lives << ' '
		<< State.Shots << ' ' << State.Kills << ' ' << State.Wave << ' ' << State.Combos;

	for (const Tower& Gun : State.Towers)
	{
		Out << " T " << Gun.Angle << ' ' << std::round(Game.DisplayAngle(Gun) * 1e6) << ' ' << Gun.TargetId << ' '
			<< Gun.NextShot << ' ' << Gun.LastUpdate;
	}

	for (const Enemy& Unit : State.Enemies)
	{
		Out << " E " << Unit.Id << ' ' << Unit.Pos.X << ' ' << Unit.Pos.Y << ' ' << Unit.Hp << ' ' << Unit.Goal.X << ' '
			<< Unit.Goal.Y << ' ' << Unit.Waypoint << ' ' << Unit.Slow << ' ' << Unit.TazerPenalty << ' '
			<< Unit.TazerUntil << ' ' << Unit.GasUntil << ' ' << Unit.ImpactSlow << ' ' << Unit.RecoveryAt << ' '
			<< Unit.Progress;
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

int TestSuites::RunClock(int Count, char** Arguments)
{
	try
	{
		ClockTests::Approach();
		ClockTests::Boundaries();
		ClockTests::Firing();
		ClockTests::RapidFire();
		ClockTests::Turning();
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
