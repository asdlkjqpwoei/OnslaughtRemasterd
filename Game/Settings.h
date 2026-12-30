#pragma once

#include <array>

struct BattleSettings
{
	double TazerSlowFraction;
	double TazerDuration;
	double TazerChargeBonus;
	double TazerChargeCost;
	double TazerCapacity;
	double TazerCapacityUpgrade;
	double TazerRecharge;
	double TazerRechargeUpgrade;
	double TazerMaxPoison;
	double MinimumSpeed;
	double PoisonDuration;
	double PoisonSpeedDivisor;
	double SlowRecoveryPeriod;
	double SlowRecoveryAmount;

	double MuzzleDuration;
	double MuzzleHold;
	double TargeterSpin;
	double TazerSpin;
	double TazerBounce;
	double TazerBounceHz;
	double RocketRadius;
	double RocketSplash;
	double RocketDecay;
	double RocketSpeed;
	std::array<double, 4> RocketPorts;
	double LaserMultiplier;
	double LaserDuration;
	double ScanPeriod;
	double FusionScanPeriod;
	double FusionChargeTime;
	int FreakCostPerSecond;
	double FreakWarmup;
	double FreakFirstDelay;
	double MinimumMultiplier;
	double ComboRange;
	double MergeDelay;
	double MoveFade;
	int RocketStock;
	int RocketRangeLevel;
	int RocketRateLevel;
	double RocketTurn;
	double RocketImpactDelay;
	double CannonSpeed;

	double InitialGrowth;
	double FirstSpawnDelay;
	double WaveWeight;
	double ScalePerWeight;
	int TutorialWaves;
	int MoveCost;
	int RefundPercent;
	std::array<int, 3> CashAdditions;
	std::array<int, 6> ModSteps;
	int ExtremeKills;
	int CompletionKills;
};

class Settings final
{
	public:
		Settings() = delete;

		static const BattleSettings& Get();
		static int Refund(int Paid);
		static double WaveInterval();

	protected:
		static BattleSettings Load();
};
