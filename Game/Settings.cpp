#include "Settings.h"
#include "Catalog.h"
#include "DataFiles.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

static double ReadSetting(const YAML::Node& Data, const std::string& Key, double Min, double Max)
{
	const double Value = Data[Key].as<double>();

	if (!std::isfinite(Value) || Value < Min || Value > Max)
	{
		throw std::invalid_argument("Invalid Battle.yaml setting " + Key);
	}

	return Value;
}

const BattleSettings& Settings::Get()
{
	static const BattleSettings Values = Load();
	return Values;
}

int Settings::Refund(int Paid)
{
	return static_cast<int>((static_cast<std::int64_t>(Paid) * Get().RefundPercent + 99) / 100);
}

double Settings::WaveInterval()
{
	static const double Value = Catalog::Get().Defaults.at("GameSettings.wave_spacing") * 0.001;
	return Value;
}

BattleSettings Settings::Load()
{
	const YAML::Node Data = DataFiles::Load("Battle.yaml");
	BattleSettings Values;
	Values.TazerSlowFraction = ReadSetting(Data, "TazerSlowFraction", 0, 1);
	Values.TazerDuration = ReadSetting(Data, "TazerDuration", 0.01, 60);
	Values.TazerChargeBonus = ReadSetting(Data, "TazerChargeBonus", 0, 100);
	Values.TazerChargeCost = ReadSetting(Data, "TazerChargeCost", 0, 1e6);
	Values.TazerCapacity = ReadSetting(Data, "TazerCapacity", 0, 1e6);
	Values.TazerCapacityUpgrade = ReadSetting(Data, "TazerCapacityUpgrade", 0, 1e6);
	Values.TazerRecharge = ReadSetting(Data, "TazerRecharge", 0, 1e6);
	Values.TazerRechargeUpgrade = ReadSetting(Data, "TazerRechargeUpgrade", 0, 1e6);
	Values.TazerMaxPoison = ReadSetting(Data, "TazerMaxPoison", 0, 1e6);
	Values.MinimumSpeed = ReadSetting(Data, "MinimumSpeed", 0.01, 1e6);
	Values.PoisonDuration = ReadSetting(Data, "PoisonDuration", 0.01, 60);
	Values.PoisonSpeedDivisor = ReadSetting(Data, "PoisonSpeedDivisor", 1, 1000);
	Values.SlowRecoveryPeriod = ReadSetting(Data, "SlowRecoveryPeriod", 0.01, 1e6);
	Values.SlowRecoveryAmount = ReadSetting(Data, "SlowRecoveryAmount", 0.01, 1e6);

	Values.MuzzleDuration = ReadSetting(Data, "MuzzleDuration", 0.001, 1);
	Values.MuzzleHold = ReadSetting(Data, "MuzzleHold", 0, Values.MuzzleDuration);
	Values.TargeterSpin = ReadSetting(Data, "TargeterSpin", -3600, 3600);
	Values.TazerSpin = ReadSetting(Data, "TazerSpin", -3600, 3600);
	Values.TazerBounce = ReadSetting(Data, "TazerBounce", 0, 12);
	Values.TazerBounceHz = ReadSetting(Data, "TazerBounceHz", 0, 60);
	Values.RocketRadius = ReadSetting(Data, "RocketRadius", 0, 1000);
	Values.RocketSplash = ReadSetting(Data, "RocketSplash", 0, 100);
	Values.RocketDecay = ReadSetting(Data, "RocketDecay", 0.01, 60);
	Values.RocketSpeed = ReadSetting(Data, "RocketSpeed", 1, 10000);
	Values.RocketPorts = Data["RocketPorts"].as<std::array<double, 4>>();

	for (double Port : Values.RocketPorts)
	{
		if (!std::isfinite(Port) || std::abs(Port) > 100)
		{
			throw std::invalid_argument("Invalid rocket port");
		}
	}

	Values.LaserMultiplier = ReadSetting(Data, "LaserMultiplier", 0, 10);
	Values.LaserDuration = ReadSetting(Data, "LaserDuration", 0.001, 60);
	Values.ScanPeriod = ReadSetting(Data, "ScanPeriod", 0.001, 60);
	Values.FusionScanPeriod = ReadSetting(Data, "FusionScanPeriod", 0.001, 60);
	Values.FusionChargeTime = ReadSetting(Data, "FusionChargeTime", 0, 1e6);
	Values.FreakCostPerSecond = Data["FreakCostPerSecond"].as<int>();
	Values.FreakWarmup = ReadSetting(Data, "FreakWarmup", 0, 1e6);
	Values.FreakFirstDelay = ReadSetting(Data, "FreakFirstDelay", 0.001, 1e6);
	Values.MinimumMultiplier = ReadSetting(Data, "MinimumMultiplier", 0.001, 1);
	Values.ComboRange = ReadSetting(Data, "ComboRange", 0, 1000);
	Values.MergeDelay = ReadSetting(Data, "MergeDelay", 0, 60);
	Values.MoveFade = ReadSetting(Data, "MoveFade", 0.001, 60);
	Values.RocketStock = Data["RocketStock"].as<int>();
	Values.RocketRangeLevel = Data["RocketRangeLevel"].as<int>();
	Values.RocketRateLevel = Data["RocketRateLevel"].as<int>();
	Values.RocketTurn = ReadSetting(Data, "RocketTurn", 1, 3600);
	Values.RocketImpactDelay = ReadSetting(Data, "RocketImpactDelay", 0.001, 10);
	Values.CannonSpeed = ReadSetting(Data, "CannonSpeed", 1, 10000);
	Values.InitialGrowth = ReadSetting(Data, "InitialGrowth", 0.001, 100);
	Values.FirstSpawnDelay = ReadSetting(Data, "FirstSpawnDelay", 0, 3600);
	Values.WaveWeight = ReadSetting(Data, "WaveWeight", 0.001, 1e6);
	Values.ScalePerWeight = ReadSetting(Data, "ScalePerWeight", 0, 1);
	Values.TutorialWaves = Data["TutorialWaves"].as<int>();
	Values.MoveCost = Data["MoveCost"].as<int>();
	Values.RefundPercent = Data["RefundPercent"].as<int>();

	Values.CashAdditions = Data["CashAdditions"].as<std::array<int, 3>>();
	Values.ModSteps = Data["ModSteps"].as<std::array<int, 6>>();
	Values.ExtremeKills = Data["ExtremeKills"].as<int>();
	Values.CompletionKills = Data["CompletionKills"].as<int>();

	if (Values.RocketStock < 0 || Values.RocketStock > 128 || Values.RocketRangeLevel < 0 ||
		Values.RocketRateLevel < 0 || std::ranges::min(Values.CashAdditions) < 1 ||
		std::ranges::min(Values.ModSteps) < 1 ||
		std::ranges::max(Values.ModSteps) > std::numeric_limits<int>::max() / 10 || Values.ExtremeKills < 1 ||
		Values.CompletionKills < Values.ExtremeKills)
	{
		throw std::invalid_argument("Invalid rocket, editor or unlock settings in Battle.yaml");
	}

	if (Values.TutorialWaves <= 0 || Values.FreakCostPerSecond < 0 || Values.MoveCost < 0 || Values.RefundPercent < 0 ||
		Values.RefundPercent > 100)
	{
		throw std::invalid_argument("Invalid economy or tutorial settings in Battle.yaml");
	}

	return Values;
}
