#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

struct Vec
{
	double X = 0;
	double Y = 0;
};

struct Level
{
	std::string Name;
	std::vector<Vec> Path;
	Vec Base;
};

using ModValues = std::map<std::string, double>;

struct Enemy
{
	int Id = 0;
	Vec Pos;
	double Hp = 10;
	double MaxHp = 10;
	double Speed = 60;
	double Progress = 0;
	int Waypoint = 1;
	int Type = 0;
	int Bounty = 1;
	double Slow = 1;
	double TazerPenalty = 0;
	double TazerUntil = 0;
	double StunUntil = 0;
	double GasUntil = 0;
	double ImpactSlow = 1;
	double RecoveryAt = 0;
	Vec Goal;
	double LegSpeed = 0;
	double Scale = 1;
	double Angle = 0;
	double SpawnTime = 0;
	bool Captured = false;
	double LegSlow = 1.0;
	Vec LegOrigin;
	double LegStart = 0;
	double LegDuration = 0;
	std::uint32_t WaveNumber = 0;
	std::uint32_t SpawnIndex = 0;
	std::uint32_t Redirects = 0;
	Vec PreviousPos;
};

struct Tower
{
	int Id = 0;
	int Type = 0;
	Vec Pos;
	std::array<int, 3> Upgrades{};
	int Paid = 0;
	int TargetMode = 0;
	int TargetId = -1;
	double Angle = 0;
	double Direction = 0;
	double Arc = 360;
	double NextShot = 0;
	double FreakUntil = 0;
	double FreakReady = 0;
	double Damage = 0;
	double Range = 0;
	double Rate = 0;
	int Kills = 0;
	int Shots = 0;
	int Combos = 0;
	bool Enabled = true;
	bool Reacquire = false;
	bool MustFace = true;
	bool ComboReady = false;
	bool FreakActive = false;
	double TurnSpeed = 270;
	double Multiplier = 1;
	double NextCombo = 0;
	double FreakStart = 0;
	double Charge = 0;
	double StoredDamage = 0;
	double StoredPoison = 0;
	double Poison = 0;
	double LastShot = 0;
	double LastUpdate = -1;
	double PreviousUpdate = -1;
	int ComboId = -1;
	int Assists = 0;
	std::array<int, 3> Links{-1, -1, -1};
	std::uint32_t Charges = 0;
	std::uint32_t Freaks = 0;
	Vec LastMuzzle;

	// A turn follows the requested bearing. Firing freezes its angle before the muzzle is sampled.
	double TurnStart = -1;
	double TurnOrigin = 0;
	double TurnVelocity = 0;
	double TurnDuration = 0;
	double FireTime = -1;
	double FireAngle = 0;
};

enum class RoundKind
{
	Shell,
	Rocket,
	Cluster,
	Mine,
	Hole,
	Blast,
	Ignition,
	Wave,
	Rail
};

struct Effect
{
	Vec From;
	Vec To;
	int Type = 0;
	double Start = 0;
	double End = 0;
	double Radius = 0;
	int Combo = -1;
	double Grow = 0;
	// Visual identity survives tower fusion and capture even after the source is gone.
	int SubjectType = -1;
	RoundKind Payload = RoundKind::Blast;
	int Upgrade = 0;
	double Angle = 0;
	double Age = 0;
	bool Fragment = false;
	bool Laser = false;
};

struct FloatingReward
{
	static constexpr double Lifetime = 0.58;

	Vec Pos;
	double Start;
	int Amount;
};

struct World
{
	Level Map;
	std::vector<Tower> Towers;
	std::vector<Enemy> Enemies;
	std::vector<Effect> Effects;
	ModValues Mods;
	double Time = 0;
	int Cash = 0;
	int Lives = 10;
	int Kills = 0;
	int Wave = 0;
	int Shots = 0;
	int Combos = 0;
	int Spent = 0;
	unsigned Seed = 2350;

	struct Round
	{
		using Kind = RoundKind;

		Kind Type = Kind::Shell;
		int Owner = -1;
		int Target = -1;
		int Combo = -1;
		Vec Pos;
		Vec Goal;
		double Angle = 0;
		double Birth = 0;
		double Next = 0;
		double NextRocket = 0;
		double Speed = 900;
		double Damage = 0;
		double Blast = 0;
		double Radius = 0;
		double Poison = 0;
		double Laser = 0;
		double LaserRange = 200;
		double LaserPeriod = 0.5;
		double Rocket = 0;
		double Cluster = 0;
		double ClusterLaser = 0;
		int Quantity = 0;
		int Direction = 1;
		bool Orbit = false;
		bool Waiting = false;
		std::uint32_t LaunchIndex = 0;
		std::uint32_t Fragment = 0;
		Vec PreviousPos;
		double Trail = 0;
		double LastMotion = 0;
	};

	std::vector<Round> Rounds;
	std::vector<FloatingReward> Rewards;
};
