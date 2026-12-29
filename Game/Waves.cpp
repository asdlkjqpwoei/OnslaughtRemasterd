#include "Session.h"
#include "Settings.h"
#include "Random.h"

#include "FrameClock.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

bool Session::SendWave()
{
	if (!CanAct() || FinishedSending)
	{
		return false;
	}

	// AttackerManager reports a wave limit on the next request, after the last group was sent.
	if (Rules.Goal.WaveGoal > 0 && State.Wave >= Rules.Goal.WaveGoal)
	{
		FinishSending();
		return false;
	}

	const int Index = State.Wave++;
	const std::map<int, double>::const_iterator Rate = Rates.find(State.Wave);

	if (Rate != Rates.end())
	{
		Growth = Rate->second;
	}

	Energy = std::min(1e300, Energy * Growth);
	const bool Custom = Rules.Mode == GameMode::Challenge;
	const Challenge& Goal = Rules.Goal;
	const int Count = Custom ? Goal.Sizes[Index % Goal.Sizes.size()] : Size;
	const double Pace = Custom ? Goal.Speeds[Index % Goal.Speeds.size()] : Speed;
	const BattleSettings& Options = Settings::Get();
	const double Weight = Options.WaveWeight / Count;
	const int Reward = static_cast<int>(std::min(1e9, std::round(State.Wave * Weight)));
	const double Scale = 1.0 + Options.ScalePerWeight * (Weight - 1.0);
	LastWave = State.Time;
	Waves.push_back({State.Wave, Count, Reward, Energy * Weight, Pace, Scale, LastWave + Options.FirstSpawnDelay});

	return true;
}

void Session::AdvanceEnemies(double Delta)
{
	std::size_t Live = 0;

	for (Enemy& Unit : State.Enemies)
	{
		bool Escaped = false;

		if (!Unit.Captured && Unit.Hp > 0)
		{
			const double Frozen =
				std::max(0.0, std::min(State.Time, Unit.StunUntil) - std::max(State.Time - Delta, Unit.SpawnTime));
			Unit.LegStart += Frozen;
			Escaped = !MoveEnemy(Unit);
		}

		if (!Escaped)
		{
			if (&State.Enemies[Live] != &Unit)
			{
				State.Enemies[Live] = Unit;
			}

			++Live;
		}
	}

	State.Enemies.resize(Live);
}

void Session::AdvanceWaves()
{
	if (FinishedSending)
	{
		return;
	}

	if (Rules.Goal.Seconds > 0 && State.Time + FrameClock::Precision() >= Rules.Goal.Seconds)
	{
		if (Rules.Goal.KillGoal > 0 || Rules.Goal.WaveGoal > 0)
		{
			Complete(Outcome::Lost);
			return;
		}

		FinishSending();
		return;
	}

	const bool AutoSend = State.Time + FrameClock::Precision() >= LastWave + Rules.WaveInterval;
	const bool Cleared = Rules.Follow && State.Enemies.empty() && Waves.empty();

	if (AutoSend || Cleared)
	{
		SendWave();
	}
}

void Session::BeginLeg(Enemy& Unit, double Time)
{
	const Vec Point = State.Map.Path[Unit.Waypoint];
	const double Dx = Point.X - Unit.Pos.X;
	const double Dy = Point.Y - Unit.Pos.Y;
	const double Nominal = std::hypot(Dx, Dy);
	Unit.LegOrigin = Unit.Pos;
	Unit.LegStart = Time;
	Unit.LegSlow = Unit.Slow;
	Unit.LegDuration = Nominal / (Unit.Speed * Unit.Slow);
	const EventRandom Path(State.Seed, Unit.WaveNumber, Unit.SpawnIndex);
	const std::uint64_t Leg = (static_cast<std::uint64_t>(Unit.Waypoint) << 32) | Unit.Redirects;
	Unit.Goal = {Point.X + Path.Jitter(RandomUse::PathX, Leg), Point.Y + Path.Jitter(RandomUse::PathY, Leg)};
	const double Actual = std::hypot(Unit.Goal.X - Unit.Pos.X, Unit.Goal.Y - Unit.Pos.Y);

	// Motion duration is computed to the original point before applying lateral jitter.
	Unit.LegSpeed = Actual > 0 && Nominal > 0 ? Unit.Speed * Actual / Nominal : Unit.Speed;

	if (Unit.Type != 0 && Unit.Type != 2 && Unit.Type != 6)
	{
		Unit.Angle = std::atan2(Dy, Dx) * 180.0 / std::numbers::pi;
	}
}

void Session::CheckGoals()
{
	const Challenge& Goal = Rules.Goal;

	if (!FinishedSending && Goal.KillGoal > 0 && State.Kills >= Goal.KillGoal && State.Wave >= Goal.WaveGoal)
	{
		FinishSending();
	}

	// GameManager.gameWinCheck runs once per second while existing groups finish spawning.
	if (FinishedSending && State.Time + FrameClock::Precision() >= NextCheck)
	{
		NextCheck += 1.0;

		if (Waves.empty() && State.Enemies.empty())
		{
			Complete(State.Kills >= Goal.KillGoal ? Outcome::Won : Outcome::Lost);
		}
	}
}

void Session::ConfigureWaves()
{
	static constexpr const char* Names[] = {"easy", "medium", "hard", "extreme"};
	const std::string Rank = Names[static_cast<int>(Rules.Rank)];
	const bool Super = Rules.Mode == GameMode::SuperSandbox;
	const bool Sandbox = Rules.Mode == GameMode::Sandbox;
	const std::string Wallet = Super ? "sandbox2" : Sandbox ? "sandbox" : Rank;
	const double Initial = Mod("GameSettings.starting_cash_" + Wallet, 0);
	State.Cash = Rules.Mode == GameMode::Challenge ? Rules.Goal.Cash : static_cast<int>(std::clamp(Initial, 0.0, 1e9));

	Waves.clear();
	LastWave = 0;
	NextCheck = 0;
	Energy = std::clamp(Mod("GameSettings.attacker_energy", 0), 0.001, 1e300);
	Growth = State.Mods.contains("GameSettings.attacker_upgrade_rate")
		? std::max(0.001, Mod("GameSettings.attacker_upgrade_rate", 0))
		: Settings::Get().InitialGrowth;
	Speed = std::max(0.01, Mod("GameSettings.attacker_speed_" + Rank, 0));
	Size = static_cast<int>(std::clamp(Mod("GameSettings.wave_size", 0), 1.0, 1e6));
	Spacing = std::max(0.001, Mod("GameSettings.attacker_spacing", 0) * 0.001);

	if (State.Mods.contains("GameSettings.wave_spacing"))
	{
		SetWaves(Mod("GameSettings.wave_spacing", Rules.WaveInterval * 1000) * 0.001, Rules.Follow);
	}
	else
	{
		SetWaves(Rules.WaveInterval, Rules.Follow);
	}

	Rates.clear();
	const std::string Prefix = "GameSettings.attacker_hp_rate_" + Rank + ".";
	const int Count = static_cast<int>(std::clamp(Mod(Prefix + "count", 0), 0.0, 4096.0));

	for (int Index = 0; Index < Count; ++Index)
	{
		const std::string Suffix = std::to_string(Index);
		const double WaveNumber = Mod(Prefix + "wave." + Suffix, 0);
		const double Rate = Mod(Prefix + "rate." + Suffix, 0);

		if (WaveNumber >= 1 && WaveNumber <= std::numeric_limits<int>::max() && Rate > 0)
		{
			Rates[static_cast<int>(WaveNumber)] = Rate;
		}
	}
}

void Session::FinishSending()
{
	FinishedSending = true;
	NextCheck = State.Time + 1.0;
}

bool Session::MoveEnemy(Enemy& Unit)
{
	// Duration still uses the nominal road, while the endpoint carries its
	// own path offset. Preserve elapsed time across short and coincident legs.
	for (;;)
	{
		const double Age = std::max(0.0, State.Time - Unit.LegStart);
		const bool Arrived = Age + FrameClock::Precision() >= Unit.LegDuration;
		const double T = Arrived ? 1.0 : Age / Unit.LegDuration;
		const Vec Next{std::lerp(Unit.LegOrigin.X, Unit.Goal.X, T), std::lerp(Unit.LegOrigin.Y, Unit.Goal.Y, T)};
		Unit.Progress += std::hypot(Next.X - Unit.Pos.X, Next.Y - Unit.Pos.Y);
		Unit.Pos = Next;

		if (!Arrived)
		{
			return true;
		}

		if (++Unit.Waypoint >= static_cast<int>(State.Map.Path.size()))
		{
			State.Lives = std::max(0, State.Lives - 1);
			return false;
		}

		Unit.Redirects = 0;
		BeginLeg(Unit, Unit.LegStart + Unit.LegDuration);
	}
}

void Session::Reap()
{
	std::size_t Live = 0;

	for (Enemy& Unit : State.Enemies)
	{
		if (Unit.Hp > 0)
		{
			if (!Unit.Captured && Unit.LegSlow != Unit.Slow)
			{
				++Unit.Redirects;
				BeginLeg(Unit, State.Time);
			}

			if (&State.Enemies[Live] != &Unit)
			{
				State.Enemies[Live] = Unit;
			}

			++Live;
		}
		else if (!Unit.Captured)
		{
			const int Received = std::min(Unit.Bounty, std::numeric_limits<int>::max() - State.Cash);

			if (Received > 0)
			{
				State.Cash += Received;
				State.Rewards.push_back({Unit.Pos, State.Time, Received});
			}

			++State.Kills;
			UpdateProgress();
		}
	}

	State.Enemies.resize(Live);
}

void Session::Spawn(Wave& Group)
{
	Enemy Unit;
	Unit.Id = NextEnemy++;
	Unit.Type = (Group.Number - 1) % 9;
	Unit.Speed = Group.Speed;
	Unit.Hp = Group.Hp;
	Unit.MaxHp = Group.Hp;
	Unit.Bounty = Group.Reward;
	Unit.Scale = Group.Scale;
	Unit.SpawnTime = State.Time;
	Unit.WaveNumber = Group.Number;
	Unit.SpawnIndex = ++Group.Spawned;
	const EventRandom SpawnPoint(State.Seed, Unit.WaveNumber, Unit.SpawnIndex);
	Unit.Pos = {State.Map.Path[0].X + SpawnPoint.Jitter(RandomUse::SpawnX),
		State.Map.Path[0].Y + SpawnPoint.Jitter(RandomUse::SpawnY)};
	Unit.PreviousPos = Unit.Pos;
	BeginLeg(Unit, State.Time);
	State.Enemies.push_back(Unit);
	--Group.Remaining;
}

void Session::SpawnDue(double Deadline)
{
	constexpr double Epsilon = FrameClock::Precision();

	std::size_t Active = 0;

	for (Wave& Group : Waves)
	{
		if (Deadline + Epsilon < Group.NextSpawn)
		{
			Waves[Active++] = Group;
			continue;
		}

		Spawn(Group);
		Group.NextSpawn += Spacing;

		if (Group.Remaining > 0)
		{
			Waves[Active++] = Group;
		}
	}

	Waves.resize(Active);
}
