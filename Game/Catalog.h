#pragma once

#include "Combat.h"

struct ModDescriptor
{
	std::string Title;
	std::string Description;
	double Min;
	double Max;
	double Step;
	bool Boolean;
};

struct ModAsset
{
	std::string Name;
	double Value;
	std::vector<double> Keys;
	std::vector<double> Values;
};

struct ModGroup
{
	std::string Key;
	std::string Name;
	std::vector<ModAsset> Assets;
};

struct UpgradeTrack
{
	double Initial = 0;
	std::vector<int> Costs;
	std::vector<double> Amounts;
};

struct TurretPlan
{
	std::string Title;
	std::string Prefix;
	double Muzzle = 0;
	std::array<UpgradeTrack, 3> Tracks;
	UpgradeTrack NativeDamage;
	ModValues Defaults;
};

struct CatalogData
{
	std::map<std::string, ModDescriptor> Descriptors;
	std::vector<ModGroup> Groups;
	std::array<TurretPlan, 16> Towers;
	std::array<Recipe, 20> Recipes;
	std::array<int, 20> MergeOrder;
	ModValues Defaults;
};

class Catalog final
{
	public:
		Catalog() = delete;

		static const CatalogData& Get();

	protected:
		static CatalogData Load();
};
