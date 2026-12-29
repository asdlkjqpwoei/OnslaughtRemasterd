#include "TestSuites.h"
#include "Session.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <source_location>
#include <string>

static void Require(bool Condition, std::source_location Location = std::source_location::current())
{
	if (!Condition)
	{
		std::fprintf(
			stderr, "Session check failed at %s(%u)\n", Location.file_name(), static_cast<unsigned>(Location.line()));
		std::exit(EXIT_FAILURE);
	}
}

static Level Straight()
{
	return {"Test", {{0, 100}, {300, 100}, {600, 100}}, {600, 60}};
}

static void TestCash()
{
	constexpr int Limit = std::numeric_limits<int>::max();
	Session Game;
	const World& State = Game.GetWorld();
	Require(!Game.SetCash(100) && State.Cash == 0);
	SessionRules Rules;
	Rules.Mods = {{"GameSettings.starting_cash_easy", 501}};
	Require(Game.Start(Straight(), Rules) && State.Cash == 501);
	Require(!Game.SetCash(-1) && State.Cash == 501);
	Require(Game.SetCash(0) && State.Cash == 0 && !Game.CanBuild(1, {40, 155}));
	Require(Game.SetCash(15));
	const int Id = Game.Build(1, {40, 155});
	Require(Id > 0 && State.Cash == 0 && State.Spent == 15);

	Game.Pause(true);
	Require(Game.SetCash(Limit) && State.Cash == Limit && Game.IsPaused());
	Require(State.Spent == 15 && Game.FindTower(Id)->Paid == 15 && !Game.Sell(Id));
	Game.Pause(false);
	Require(Game.SendWave());
	Game.Step(2);
	Require(State.Kills > 0 && State.Cash == Limit && State.Rewards.empty());
	const std::int64_t Score = Game.GetScore();
	Require(Game.SetCash(20) && State.Cash == 20 && Game.GetScore() == Score);
	Require(Game.Upgrade(Id, 0) && State.Cash == 0 && State.Spent == 35 && Game.FindTower(Id)->Paid == 35);

	Require(Game.SetCash(Limit) && Game.Start(State.Map, Game.GetRules()));
	Require(State.Cash == 501 && State.Spent == 0 && State.Towers.empty());
}

static void TestCatalog()
{
	const std::vector<Level>& Maps = Session::Maps();
	Require(Maps.size() == 13 && Maps[0].Name == "Classic" && Maps[12].Name == "Quick Tutorial");
	Require(Maps[0].Path[2].X == 300.45 && Maps[0].Base.Y == 75.7 && Maps[11].Path.back().X == 184.9);
	constexpr std::size_t Counts[] = {13, 12, 12, 31, 15, 14, 16, 16, 2, 18, 37, 34, 4};
	Session Game;

	for (std::size_t Index = 0; Index < Maps.size(); ++Index)
	{
		Require(Maps[Index].Path.size() == Counts[Index]);
		Require(Game.Start(Maps[Index]));
		Require(Game.SendWave());
		Game.Step(0.2);
		Require(Game.GetWorld().Enemies.size() == 1);
		const Enemy& First = Game.GetWorld().Enemies.front();
		Require(std::abs(First.Pos.X - Maps[Index].Path[0].X) <= 9.01);
		Require(std::abs(First.Pos.Y - Maps[Index].Path[0].Y) <= 9.01);
	}

	Require(!Game.Start({}));
	Require(Game.GetWorld().Wave == 1);
	Require(Game.Start(Game.GetWorld().Map, Game.GetRules()));
	Require(Game.GetWorld().Map.Name == "Quick Tutorial" && Game.GetWorld().Wave == 0);
	Require(Session::Challenges().size() == 14 && Session::Challenges().front().Name == "Warmup");
	Require(Session::Challenges().back().Name == "Smollocks");
	Require(Session::Tutorial().size() == 36 && Session::Tutorial()[14].Target == "Cash");
}

static void TestChallenge()
{
	SessionRules Rules;
	Rules.Mode = GameMode::Challenge;
	Session Game;

	for (const Challenge& Preset : Session::Challenges())
	{
		Rules.Goal = Preset;
		Require(Game.Start(Straight(), Rules));
		Require(Game.GetWorld().Cash == Preset.Cash && Game.GetRules().Rank == Preset.Rank);
		Require(Game.SendWave());
		Game.Step(0.2);
		Require(Game.GetWorld().Enemies.size() == 1);
		Require(Game.GetWorld().Enemies.front().Speed == Preset.Speeds.front());
	}

	Rules.Goal = Session::Challenges().front();
	Rules.WaveInterval = 90;
	Require(Game.Start(Straight(), Rules));
	Game.Step(59);
	Require(Game.GetOutcome() == Outcome::Playing && std::abs(Game.GetTimeLeft() - 1.0) < 0.001);
	Game.Step(1);
	Require(Game.GetOutcome() == Outcome::Playing && !Game.SendWave() && Game.GetTimeLeft() == 0);
	Game.Step(1);
	Require(Game.GetOutcome() == Outcome::Won && Game.GetProgress().ChallengesWon[0]);

	Rules.Goal = {"custom", Difficulty::Hard, 500, 0, 2, 0, 1, {1, 3}, {40, 90}};
	Require(Game.Start(Straight(), Rules));
	Require(Game.Build(0, {100, 300}) > 0);
	Require(Game.Build(1, {150, 300}) == -1);
	Require(Game.SendWave() && Game.SendWave() && !Game.SendWave());
	Game.Step(0.2);
	const World& State = Game.GetWorld();
	Require(State.Enemies.size() == 2);
	Require(State.Enemies[0].Speed == 40 && State.Enemies[0].Bounty == 10 && State.Enemies[0].Hp == 140);
	Require(State.Enemies[1].Speed == 90 && State.Enemies[1].Bounty == 7 && State.Enemies[1].Type == 1);
	Require(Game.GetOutcome() == Outcome::Playing);
	Game.Step(25);
	Require(Game.GetOutcome() == Outcome::Won && State.Lives == 6 && State.Kills == 0);

	Rules.Goal = {"Cycle", Difficulty::Easy, 30, 0, 0, 0, 0, {1, 2, 3}, {40, 90}};
	Require(Game.Start(Straight(), Rules));

	for (int Number = 0; Number < 6; ++Number)
	{
		Require(Game.SendWave());
	}

	Game.Step(0.2);
	Require(State.Enemies.size() == 6);

	for (int Number = 0; Number < 6; ++Number)
	{
		const Enemy& Unit = State.Enemies[Number];
		const double Factor = 10.0 / (Number % 3 + 1);
		Require(Unit.Speed == (Number % 2 ? 90 : 40));
		Require(Unit.Bounty == static_cast<int>(std::round((Number + 1) * Factor)));
		Require(std::abs(Unit.Scale - (1 + 0.06 * (Factor - 1))) < 1e-8);
		Require(std::abs(Unit.Hp - 10 * std::pow(1.3, Number + 1) * Factor) < 1e-8);
	}

	Rules.Goal = {"custom", Difficulty::Easy, 30, 1, 0, 1};
	Require(Game.Start(Straight(), Rules));
	Game.Step(1);
	Require(Game.GetOutcome() == Outcome::Lost && !Game.SendWave());
	Require(!Game.SetCash(0) && State.Cash == 30);
	Rules.Goal.Sizes.clear();
	Require(!Game.Start(Straight(), Rules));

	Rules.Goal = {"custom", Difficulty::Easy, 30, 1};
	Require(Game.Start(Straight(), Rules));
	Require(Game.Build(1, {40, 155}) > 0);
	Require(Game.SendWave());

	for (int Frame = 0; Frame < 120 && State.Kills == 0; ++Frame)
	{
		Game.Step(1.0 / 60.0);
	}

	Require(State.Kills > 0 && Game.GetOutcome() == Outcome::Playing && !Game.SendWave());
	Require(!State.Rewards.empty() && State.Rewards.back().Amount == 1);
	Game.Step(22);
	Require(Game.GetOutcome() == Outcome::Won);
	Require(!Game.SetCash(0));
	Require(State.Cash == 15 + State.Kills && Game.GetScore() == 15 * State.Kills);
}

static void TestCollisions()
{
	Session Game;
	const Level Map{"Bounds", {{50, 350}, {500, 350}}, {200, 100}};
	Require(Game.Start(Map));
	Require(Game.CanBuild(0, {18, 18}) && Game.CanBuild(0, {702, 462}));
	Require(!Game.CanBuild(0, {18, 17.95}) && !Game.CanBuild(0, {702.05, 462}));
	Require(!Game.CanBuild(0, {120, 315.5}) && Game.CanBuild(0, {120, 315.45}));
	Require(!Game.CanBuild(0, {534.5, 350}) && Game.CanBuild(0, {534.55, 350}));

	// One probe touches the upper-left quadratic corner, the upper round detail and each square.
	Require(!Game.CanBuild(0, {183, 114.25}) && Game.CanBuild(0, {183, 113.8}));
	Require(!Game.CanBuild(0, {210, 84}) && Game.CanBuild(0, {210, 82}));
	Require(!Game.CanBuild(0, {218, 81.5}) && Game.CanBuild(0, {217.5, 81.5}));
	Require(!Game.CanBuild(0, {313, 198}) && Game.CanBuild(0, {313, 198.2}));
	Require(!Game.CanBuild(0, {340, 163}) && Game.CanBuild(0, {341, 163}));

	const Level Slanted{"Slanted", {{100, 100}, {400, 400}}, {500, 220}};
	Require(Game.Start(Slanted));
	Require(!Game.CanBuild(0, {200, 248.75}) && Game.CanBuild(0, {200, 248.85}));
}

static void TestDeadlines()
{
	Session Game;
	SessionRules Rules;
	Rules.Mode = GameMode::Challenge;
	Rules.Goal = {"Last", Difficulty::Easy, 30, 0, 1, 2, 0, {1}, {60}};
	const Level Short{"Short", {{0, 100}, {12, 100}}, {500, 20}};
	Require(Game.Start(Short, Rules) && Game.SendWave());
	Game.Step(1.99);
	Require(Game.GetWorld().Lives == 9 && Game.GetOutcome() == Outcome::Playing);
	Game.Step(0.01);
	Require(Game.GetOutcome() == Outcome::Lost);

	Require(Game.Start(Short, Rules) && Game.SendWave());
	Require(!Game.SendWave() && Game.GetWorld().Wave == 1);
	Game.Step(0.99);
	Require(Game.GetOutcome() == Outcome::Playing);
	Game.Step(0.01);
	Require(Game.GetOutcome() == Outcome::Won);

	Rules.Follow = true;
	Require(Game.Start(Short, Rules) && Game.SendWave());
	Game.Step(2.5);
	Require(Game.GetOutcome() == Outcome::Won && Game.GetWorld().Lives == 9);
}

static void TestEnemyMotion()
{
	Session Game;
	SessionRules Rules;
	Rules.Mode = GameMode::SuperSandbox;
	Rules.Mods = {
		{"GameSettings.wave_size", 1}, {"GameSettings.attacker_energy", 100}, {"TurretYellow.weapon_poison", 10}};
	Require(Game.Start(Straight(), Rules) && Game.SendWave());
	Game.Step(0.2);
	const World& State = Game.GetWorld();
	const Enemy& Unit = State.Enemies.front();
	const Vec Start = Unit.Pos;
	const double Duration = std::hypot(300 - Start.X, 100 - Start.Y) / 60;
	Require(std::abs(Unit.LegDuration - Duration) < 1e-9);
	Require(Unit.SpawnTime == 0.2 && Unit.Progress == 0);
	Game.Step(1.0 / 60);
	Require(std::abs(Unit.Pos.X - std::lerp(Start.X, Unit.Goal.X, (1.0 / 60) / Duration)) < 1e-9);
	Require(Unit.Progress > 0);
	Game.Step((std::floor(Duration * 60) - 1) / 60);
	Require(Unit.Waypoint == 1);
	const Vec Goal = Unit.Goal;
	Game.Step(1.0 / 60);
	Require(Unit.Waypoint == 2 && Unit.LegOrigin.X == Goal.X && Unit.LegOrigin.Y == Goal.Y);
	Require(std::abs(Unit.LegStart - 0.2 - Duration) < 1e-9);

	Require(Game.Start(Straight(), Rules));
	const int Id = Game.Build(3, {60, 145});
	Require(Id > 0 && Game.FindTower(Id)->Angle == 0 && Game.SendWave());
	Game.Step(1.5);
	Require(State.Enemies.size() == 1);
	const Enemy& Slowed = State.Enemies.front();
	Require(Slowed.Slow < 1 && Slowed.LegSlow == Slowed.Slow && Slowed.LegStart > Slowed.SpawnTime);
	const double Slower = Slowed.Slow;
	const double Restarted = Slowed.LegStart;
	const std::uint32_t Redirects = Slowed.Redirects;
	Game.Step(0.5);
	Require(State.Shots == 2 && Slowed.Slow == Slower && Slowed.LegStart == Restarted && Slowed.Redirects == Redirects);
	Require(Game.Sell(Id));
	Game.Step(1);
	Require(Slowed.Slow == 1 && Slowed.LegSlow == 1 && Slowed.LegStart > Restarted);
}

static void TestLaserCadence()
{
	Session Game;
	SessionRules Rules;
	Rules.Mode = GameMode::SuperSandbox;
	Rules.Mods = {{"GameSettings.wave_size", 1},
		{"GameSettings.attacker_energy", 1000000},
		{"TurretGreen.weapon_rate", 190},
		{"TurretGreen.weapon_must_face", 0}};
	Require(Game.Start(Straight(), Rules));
	Require(Game.Build(1, {60, 150}) > 0);
	Require(Game.Build(1, {60, 230}) > 0);
	Require(Game.Build(1, {60, 310}) > 0);
	Require(Game.SendWave());
	Game.Step(2.25);
	const World& State = Game.GetWorld();
	Require(State.Shots == 21 && State.Towers[0].Assists == 0);

	for (const Tower& Gun : State.Towers)
	{
		Require(Gun.Shots == 7 && std::abs(Gun.LastShot - 7 * 60.0 / 190) < 7 * FrameClock::Precision());
	}

	Require(State.Towers[1].Assists == 7 && State.Towers[2].Assists == 7);

	// Both towers can reach the same moving enemy. Each should spend every cooldown on a direct shot.
	Require(Game.Start(Straight(), Rules));
	Require(Game.Build(1, {60, 145}) > 0);
	Require(Game.Build(1, {60, 55}) > 0);
	Require(Game.SendWave());
	Game.Step(2.25);
	Require(State.Shots == 14 && State.Enemies.size() == 1);

	for (const Tower& Gun : State.Towers)
	{
		Require(Gun.Shots == 7 && Gun.Assists == 0 && Gun.TargetId == State.Enemies.front().Id);
	}
}

static void TestMove()
{
	Session Game;
	SessionRules Rules;
	Rules.Mode = GameMode::SuperSandbox;
	Require(Game.Start(Straight(), Rules));
	const World& State = Game.GetWorld();
	const int Gun = Game.Build(0, {90, 220});
	Require(Gun > 0 && Game.FindTower(Gun)->Angle == -90);
	Require(!Game.CanMove(Gun, {300, 120}) && !Game.CanMove(Gun, {620, 120}));
	Require(Game.Move(Gun, {200, 220}) && !Game.Move(Gun, {210, 220}));
	Require(State.Spent == 510 && Game.FindTower(Gun)->Paid == 10);
	Require(!Game.CanBuild(0, {90, 220}) && !Game.CanBuild(0, {200, 220}));
	Game.Step(7.0 / 60);
	Require(!Game.FindTower(Gun)->Enabled && Game.FindTower(Gun)->Pos.X == 90);
	Game.Step(1.0 / 60);
	Require(!Game.FindTower(Gun)->Enabled && Game.FindTower(Gun)->Pos.X == 200);
	Require(Game.CanBuild(0, {90, 220}) && !Game.CanBuild(0, {200, 220}));
	Require(Game.Build(4, {160, 220}) > 0 && !Game.FindTower(Gun)->Enabled);
	Game.Step(8.0 / 60);
	Require(Game.FindTower(Gun)->Enabled);
	Require(Game.Move(Gun, {270, 220}) && Game.Sell(Gun));
	Require(Game.CanBuild(0, {270, 220}) && State.Rewards.size() == 1 && State.Rewards[0].Amount == 7);
	Game.Step(2);
	Require(State.Rewards.empty());
}

static void TestPrices()
{
	Session Game;
	SessionRules Rules;
	Rules.Mode = GameMode::SuperSandbox;
	Require(Game.Start(Straight(), Rules));
	const World& State = Game.GetWorld();
	constexpr int Prices[] = {
		10, 15, 20, 50, 2000, 5000, 1200, 1000, 3000, 8500, 3500, 1400, 12000, 12000, 12000, 5000};

	for (int Type = 0; Type < 16; ++Type)
	{
		const int Before = State.Cash;
		const int Id = Game.Build(Type, {100, 220});
		Require(Id > 0 && Game.FindTower(Id)->Paid == Prices[Type] && State.Cash == Before - Prices[Type]);
		Require(Game.Sell(Id));
		const int Refund = static_cast<int>(std::ceil(Prices[Type] * 0.7));
		Require(State.Cash == Before - Prices[Type] + Refund && State.Spent == 1000000 - State.Cash);
		Require(State.Rewards.back().Amount == Refund);
	}
}

static void TestEconomy()
{
	Session Game;
	Require(Game.Start(Straight()));
	const World& State = Game.GetWorld();
	Require(State.Cash == 30 && State.Lives == 10 && State.Towers.empty());
	Require(Game.IsUnlocked(3) && !Game.IsUnlocked(4) && !Game.IsUnlocked(-1));
	Require(!Game.CanBuild(3, {30, 40}) && !Game.CanBuild(4, {30, 40}));
	Require(!Game.CanBuild(0, {250, 100}) && !Game.CanBuild(0, {250, 130}));
	Require(!Game.CanBuild(0, {650, 110}) && !Game.CanBuild(0, {17, 40}));
	Require(!Game.CanBuild(0, {std::numeric_limits<double>::quiet_NaN(), 40}));
	Require(Game.CanBuild(0, {18, 40}));
	const int Id = Game.Build(0, {100, 200});
	Require(Id > 0 && State.Cash == 20 && State.Spent == 10);
	Require(!Game.CanBuild(0, {135, 200}) && Game.CanBuild(0, {136, 200}));
	Require(!Game.Upgrade(Id, 1) && !Game.Upgrade(Id, -1));
	Require(Game.Upgrade(Id, 0, true) && Game.FindTower(Id)->Upgrades[0] == 1);
	Require(State.Cash == 0 && Game.FindTower(Id)->Paid == 30);
	Game.Pause(true);
	Game.Step(50);
	Require(State.Time == 0.0 && !Game.SendWave() && !Game.Sell(Id));
	Game.Pause(false);
	Require(Game.Sell(Id) && !Game.FindTower(Id) && State.Cash == 21 && State.Spent == 9);
	const int NextId = Game.Build(1, {100, 200});
	Require(NextId > Id && Game.Sell(NextId));
	Require(State.Cash == 17 && State.Spent == 13);
}

static void TestGrowth()
{
	Session Game;
	SessionRules Rules;
	constexpr double First[] = {13, 13, 14, 11.25};

	for (int Index = 0; Index < 4; ++Index)
	{
		Rules.Rank = static_cast<Difficulty>(Index);
		Require(Game.Start(Straight(), Rules));

		for (int Wave = 1; Wave <= 200; ++Wave)
		{
			Require(Game.SendWave());
		}

		Game.Step(0.2);
		const std::vector<Enemy>& Units = Game.GetWorld().Enemies;
		Require(Units.size() == 200 && Units[0].MaxHp == First[Index]);
		Require(Units[0].Speed == (Index >= 2 ? 80 : 60));
		constexpr int Stops[]{1, 10, 20, 30, 40, 60, 80, 100, 120, 200};
		constexpr double Rates[4][10] = {{1.3, 1.2, 1.2, 1.15, 1.1, 1.09, 1.05, 1.04, 1.03, 1.02},
			{1.3, 1.2, 1.25, 1.15, 1.1, 1.09, 1.05, 1.04, 1.03, 1.02},
			{1.4, 1.3, 1.3, 1.2, 1.1, 1.05, 1.05, 1.04, 1.03, 1.02},
			{1.125, 1.125, 1.125, 1.125, 1.125, 1.125, 1.125, 1.125, 1.125, 1.125}};
		int Tier = 0;
		double Previous = 10;

		for (int Number = 1; Number <= 200; ++Number)
		{
			if (Tier < 9 && Number == Stops[Tier + 1])
			{
				++Tier;
			}

			const Enemy& Unit = Units[Number - 1];
			Require(std::abs(Unit.Hp / Previous - Rates[Index][Tier]) < 1e-8);
			Require(Unit.Type == (Number - 1) % 9 && Unit.Bounty == Number && Unit.Scale == 1);
			Previous = Unit.Hp;
		}
	}
}

static void TestMilestones()
{
	// Accelerate the test with the same mod keys as the editor. Every kill goes through the laser and payout paths.
	Session Game;
	SessionRules Rules;
	Rules.WaveInterval = 1000;
	Rules.Mods = {{"GameSettings.wave_size", 4000},
		{"GameSettings.attacker_spacing", 200},
		{"TurretGreen.weapon_rate", 1000},
		{"TurretGreen.weapon_must_face", 0}};

	for (int Rank = 0; Rank < 3; ++Rank)
	{
		Rules.Rank = static_cast<Difficulty>(Rank);
		Require(Game.Start(Straight(), Rules));
		Require(Game.Build(1, {40, 155}) > 0 && Game.SendWave());
		const World& State = Game.GetWorld();
		const PlayerProgress& Progress = Game.GetProgress();
		Game.Step(59.95);
		Require(State.Rewards.empty());
		Require(State.Kills == 299 && !Game.IsUnlocked(4));
		Game.Step(0.2);
		Require(State.Kills == 300 && Game.IsUnlocked(4));
		constexpr int Thresholds[]{450, 550, 700, 850, 1000, 1100, 1200, 1300, 1400, 1500, 1600};
		int Last = 300;

		for (int Offset = 0; Offset < 11; ++Offset)
		{
			const int Limit = Thresholds[Offset];
			Game.Step((Limit - Last - 1) * 0.2);
			Require(State.Kills == Limit - 1 && !Game.IsUnlocked(5 + Offset));
			Game.Step(0.2);
			Require(State.Kills == Limit && Game.IsUnlocked(5 + Offset));
			Last = Limit;
		}

		Game.Step(80);
		Require(State.Kills == 2000 && Game.IsUnlocked(15) && Progress.ExtremeOpen);
		Require(!Progress.Completed[Rank]);
		Game.Step(400);
		Require(State.Kills == 4000 && State.Lives == 10 && Progress.Completed[Rank]);
		Require(Progress.SandboxOpen == (Rank >= 1));
		Require(Progress.SuperSandboxOpen == (Rank >= 2));
		Require(Progress.ModsOpen == (Rank >= 2));
	}
}

static void TestModes()
{
	Session Game;
	SessionRules Rules;
	Rules.Mode = GameMode::Tutorial;
	Require(Game.Start(Session::Maps().back(), Rules));
	Require(Game.IsPaused() && Game.GetProgress().ChallengeOpen && Game.GetRules().Goal.WaveGoal == 50);
	Require(!Game.ShowTutorial(-1) && !Game.ShowTutorial(36) && Game.ShowTutorial(14));
	Require(Game.GetWorld().Cash == 14500);
	Game.Pause(false);
	Require(Game.Build(0, {250, 180}) > 0);
	Require(Game.ShowTutorial(14) && Game.GetWorld().Cash == 14490);

	Rules.Mode = GameMode::Sandbox;
	Require(Game.Start(Straight(), Rules));
	Require(Game.GetWorld().Cash == 100000 && Game.IsUnlocked(11) && !Game.IsUnlocked(12));
	Rules.Mode = GameMode::SuperSandbox;
	Require(Game.Start(Straight(), Rules));
	const World& State = Game.GetWorld();
	Require(State.Cash == 1000000 && Game.IsUnlocked(15) && !Game.IsUnlocked(16));
	const int Cannon = Game.Build(0, {40, 40});
	const int Targeter = Game.Build(11, {80, 40});
	Require(Cannon > 0 && Targeter > 0 && Game.Join(Targeter, Cannon));
	Require(Game.FindTower(Targeter)->TargetMode == 5 && Game.FindTower(Targeter)->Reacquire);
	Require(Game.CycleTarget(Cannon) && Game.ToggleLock(Cannon) && Game.Direct(Cannon, -30, 100));
	Require(Game.FindTower(Cannon)->Direction == 330 && Game.FindTower(Cannon)->Arc == 100);
	Require(Game.Upgrade(Cannon, 0, true) && !Game.Upgrade(Cannon, 0));
	const int Before = State.Cash;
	Require(!Game.Move(Cannon, {80, 40}) && !Game.Move(Cannon, {45, 35}));
	Require(Game.Move(Cannon, {35, 35}) && State.Cash == Before - 500);
	Require(!Game.FindTower(Cannon)->Enabled);
	Require(Game.Sell(Cannon) && Game.FindTower(Targeter)->Links[0] == -1);
}

static void TestModifiers()
{
	Session Game;
	SessionRules Rules;
	Rules.Mods = {{"GameSettings.starting_cash_easy", 501},
		{"GameSettings.attacker_energy", 8},
		{"GameSettings.attacker_speed_easy", 42},
		{"GameSettings.attacker_hp_rate_easy.count", 1},
		{"GameSettings.attacker_hp_rate_easy.wave.0", 1},
		{"GameSettings.attacker_hp_rate_easy.rate.0", 2},
		{"GameSettings.wave_spacing", 1000},
		{"GameSettings.wave_size", 5},
		{"GameSettings.attacker_spacing", 200},
		{"TurretRangeUp.turret_available", 1}};
	Require(Game.Start(Straight(), Rules));
	Require(Game.GetWorld().Cash == 501 && Game.IsUnlocked(4));
	Game.Step(1.2);
	const std::vector<Enemy>& Units = Game.GetWorld().Enemies;
	Require(Units.size() == 1 && Units[0].Hp == 32 && Units[0].Bounty == 2 && Units[0].Speed == 42);
	Game.Step(0.2);
	Require(Units.size() == 2 && Units.front().Progress > 0);
}

static void TestSpendingLimit()
{
	// Reach the accounting limit with two towers and costs supported by the mod editor.
	constexpr int Limit = std::numeric_limits<int>::max();
	constexpr int Price = 10000000;
	constexpr int Levels = Limit / Price / 2 - 1;
	SessionRules Rules;
	Rules.Mods = {{"TurretBlue.turret_cost", Price},
		{"TurretBlue.freak_available", 1},
		{"TurretBlue.upgrade_damage.count", Levels},
		{"TurretBlue.upgrade_range.cost.0", Limit % Price}};

	for (int Index = 0; Index < Levels; ++Index)
	{
		Rules.Mods["TurretBlue.upgrade_damage.cost." + std::to_string(Index)] = Price;
	}

	Session Game;
	Require(Game.Start(Straight(), Rules) && Game.SetCash(Limit));
	const World& State = Game.GetWorld();
	const int First = Game.Build(0, {100, 200});
	const int Second = Game.Build(0, {200, 200});
	Require(First > 0 && Second > 0 && Game.Upgrade(First, 0, true) && Game.Upgrade(Second, 0, true));
	Require(Game.Upgrade(First, 1) && State.Cash == 0 && State.Spent == Limit);

	Require(Game.SetCash(Limit));
	Require(!Game.CanSpend(1) && Game.CanSpend(0) && !Game.CanSpend(-1));
	const int Paid = Game.FindTower(First)->Paid;
	Require(!Game.CanBuild(0, {300, 200}) && Game.Build(0, {300, 200}) == -1);
	Require(!Game.CanMove(First, {300, 200}) && !Game.Move(First, {300, 200}));
	Require(!Game.Upgrade(First, 1, true) && !Game.Freak(First));
	Require(State.Cash == Limit && State.Spent == Limit && Game.FindTower(First)->Paid == Paid);

	Require(Game.Sell(Second) && State.Cash == Limit && State.Rewards.empty());
	Require(Game.CanSpend(500) && Game.Freak(First) && Game.Move(First, {300, 200}));
}

static void TestTazerMotion()
{
	for (const int Speed : {60, 80})
	{
		Session Game;
		Session Control;
		SessionRules Rules;
		Rules.Mode = GameMode::Challenge;
		Rules.Goal.Cash = 50;
		Rules.Goal.Sizes = {1};
		Rules.Goal.Speeds = {Speed};
		Require(Game.Start(Straight(), Rules) && Control.Start(Straight(), Rules));
		const int Id = Game.Build(3, {60, 145});
		Require(Id > 0 && Game.SendWave() && Control.SendWave());
		Game.Step(1);
		Control.Step(1);
		const World& State = Game.GetWorld();
		const World& Baseline = Control.GetWorld();
		Require(State.Shots == 1 && State.Enemies.size() == 1 && Baseline.Enemies.size() == 1);
		const double Start = State.Enemies.front().Progress;
		const double Initial = State.Enemies.front().Slow;
		Require(std::abs(Start - Baseline.Enemies.front().Progress) < 1e-8);

		// Remove the tower so the second shot cannot mask recovery at exactly one second.
		Require(Game.Sell(Id));
		Game.Step(1);
		Control.Step(1);
		Require(State.Shots == 1 && State.Enemies.size() == 1 && Baseline.Enemies.size() == 1);
		const Enemy& Slowed = State.Enemies.front();
		Require(Slowed.Speed == Speed && Initial <= 0.9 && Slowed.Slow == 1 && Slowed.LegSlow == 1);
		const double Distance = Slowed.Progress - Start;
		const double Normal = Baseline.Enemies.front().Progress - Start;
		Require(Distance > 0 && Distance <= 0.9 * Normal);
		std::printf("Tazer at %d px/s, first second %.3f vs %.3f px (%.2f%% less)\n",
			Speed,
			Distance,
			Normal,
			100 * (1 - Distance / Normal));
	}
}

static void TestWaveClock()
{
	Session Game;
	SessionRules Options;
	Options.Seed = 2350;
	Require(Game.Start(Session::Maps().front(), Options));
	Require(Game.SendWave());
	Game.Step(0.199);
	Require(Game.GetWorld().Enemies.empty());
	Game.Step(0.001);
	const World& State = Game.GetWorld();
	Require(State.Enemies.size() == 1 && State.Seed == Options.Seed);

	for (int Index = 1; Index < 10; ++Index)
	{
		Game.Step(0.849);
		Require(State.Enemies.size() == static_cast<std::size_t>(Index));
		Game.Step(0.001);
		Require(State.Enemies.size() == static_cast<std::size_t>(Index + 1));
		Require(std::abs(State.Enemies.back().SpawnTime - 0.2 - Index * 0.85) < 1e-9);
	}
}

static void TestWaves()
{
	Session Game;
	Require(Game.Start(Straight()));
	const World& State = Game.GetWorld();
	Game.Step(0.09);
	Require(Game.GetWaveLeft() == 20);
	Game.Step(19.81);
	Require(State.Wave == 0 && std::abs(Game.GetWaveLeft() - 0.1) < 0.001);
	Game.Step(0.1);
	Require(State.Wave == 1 && State.Enemies.empty());
	Game.Step(0.2);
	Require(State.Enemies.size() == 1);
	Require(Game.Focus(State.Enemies[0].Id));
	Game.Step(0.79);
	Require(State.Enemies.size() == 1 && State.Enemies[0].Progress > 0);
	Game.Step(0.06);
	Require(State.Enemies.size() == 2 && State.Enemies[1].Id != State.Enemies[0].Id);
	const int Next = State.Enemies[1].Id;
	Game.Step(9.55);
	Require(State.Lives == 9 && State.Enemies.size() == 9 && State.Enemies.front().Id == Next);

	for (std::size_t I = 0; I < State.Enemies.size(); ++I)
	{
		Require(State.Enemies[I].SpawnIndex == I + 2);
	}

	Game.Step(10.45);
	Require(State.Lives == 0 && Game.GetOutcome() == Outcome::Lost);
	Require(!Game.SendWave() && !Game.CanBuild(0, {100, 200}));
	Require(Game.Start(Straight()));
	Game.SetWaves(20, true);
	Game.Step(0.2);
	Require(State.Wave == 1);
}

int TestSuites::RunSession()
{
	TestCash();
	TestCatalog();
	TestChallenge();
	TestCollisions();
	TestDeadlines();
	TestEconomy();
	TestEnemyMotion();
	TestLaserCadence();
	TestMove();
	TestPrices();
	TestGrowth();
	TestMilestones();
	TestModes();
	TestModifiers();
	TestSpendingLimit();
	TestTazerMotion();
	TestWaveClock();
	TestWaves();
	return EXIT_SUCCESS;
}
