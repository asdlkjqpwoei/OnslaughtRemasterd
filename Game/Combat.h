#pragma once

#include "FrameClock.h"
#include "Model.h"

struct Recipe
{
	std::string Name;
	int Color;
	std::array<int, 4> Counts;
	double Recharge;
	std::string Key;
};

class Combat final
{
	friend class RailStroke;
	friend class ClockTests;

	public:
		Combat() = delete;

		static double FacingAt(const Tower& Gun, double Time);
		static std::string Name(int Type);
		static double PreviewRange(const World& State, int Type, Vec Position, const Tower* Existing = nullptr);
		static int Price(const World& State, int Type);
		static const std::array<Recipe, 20>& Recipes();
		static int UpgradeCost(const World& State, const Tower& Gun, int Axis);

		static bool Freak(World& State, int TowerId);
		static bool Fuse(World& State, int TowerId, int Color = -1);
		static bool Join(World& State, int TargeterId, int TowerId);
		static void Refresh(World& State);
		static void Schedule(const World& State, EventWindow& Events);
		static void Step(World& State, double Delta, bool Motion = true);

	protected:
		enum Special
		{
			LaserMine,
			ClusterMine,
			BigLaserBomb,
			BigBomb,
			SparkMine,
			SparkBomb,
			LaserBomb,
			BigMine,
			Bomb,
			Mine,
			RocketBfg,
			Bfg,
			Nuke,
			Napalm,
			PoisonRocket,
			TazerRocket,
			LaserRocket,
			BlackHole,
			Shockwave,
			TazerBfg
		};

		struct Approach
		{
			double Horizon = 0;
			double Delay = -1;
			double Angle = 0;
		};

		using Round = World::Round;
		using Group = std::vector<Tower*>;

		static void ApplyModifiers(const World& State, Tower& Gun);
		static double Attribute(const World& State, const Tower& Gun, int Axis);
		static double Mod(const World& State, const std::string& Key, double Fallback = 0);
		static void RefreshSlow(Enemy& Unit);
		static double Stat(const World& State, int Type, const std::string& Field, double Fallback = 0);

		static double Bearing(Vec From, Vec To);
		static double Distance(Vec From, Vec To);
		static Vec FirePoint(const Tower& Gun);
		static Vec Forward(Vec From, double Angle, double Amount);
		static double HoldUntil(const Tower& Gun);
		static void MarkFire(Tower& Gun, double Time);
		static void PlanTurn(Tower& Gun, double Destination, double Time, double Duration);
		static double ReloadDuration(const Tower& Gun);
		static double ScanPeriod(const Tower& Gun);
		static void SetFacing(Tower& Gun, double Angle, double Time);
		static bool TracksReload(const Tower& Gun);
		static bool Turn(double& Angle, double Destination, double Limit, double Tolerance = 1);
		static double WeaponSine(double Angle);

		static void ConsiderApproach(Approach& Incoming, const Tower& Gun, const Enemy& Unit, double Dist, double Time);
		static Enemy* FindEnemy(World& State, int Id);
		static Tower* FindTower(World& State, int Id);
		static Enemy* Pick(
			World& State, Vec Origin, double Range, const Tower* Gun = nullptr, Approach* Incoming = nullptr);
		static Vec Project(const Enemy& Unit, double Time, double Delay);

		static bool Aim(Tower& Gun, const Enemy& Target, double Time);
		static void Attack(World& State, Tower& Gun, Enemy& Target);
		static void Charge(World& State, Tower& Gun, double Delta);
		static void Fired(World& State, Tower& Gun, bool Combination = false);
		static double Link(World& State, Tower& Gun, Vec Destination, double Initial = 0);
		static double Relay(World& State, const Tower& Gun, Vec Destination, double Initial);
		static void Shock(const World& State, Enemy& Target, double Bonus);
		static void Update(World& State, Tower& Gun, double Delta);

		static bool Combo(World& State, Tower& Gun, Enemy& Target);
		static int Gather(World& State, Tower& Gun, int Color, Group& Partners);
		static void Launch(World& State, Tower& Gun, Enemy& Target, int Id, double Bonus);

		static void Blast(World& State, const Round& Shot, double Delay);
		static void Detonate(World& State, const Round& Shot);
		static bool Fly(World& State, Round& Shot, double Delta);
		static void Hit(World& State, int Owner, Enemy& Target, double Damage, double Poison = 0);
		static void Ignite(World& State, Round& Flame);
		static void LaunchRocket(World& State, const Tower& Gun, const Enemy* Target);
		static bool Move(World& State, Round& Shot, double Delta);
		static void Projectiles(World& State, double Delta, bool Motion);
		static bool Pulse(World& State, Round& Shot, double Delta);
		static void Release(World& State, Tower& Gun, Enemy* Target);
		static void RollRocket(World& State, Round& Shot);
};
