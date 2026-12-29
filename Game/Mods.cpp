#include "Profile.h"

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

using nlohmann::json;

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

class ModCatalog
{
	public:
		ModCatalog() = delete;

		static const std::map<std::string, ModDescriptor>& Descriptors();
		static const std::vector<ModGroup>& Groups();

		static bool Allowed(const ModField& Field, double Number);
		static void AppendPath(std::vector<ModField>& Result, const ModAsset& Asset, const ModValues& Mods);
		static void ChangeCount(ModValues& Mods, const ModField& Field, int Count);
		static bool Matches(const ModValues& Mods);
};

// The AS2 ModDefaults and Combos contracts. Defaults outside the original stepper
// bounds are still legal. Bound formerly unlimited inputs to fit native counters.
const std::map<std::string, ModDescriptor>& ModCatalog::Descriptors()
{
	static const std::map<std::string, ModDescriptor> Values = {
		{"weapon_damage",
			{"Initial Damage", "Initial damage of the turret when it is first built", 1, 100000000, 1, false}},
		{"weapon_range", {"Initial Range", "Initial range of the turret when it is first built", 10, 800, 1, false}},
		{"weapon_rate",
			{"Initial attacks per minute",
				"Initial attacks per minute. A rate of 100 gives a 600 ms cooldown.",
				1,
				300,
				1,
				false}},
		{"weapon_poison", {"Initial Poison", "Initial poison of the turret when it is first built", 0, 40, 1, false}},
		{"weapon_rotate",
			{"Weapon Rotation", "Speed that the turret can bear round towards it's target", 1, 720, 1, false}},
		{"weapon_must_face",
			{"Fire when facing",
				"If the weapon has to be facing the target straight on before it can fire",
				0,
				1,
				1,
				true}},
		{"modify_possible",
			{"Can Be Modified", "Wether or not modifier turrets will affect this turret", 0, 1, 1, true}},
		{"combo_capable", {"Combo", "If the turret is initially combo-capable when it is first built", 0, 1, 1, true}},
		{"combo_never", {"Never Combo", "If the turret will never be available for combos", 0, 1, 1, true}},
		{"freak_capable", {"Freakout Capability", "If the turret is capable of Freakout", 0, 1, 1, true}},
		{"freak_available",
			{"Freakout Available Now",
				"If the turret is initially able to Freakout when it is first built",
				0,
				1,
				1,
				true}},
		{"freak_length", {"Freakout Length", "Amount of time a Freakout will last", 1000, 60000, 100, false}},
		{"freak_space",
			{"Freakout Spacing", "Minimum amount of time between Freakouts", 10000, 100000000, 1000, false}},
		{"freak_damage_mult",
			{"Freak Damage x", "Damage multiplier in effect during a Freakout", 1, 100000000, 1, false}},
		{"freak_range_mult", {"Freak Range x", "Range multiplier in effect during a Freakout", 1, 100000000, 1, false}},
		{"freak_rate_mult",
			{"Freak Rate x", "Rate of fire multiplier in effect during a Freakout", 1, 100000000, 1, false}},
		{"freak_level_damage",
			{"Freak Damage Level", "Damage upgrade level required to enable Freakouts", 1, 100000000, 1, false}},
		{"freak_level_range",
			{"Freak Range Level", "Range upgrade level required to enable Freakouts", 1, 100000000, 1, false}},
		{"freak_level_rate",
			{"Freak Rate Level", "Rate of fire upgrade level required to enable Freakouts", 1, 100000000, 1, false}},
		{"modify_up_damage", {"Mod Damage +", "Amount of damage this modifier turret adds", -420, 420, 1, false}},
		{"modify_up_range", {"Mod Range +", "Amount of range this modifier turret adds", -420, 420, 1, false}},
		{"modify_up_rate", {"Mod Rate +", "Amount of rate of fire this modifier turret adds", -420, 420, 1, false}},
		{"modify_up_damage_mult", {"Mod Damage x", "Damage multiplier this modifier turret adds", -20, 20, 0.1, false}},
		{"modify_up_range_mult", {"Mod Range x", "Range multiplier this modifier turret adds", -20, 20, 0.1, false}},
		{"modify_up_rate_mult",
			{"Mod Rate x", "Rate of fire multiplier this modifier turret adds", -20, 20, 0.1, false}},
		{"upgrade_damage", {"Damage Upgrade Path", "The amount of damage and cost of each upgrade", 1, 128, 1, false}},
		{"upgrade_range", {"Range Upgrade Path", "The amount of range and cost of each upgrade", 1, 128, 1, false}},
		{"upgrade_rate", {"Rate of Fire Upgrade Path", "The rate of fire and cost of each upgrade", 1, 128, 1, false}},
		{"turret_unlock", {"Kills to Unlock", "Number of kills required to unlock this turret", 1, 10000000, 1, false}},
		{"turret_available",
			{"Initial Availability", "If this turret is initially available to purchase", 0, 1, 1, true}},
		{"turret_cost", {"Purchase Cost", "Amount of cash required to buy this turret", 1, 10000000, 1, false}},
		{"recharge",
			{"Combo Recharge",
				"Amount of time before the turrets used firing this combo can used to combo again",
				1000,
				100000000,
				100,
				false}},
		{"bullet_damage",
			{"Bullet Damage",
				"Amount of damage done by the combo projectile on impact with the target",
				0,
				100000000,
				1,
				false}},
		{"bullet_poison",
			{"Bullet Poison",
				"Amount of poison inflicted by the combo projectile on impact with the target",
				0,
				90,
				1,
				false}},
		{"cluster_damage",
			{"Cluster Damage",
				"Amount of damage done by each cluster rocket for cluster blasts",
				0,
				100000000,
				1,
				false}},
		{"cluster_qty", {"Cluster Quantity", "Amount of cluster rockets released on impact", 0, 128, 1, false}},
		{"cluster_holding",
			{"Cluster Holding", "Are the cluster rockets allowed to enter holding pattern?", 0, 1, 1, true}},
		{"cluster_laser_damage",
			{"Cluster Laser Damage",
				"Amount of damage done by the lasers fired by the cluster rockets",
				0,
				100000000,
				1,
				false}},
		{"blast_damage", {"Blast Damage", "Amount of damage done by the main blast", 0, 100000000, 1, false}},
		{"blast_poison", {"Blast Poison", "Amount of poison inflicted by the main blast", 0, 90, 1, false}},
		{"laser_damage",
			{"Laser Damage", "Amount of damage done by the lasers fired by cluster blasts", 0, 100000000, 1, false}},
		{"laser_range", {"Laser Range", "Firing range of laser rockets fired by cluster blasts", 50, 800, 1, false}},
		{"laser_rate", {"Laser Rate", "Rate of fire of laser rockets fired by cluster blasts", 1, 240, 1, false}},
		{"rocket_damage",
			{"Rocket Damage", "Amount of damage done by cluster rockets on impact", 0, 100000000, 1, false}},
		{"move_speed", {"Move Speed", "Speed that the projectile travels", 60, 100000000, 1, false}},
		{"laserblast_damage",
			{"Laser-blast Damage", "Damage inflicted by lasers fired by a combo laser-blast", 0, 100000000, 1, false}},
		{"laserblast_qty", {"Laser-blast Quantity", "Number of lasers fired by a combo laser-blast", 1, 128, 1, false}},
		{"laserblast_range", {"Laser-blast Range", "Range of lasers fired by a combo laser-blast", 1, 800, 1, false}},
		{"napalm_quantity", {"Fuel Quantity", "Number of sub-blasts fired by a napalm blast", 1, 40, 1, false}},
		{"napalm_timing", {"Blast Timing", "Time between individual napalm blasts", 10, 500, 5, false}},
		{"napalm_jit", {"Blast Stagger", "How widely spread the napalm blast is", 5, 100, 1, false}},
		{"blackhole_radius",
			{"Event Horizon", "How close something can get to a blackhole before it is sucked in", 1, 720, 10, false}},
		{"blackhole_duration", {"Duration", "How long a blackhole persists", 100, 20000, 100, false}},
		{"blackhole_eject",
			{"Wormhole Theory",
				"Are blackholed items ejected into an alternate universe instead of simply being destroyed?",
				0,
				1,
				1,
				true}},
		{"attacker_hp_rate_easy",
			{"Attacker HP Progression (Easy)",
				"The rate at which attackers get harder in an easy game",
				1,
				128,
				1,
				false}},
		{"attacker_hp_rate_medium",
			{"Attacker HP Progression (Medium)",
				"The rate at which attackers get harder in a medium game",
				1,
				128,
				1,
				false}},
		{"attacker_hp_rate_hard",
			{"Attacker HP Progression (Hard)",
				"The rate at which attackers get harder in a hard game",
				1,
				128,
				1,
				false}},
		{"attacker_hp_rate_extreme",
			{"Attacker HP Progression (Extreme)",
				"The rate at which attackers get harder in an extreme game",
				1,
				128,
				1,
				false}},
		{"attacker_speed_easy",
			{"Attacker Speed (Easy)", "Speed creeps will move down the road in an easy game", 40, 600, 1, false}},
		{"attacker_speed_medium",
			{"Attacker Speed (Medium)", "Speed creeps will move down the road in a medium game", 40, 600, 1, false}},
		{"attacker_speed_hard",
			{"Attacker Speed (Hard)", "Speed creeps will move down the road in a hard game", 40, 600, 1, false}},
		{"attacker_speed_extreme",
			{"Attacker Speed (Extreme)", "Speed creeps will move down the road in an extreme game", 40, 600, 1, false}},
		{"wave_spacing", {"Wave Spacing", "Time between each wave of creeps", 5000, 40000, 100, false}},
		{"attacker_spacing", {"Attacker Spacing", "Time between creeps in a wave", 100, 40000, 100, false}},
		{"wave_size", {"Wave Size", "Number of creeps per wave", 1, 30, 1, false}},
		{"attacker_energy", {"Attacker HP", "Initial HP of a creep at the start of the game", 1, 100, 1, false}},
		{"attacker_upgrade_rate",
			{"Attacker HP Upgrade Rate", "Initial attacker HP multiplier per wave", 1, 10, 0.01, false}},
		{"starting_cash_easy", {"Cash (easy)", "Amount of cash at the start of an easy game", 1, 10000000, 1, false}},
		{"starting_cash_medium",
			{"Cash (medium)", "Amount of cash at the start of a medium game", 1, 10000000, 1, false}},
		{"starting_cash_hard", {"Cash (hard)", "Amount of cash at the start of a hard game", 1, 10000000, 1, false}},
		{"starting_cash_extreme",
			{"Cash (extreme)", "Amount of cash at the start of an extreme game", 1, 10000000, 1, false}},
		{"starting_cash_sandbox",
			{"Cash (sandbox)", "Amount of cash at the start of a sandbox game", 1, 10000000, 1, false}},
		{"starting_cash_sandbox2",
			{"Cash (sandbox 2)", "Amount of cash at the start of a second level sandbox game", 1, 10000000, 1, false}}};
	return Values;
}

const std::vector<ModGroup>& ModCatalog::Groups()
{
	static const std::vector<ModGroup> Values = {{"GameSettings",
													 "Game Settings",
													 {{"attacker_hp_rate_easy",
														  0,
														  {1, 10, 30, 40, 60, 80, 100, 120, 200},
														  {1.3, 1.2, 1.15, 1.1, 1.09, 1.05, 1.04, 1.03, 1.02}},
														 {"attacker_hp_rate_medium",
															 0,
															 {1, 10, 20, 30, 40, 60, 80, 100, 120, 200},
															 {1.3, 1.2, 1.25, 1.15, 1.1, 1.09, 1.05, 1.04, 1.03, 1.02}},
														 {"attacker_hp_rate_hard",
															 0,
															 {1, 10, 30, 40, 60, 100, 120, 200},
															 {1.4, 1.3, 1.2, 1.1, 1.05, 1.04, 1.03, 1.02}},
														 {"attacker_hp_rate_extreme", 0, {1}, {1.125}},
														 {"attacker_speed_easy", 60},
														 {"attacker_speed_medium", 60},
														 {"attacker_speed_hard", 80},
														 {"attacker_speed_extreme", 80},
														 {"wave_size", 10},
														 {"wave_spacing", 20000},
														 {"attacker_spacing", 850},
														 {"attacker_energy", 10},
														 {"attacker_upgrade_rate", 1.125},
														 {"starting_cash_easy", 30},
														 {"starting_cash_medium", 30},
														 {"starting_cash_hard", 30},
														 {"starting_cash_extreme", 30},
														 {"starting_cash_sandbox", 100000},
														 {"starting_cash_sandbox2", 1000000}}},
		{"TurretBlue",
			"Turret: Blue Cannon",
			{{"turret_cost", 10},
				{"weapon_damage", 15},
				{"weapon_range", 130},
				{"weapon_rate", 88},
				{"weapon_poison", 0},
				{"weapon_rotate", 270},
				{"weapon_must_face", 1},
				{"upgrade_damage",
					0,
					{20, 50, 100, 250, 600, 1000, 1100, 1200, 1500},
					{30, 60, 150, 400, 1200, 3100, 8500, 19400, 46000}},
				{"upgrade_range", 0, {30, 100, 200, 500, 950}, {140, 150, 165, 180, 220}},
				{"upgrade_rate", 0, {50, 150, 300, 450, 950, 1000, 1450}, {110, 125, 140, 160, 180, 200, 240}},
				{"freak_capable", 1},
				{"freak_available", 0},
				{"freak_length", 5000},
				{"freak_space", 80000},
				{"freak_damage_mult", 3},
				{"freak_range_mult", 0},
				{"freak_rate_mult", 4},
				{"freak_level_damage", 4},
				{"freak_level_range", 0},
				{"freak_level_rate", 4},
				{"modify_possible", 1},
				{"combo_capable", 0},
				{"combo_never", 0}}},
		{"TurretGreen",
			"Turret: Green Laser",
			{{"turret_cost", 15},
				{"weapon_damage", 25},
				{"weapon_range", 100},
				{"weapon_rate", 60},
				{"weapon_poison", 0},
				{"weapon_rotate", 270},
				{"weapon_must_face", 1},
				{"upgrade_damage",
					0,
					{20, 50, 125, 300, 700, 850, 950, 1000},
					{50, 120, 400, 1500, 3900, 9300, 19500, 35000}},
				{"upgrade_range",
					0,
					{15, 25, 40, 65, 105, 170, 275, 445, 720, 1100},
					{110, 125, 140, 160, 180, 205, 230, 255, 285, 320}},
				{"upgrade_rate",
					0,
					{30, 75, 180, 300, 450, 600, 800, 900, 1000},
					{65, 70, 80, 90, 105, 120, 135, 160, 190}},
				{"freak_capable", 0},
				{"freak_available", 0},
				{"freak_length", 5000},
				{"freak_space", 80000},
				{"freak_damage_mult", 3},
				{"freak_range_mult", 0},
				{"freak_rate_mult", 4},
				{"freak_level_damage", 4},
				{"freak_level_range", 0},
				{"freak_level_rate", 4},
				{"modify_possible", 1},
				{"combo_capable", 0},
				{"combo_never", 0}}},
		{"TurretRed",
			"Turret: Red Rocket",
			{{"turret_cost", 20},
				{"weapon_damage", 50},
				{"weapon_range", 200},
				{"weapon_rate", 48},
				{"weapon_poison", 0},
				{"weapon_rotate", 270},
				{"weapon_must_face", 0},
				{"upgrade_damage",
					0,
					{50, 100, 200, 350, 650, 1200, 1300, 1500, 1500},
					{120, 350, 800, 1950, 6050, 11500, 27000, 48900, 65000}},
				{"upgrade_range",
					0,
					{35, 80, 160, 400, 900, 1100, 1300, 1500},
					{210, 220, 230, 250, 275, 300, 325, 350}},
				{"upgrade_rate",
					0,
					{30, 60, 115, 200, 340, 600, 900, 1050, 1150},
					{60, 70, 85, 100, 115, 135, 155, 180, 210}},
				{"freak_capable", 0},
				{"freak_available", 0},
				{"freak_length", 5000},
				{"freak_space", 80000},
				{"freak_damage_mult", 3},
				{"freak_range_mult", 0},
				{"freak_rate_mult", 4},
				{"freak_level_damage", 4},
				{"freak_level_range", 0},
				{"freak_level_rate", 4},
				{"modify_possible", 1},
				{"combo_capable", 0},
				{"combo_never", 0}}},
		{"TurretYellow",
			"Turret: Yellow Tazer",
			{{"turret_cost", 50},
				{"weapon_damage", 50},
				{"weapon_range", 70},
				{"weapon_rate", 60},
				{"weapon_poison", 1},
				{"weapon_rotate", 720},
				{"weapon_must_face", 0},
				{"upgrade_damage", 0, {40, 80, 190, 300, 600, 1000, 1100}, {75, 125, 200, 800, 3500, 11000, 30000}},
				{"upgrade_range", 0, {50, 100, 300, 600, 1000}, {75, 85, 105, 130, 155}},
				{"upgrade_rate", 0, {50, 100, 225, 390, 650, 1100, 1450}, {70, 80, 90, 100, 120, 150, 180}},
				{"freak_capable", 1},
				{"freak_available", 0},
				{"freak_length", 5000},
				{"freak_space", 80000},
				{"freak_damage_mult", 3},
				{"freak_range_mult", 0},
				{"freak_rate_mult", 4},
				{"freak_level_damage", 4},
				{"freak_level_range", 0},
				{"freak_level_rate", 4},
				{"modify_possible", 1},
				{"combo_capable", 0},
				{"combo_never", 0}}},
		{"TurretRangeUp",
			"Modifier: Range Enhancer",
			{{"turret_unlock", 300},
				{"turret_available", 0},
				{"turret_cost", 2000},
				{"weapon_range", 80},
				{"upgrade_range", 0, {1500}, {130}},
				{"modify_up_damage", 0},
				{"modify_up_range", 100},
				{"modify_up_rate", 0},
				{"modify_up_damage_mult", 0},
				{"modify_up_range_mult", 0},
				{"modify_up_rate_mult", 0}}},
		{"TurretDamageUp",
			"Modifier: Damage Enhancer",
			{{"turret_unlock", 450},
				{"turret_available", 0},
				{"turret_cost", 5000},
				{"weapon_range", 80},
				{"upgrade_range", 0, {1500}, {130}},
				{"modify_up_damage", 0},
				{"modify_up_range", 0},
				{"modify_up_rate", 0},
				{"modify_up_damage_mult", 0.4},
				{"modify_up_range_mult", 0},
				{"modify_up_rate_mult", 0}}},
		{"TurretRateUpExchange",
			"Modifier: Rate Exchanger",
			{{"turret_unlock", 550},
				{"turret_available", 0},
				{"turret_cost", 1200},
				{"weapon_range", 80},
				{"upgrade_range", 0, {1500}, {130}},
				{"modify_up_damage", 0},
				{"modify_up_range", 0},
				{"modify_up_rate", 0},
				{"modify_up_damage_mult", -0.4},
				{"modify_up_range_mult", -0.1},
				{"modify_up_rate_mult", 0.6}}},
		{"TurretRangeUpExchange",
			"Modifier: Range Exchanger",
			{{"turret_unlock", 700},
				{"turret_available", 0},
				{"turret_cost", 1000},
				{"weapon_range", 80},
				{"upgrade_range", 0, {1500}, {130}},
				{"modify_up_damage", 0},
				{"modify_up_range", 100},
				{"modify_up_rate", 0},
				{"modify_up_damage_mult", 0},
				{"modify_up_range_mult", 0},
				{"modify_up_rate_mult", -0.25}}},
		{"TurretRateUp",
			"Modifier: Rate Enhancer",
			{{"turret_unlock", 850},
				{"turret_available", 0},
				{"turret_cost", 3000},
				{"weapon_range", 80},
				{"upgrade_range", 0, {1500}, {130}},
				{"modify_up_damage", 0},
				{"modify_up_range", 0},
				{"modify_up_rate", 0},
				{"modify_up_damage_mult", 0},
				{"modify_up_range_mult", 0},
				{"modify_up_rate_mult", 1.2}}},
		{"TurretDamageUpBig",
			"Modifier: Big Damage Enhancer",
			{{"turret_unlock", 1000},
				{"turret_available", 0},
				{"turret_cost", 8500},
				{"weapon_range", 80},
				{"upgrade_range", 0, {1500}, {130}},
				{"modify_up_damage", 0},
				{"modify_up_range", 0},
				{"modify_up_rate", 0},
				{"modify_up_damage_mult", 1},
				{"modify_up_range_mult", 0},
				{"modify_up_rate_mult", 0}}},
		{"TurretDamageUpBigExchange",
			"Modifier: Big Damage Exchanger",
			{{"turret_unlock", 1100},
				{"turret_available", 0},
				{"turret_cost", 3500},
				{"weapon_range", 80},
				{"upgrade_range", 0, {1500}, {130}},
				{"modify_up_damage", 0},
				{"modify_up_range", 0},
				{"modify_up_rate", 0},
				{"modify_up_damage_mult", 1},
				{"modify_up_range_mult", -0.3},
				{"modify_up_rate_mult", -0.3}}},
		{"TurretSniper",
			"Super Turret: Sniper",
			{{"turret_unlock", 1300},
				{"turret_available", 0},
				{"turret_cost", 12000},
				{"weapon_damage", 3000000},
				{"weapon_range", 300},
				{"weapon_rate", 30},
				{"weapon_poison", 0},
				{"weapon_rotate", 90},
				{"upgrade_damage", 0, {5000, 7500, 10000}, {7000000, 15000000, 55000000}},
				{"upgrade_range", 0, {4000, 4000}, {400, 500}},
				{"upgrade_rate", 0, {5000, 8000}, {45, 60}},
				{"freak_capable", 0},
				{"freak_available", 0},
				{"freak_length", 5000},
				{"freak_space", 180000},
				{"freak_damage_mult", 3},
				{"freak_range_mult", 0},
				{"freak_rate_mult", 4},
				{"freak_level_damage", 3},
				{"freak_level_range", 2},
				{"freak_level_rate", 2},
				{"modify_possible", 0},
				{"weapon_must_face", 1}}},
		{"TurretRailgun",
			"Super Turret: Railgun",
			{{"turret_unlock", 1500},
				{"turret_available", 0},
				{"turret_cost", 12000},
				{"weapon_damage", 4000000},
				{"weapon_range", 300},
				{"weapon_rate", 30},
				{"weapon_poison", 0},
				{"weapon_rotate", 90},
				{"upgrade_damage", 0, {5000, 7500, 10000}, {9000000, 15000000, 25000000}},
				{"upgrade_range", 0, {4000, 4000}, {400, 500}},
				{"upgrade_rate", 0, {5000, 6000}, {60, 90}},
				{"freak_capable", 0},
				{"freak_available", 0},
				{"freak_length", 5000},
				{"freak_space", 180000},
				{"freak_damage_mult", 3},
				{"freak_range_mult", 0},
				{"freak_rate_mult", 4},
				{"freak_level_damage", 3},
				{"freak_level_range", 2},
				{"freak_level_rate", 2},
				{"modify_possible", 0},
				{"weapon_must_face", 1}}},
		{"TurretFusion",
			"Super Turret: Fusion Cannon",
			{{"turret_unlock", 1400},
				{"turret_available", 0},
				{"turret_cost", 12000},
				{"weapon_damage", 4000000},
				{"weapon_range", 300},
				{"weapon_rate", 30},
				{"weapon_poison", 0},
				{"weapon_rotate", 90},
				{"upgrade_damage", 0, {5000, 7500, 10000}, {3000000, 10000000, 35000000}},
				{"upgrade_range", 0, {4000, 4000}, {400, 500}},
				{"upgrade_rate", 0, {5000, 8000}, {60, 90}},
				{"freak_length", 5000},
				{"freak_space", 180000},
				{"freak_damage_mult", 3},
				{"freak_range_mult", 0},
				{"freak_rate_mult", 4},
				{"freak_level_damage", 3},
				{"freak_level_range", 2},
				{"freak_level_rate", 2},
				{"modify_possible", 0},
				{"weapon_must_face", 1}}},
		{"TurretCombonly",
			"Utility: Combonly",
			{{"turret_unlock", 1600}, {"turret_available", 0}, {"turret_cost", 5000}}},
		{"TurretTargeter",
			"Utility: Targeter",
			{{"turret_unlock", 1200}, {"turret_available", 0}, {"turret_cost", 1400}}},
		{"Combo_clusterbomb",
			"Combo: Clusterbomb",
			{{"recharge", 5000},
				{"bullet_damage", 5000000},
				{"cluster_damage", 3300000},
				{"cluster_qty", 6},
				{"cluster_holding", 1},
				{"blast_damage", 7000000}}},
		{"Combo_sparky_clusterbomb",
			"Combo: Sparky Clusterbomb",
			{{"recharge", 5000},
				{"bullet_damage", 5500000},
				{"cluster_damage", 800000},
				{"cluster_qty", 8},
				{"cluster_holding", 1},
				{"blast_damage", 4700000}}},
		{"Combo_big_clusterbomb",
			"Combo: Big Clusterbomb",
			{{"recharge", 6200},
				{"bullet_damage", 8000000},
				{"cluster_damage", 4500000},
				{"cluster_qty", 10},
				{"cluster_holding", 1},
				{"blast_damage", 8000000}}},
		{"Combo_big_sparky_clusterbomb",
			"Combo: Big Sparky Clusterbomb",
			{{"recharge", 6200},
				{"bullet_damage", 6000000},
				{"cluster_damage", 15000},
				{"cluster_qty", 12},
				{"cluster_holding", 1},
				{"blast_damage", 5000000}}},
		{"Combo_laser_clusterbomb",
			"Combo: Laser Clusterbomb",
			{{"recharge", 10000},
				{"bullet_damage", 2000000},
				{"cluster_damage", 2000000},
				{"cluster_qty", 5},
				{"cluster_holding", 1},
				{"cluster_laser_damage", 700000},
				{"blast_damage", 4000000}}},
		{"Combo_big_laser_clusterbomb",
			"Combo: Big Laser Clusterbomb",
			{{"recharge", 11400},
				{"bullet_damage", 4000000},
				{"cluster_qty", 5},
				{"cluster_laser_damage", 900000},
				{"cluster_holding", 1},
				{"cluster_damage", 2000000},
				{"blast_damage", 6000000}}},
		{"Combo_landmine",
			"Combo: Landmine",
			{{"recharge", 7000}, {"bullet_damage", 10000000}, {"blast_damage", 9000000}}},
		{"Combo_big_landmine",
			"Combo: Big Landmine",
			{{"recharge", 7000}, {"bullet_damage", 9000000}, {"blast_damage", 15000000}}},
		{"Combo_sparky_landmine",
			"Combo: Sparky Landmine",
			{{"recharge", 7000}, {"bullet_damage", 9000000}, {"blast_damage", 15000000}, {"cluster_qty", 8}}},
		{"Combo_big_cluster_landmine",
			"Combo: Bit Cluster Landmine",
			{{"recharge", 8000},
				{"bullet_damage", 9000000},
				{"cluster_qty", 10},
				{"cluster_holding", 1},
				{"cluster_damage", 4500000},
				{"blast_damage", 15000000}}},
		{"Combo_big_laser_cluster_landmine",
			"Combo: Big Laser Cluster Landmine",
			{{"recharge", 10800},
				{"bullet_damage", 7000000},
				{"cluster_laser_damage", 1000000},
				{"cluster_qty", 10},
				{"cluster_holding", 1},
				{"cluster_damage", 2000000},
				{"blast_damage", 9000000}}},
		{"Combo_bfg",
			"Combo: BFG",
			{{"recharge", 9000},
				{"bullet_damage", 5800000},
				{"blast_damage", 7500000},
				{"laser_damage", 4200000},
				{"laser_range", 250},
				{"laser_rate", 180},
				{"move_speed", 60}}},
		{"Combo_tazer_bfg",
			"Combo: Tazer BFG",
			{{"recharge", 9000},
				{"bullet_damage", 5800000},
				{"blast_damage", 7500000},
				{"laser_damage", 4200000},
				{"laser_range", 250},
				{"laser_rate", 180},
				{"move_speed", 60}}},
		{"Combo_rocket_bfg",
			"Combo: Rocket BFG",
			{{"recharge", 9000},
				{"bullet_damage", 6500000},
				{"blast_damage", 7500000},
				{"laser_damage", 4500000},
				{"laser_range", 250},
				{"laser_rate", 180},
				{"rocket_damage", 2000000},
				{"move_speed", 60}}},
		{"Combo_laser_rocket",
			"Combo: Laser Rocket",
			{{"recharge", 3000},
				{"bullet_damage", 2000000},
				{"laser_damage", 2000000},
				{"laser_range", 200},
				{"move_speed", 100},
				{"laserblast_damage", 1000000},
				{"laserblast_qty", 6},
				{"laserblast_range", 300}}},
		{"Combo_tazer_rocket",
			"Combo: Tazer Rocket",
			{{"recharge", 3000},
				{"bullet_damage", 2000000},
				{"laser_damage", 2000000},
				{"laser_range", 200},
				{"move_speed", 100}}},
		{"Combo_poison_rocket",
			"Combo: Poison Rocket",
			{{"recharge", 5000}, {"bullet_damage", 1000}, {"blast_damage", 100}, {"move_speed", 150}}},
		{"Combo_nuke",
			"Combo: Nuke",
			{{"recharge", 7400}, {"bullet_damage", 9000000}, {"blast_damage", 60000000}, {"move_speed", 150}}},
		{"Combo_blackhole",
			"Combo: Black Hole",
			{{"recharge", 20000}, {"blackhole_radius", 120}, {"blackhole_duration", 3000}, {"blackhole_eject", 0}}},
		{"Combo_shockwave",
			"Combo: Shockwave",
			{{"recharge", 9000},
				{"bullet_damage", 1000000},
				{"bullet_poison", 100},
				{"blast_damage", 1000000},
				{"blast_poison", 75}}},
		{"Combo_napalm",
			"Combo: Napalm",
			{{"recharge", 6500},
				{"bullet_damage", 2000000},
				{"blast_damage", 2500000},
				{"napalm_quantity", 16},
				{"napalm_timing", 75},
				{"napalm_jit", 30}}}};
	return Values;
}

bool ModCatalog::Allowed(const ModField& Field, double Number)
{
	if (Number == Field.Default)
	{
		return true;
	}

	if (!std::isfinite(Number) || Number < Field.Min || Number > Field.Max)
	{
		return false;
	}

	if (Field.Boolean || Field.Key.ends_with(".count") || Field.Key.find(".cost.") != std::string::npos ||
		Field.Key.find(".wave.") != std::string::npos)
	{
		return Number == std::floor(Number);
	}

	return true;
}

void ModCatalog::AppendPath(std::vector<ModField>& Result, const ModAsset& Asset, const ModValues& Mods)
{
	ModField Size = Result.back();
	double Requested = ModLibrary::Value(Mods, Size);
	int Count = static_cast<int>(Allowed(Size, Requested) ? Requested : Size.Default);
	std::string Prefix = Size.Key.substr(0, Size.Key.size() - 5);
	bool Wave = Asset.Name.starts_with("attacker_hp_rate_");

	for (int Index = 0; Index < Count; ++Index)
	{
		std::string Slot = std::to_string(Index);
		std::string Title = Size.Title + " " + std::to_string(Index + 1);
		double Key = Asset.Keys.back();
		double Value = Asset.Values.back();

		if (Index < static_cast<int>(Asset.Keys.size()))
		{
			Key = Asset.Keys[Index];
			Value = Asset.Values[Index];
		}
		else if (Wave)
		{
			Key += Index + 1 - static_cast<int>(Asset.Keys.size());
		}

		Result.push_back({Prefix + (Wave ? "wave." : "cost.") + Slot,
			Size.Group,
			Title + (Wave ? " wave" : " cost"),
			Size.Description,
			Key,
			1,
			10000000,
			1,
			false});
		Result.push_back({Prefix + (Wave ? "rate." : "amount.") + Slot,
			Size.Group,
			Title + (Wave ? " multiplier" : " amount"),
			Size.Description,
			Value,
			1,
			Wave ? 10.0 : 100000000.0,
			Wave ? 0.01 : 1.0,
			false});
	}
}

void ModCatalog::ChangeCount(ModValues& Mods, const ModField& Field, int Count)
{
	std::string Prefix = Field.Key.substr(0, Field.Key.size() - 5);
	ModValues Old;

	for (ModValues::iterator Item = Mods.lower_bound(Prefix); Item != Mods.end() && Item->first.starts_with(Prefix);)
	{
		Old.insert(*Item);
		Item = Mods.erase(Item);
	}

	Mods[Prefix + "count"] = Count;
	std::vector<ModField> Current = ModLibrary::Fields(Mods);

	for (const ModField& Row : Current)
	{
		if (Row.Key.starts_with(Prefix) && !Row.Key.ends_with(".count"))
		{
			Mods[Row.Key] = ModLibrary::Value(Old, Row);
		}
	}
}

bool ModCatalog::Matches(const ModValues& Mods)
{
	if (Mods.empty())
	{
		return true;
	}

	std::size_t Found = 0;

	for (const ModField& Field : ModLibrary::Fields(Mods))
	{
		ModValues::const_iterator Value = Mods.find(Field.Key);

		if (Value == Mods.end())
		{
			continue;
		}

		if (!Allowed(Field, Value->second))
		{
			return false;
		}

		std::size_t Dot = Field.Key.find('.', Field.Key.find('.') + 1);

		if (Dot != std::string::npos)
		{
			std::string Prefix = Field.Key.substr(0, Dot + 1);

			if (!Mods.contains(Prefix + "count"))
			{
				return false;
			}

			if (Field.Key.ends_with(".count"))
			{
				bool Wave = Prefix.starts_with("GameSettings.");
				std::set<double> Seen;

				for (int Index = 0; Index < static_cast<int>(Value->second); ++Index)
				{
					std::string Slot = std::to_string(Index);
					ModValues::const_iterator First = Mods.find(Prefix + (Wave ? "wave." : "cost.") + Slot);

					if (First == Mods.end() || !Mods.contains(Prefix + (Wave ? "rate." : "amount.") + Slot))
					{
						return false;
					}

					if (Wave && !Seen.insert(First->second).second)
					{
						return false;
					}
				}
			}
		}

		++Found;
	}

	return Found == Mods.size();
}

const std::vector<ModField>& ModLibrary::Fields()
{
	static const std::vector<ModField> Defaults = Fields({});
	return Defaults;
}

std::vector<ModField> ModLibrary::Fields(const ModValues& Mods)
{
	std::vector<ModField> FieldsOut;
	FieldsOut.reserve(768);

	for (const ModGroup& Group : ModCatalog::Groups())
	{
		for (const ModAsset& Asset : Group.Assets)
		{
			const ModDescriptor& Description = ModCatalog::Descriptors().at(Asset.Name);
			ModField Field{Group.Key + "." + Asset.Name,
				Group.Name,
				Description.Title,
				Description.Description,
				Asset.Value,
				Description.Min,
				Description.Max,
				Description.Step,
				Description.Boolean};

			if (Asset.Keys.empty())
			{
				FieldsOut.push_back(std::move(Field));
				continue;
			}

			Field.Key += ".count";
			Field.Default = static_cast<double>(Asset.Keys.size());
			FieldsOut.push_back(std::move(Field));
			ModCatalog::AppendPath(FieldsOut, Asset, Mods);
		}
	}

	return FieldsOut;
}

double ModLibrary::Value(const ModValues& Mods, const ModField& Field)
{
	ModValues::const_iterator Item = Mods.find(Field.Key);
	return Item == Mods.end() ? Field.Default : Item->second;
}

bool ModLibrary::Adjust(ModValues& Mods, const ModField& Field, int Steps)
{
	double Current = Value(Mods, Field);
	double Next = Field.Boolean ? 1 - Current : Current + Field.Step * Steps;

	if (Steps == 0)
	{
		return false;
	}

	Next = std::round(Next * 1e8) / 1e8;
	return Set(Mods, Field, std::clamp(Next, std::min(Field.Min, Field.Default), std::max(Field.Max, Field.Default)));
}

void ModLibrary::Reset(ModValues& Mods, const ModField& Field)
{
	std::size_t Dot = Field.Key.find('.', Field.Key.find('.') + 1);

	if (Dot == std::string::npos)
	{
		Mods.erase(Field.Key);
		return;
	}

	// The original editor resets an entire indexed asset, including its length.
	std::string Prefix = Field.Key.substr(0, Dot + 1);

	for (ModValues::iterator Item = Mods.lower_bound(Prefix); Item != Mods.end() && Item->first.starts_with(Prefix);)
	{
		Item = Mods.erase(Item);
	}
}

bool ModLibrary::Set(ModValues& Mods, const ModField& Field, double Number)
{
	if (!ModCatalog::Allowed(Field, Number))
	{
		return false;
	}

	std::size_t Dot = Field.Key.find('.', Field.Key.find('.') + 1);

	if (Dot == std::string::npos)
	{
		if (Number == Field.Default)
		{
			Mods.erase(Field.Key);
		}
		else
		{
			Mods[Field.Key] = Number;
		}

		return true;
	}

	ModValues Pending = Mods;
	std::string Count = Field.Key.substr(0, Dot + 1) + "count";

	if (Field.Key == Count)
	{
		ModCatalog::ChangeCount(Pending, Field, static_cast<int>(Number));
	}
	else
	{
		if (!Pending.contains(Count))
		{
			for (const ModField& Size : Fields())
			{
				if (Size.Key == Count)
				{
					ModCatalog::ChangeCount(Pending, Size, static_cast<int>(Size.Default));
					break;
				}
			}
		}

		Pending[Field.Key] = Number;
	}

	if (!ModCatalog::Matches(Pending))
	{
		return false;
	}

	Mods.swap(Pending);
	return true;
}

std::string ModLibrary::Export(const ModValues& Mods)
{
	if (!ModCatalog::Matches(Mods))
	{
		return {};
	}

	json Data = json::object();

	for (const ModGroup& Group : ModCatalog::Groups())
	{
		for (const ModAsset& Asset : Group.Assets)
		{
			std::string Prefix = Group.Key + "." + Asset.Name;
			ModValues::const_iterator Value = Mods.find(Prefix + (Asset.Keys.empty() ? "" : ".count"));

			if (Value == Mods.end())
			{
				continue;
			}

			json& Field = Data[Group.Key][Asset.Name];

			if (Asset.Keys.empty())
			{
				Field =
					ModCatalog::Descriptors().at(Asset.Name).Boolean ? json(Value->second != 0) : json(Value->second);
				continue;
			}

			bool Wave = Group.Key == "GameSettings";
			std::string Key = Wave ? "wave" : "cost";
			std::string Val = Wave ? "rate" : "amount";

			for (int Index = 0; Index < static_cast<int>(Value->second); ++Index)
			{
				std::string Slot = "." + std::to_string(Index);
				Field[Key].push_back(Mods.at(Prefix + "." + Key + Slot));
				Field[Val].push_back(Mods.at(Prefix + "." + Val + Slot));
			}
		}
	}

	return Data.dump();
}

bool ModLibrary::Import(const std::string& Text, ModValues& Mods)
{
	if (Text.size() > 524288)
	{
		return false;
	}

	try
	{
		json Data = json::parse(Text, GameDataGuard{});
		ModValues Pending;

		if (!Data.is_object())
		{
			return false;
		}

		for (json::const_iterator Group = Data.cbegin(); Group != Data.cend(); ++Group)
		{
			if (!Group->is_object() ||
				std::ranges::find(ModCatalog::Groups(), Group.key(), &ModGroup::Key) == ModCatalog::Groups().end())
			{
				return false;
			}

			for (json::const_iterator Field = Group->cbegin(); Field != Group->cend(); ++Field)
			{
				std::string Prefix = Group.key() + "." + Field.key();
				const std::map<std::string, ModDescriptor>& Library = ModCatalog::Descriptors();

				if (!Library.contains(Field.key()))
				{
					return false;
				}

				if (Field->is_object())
				{
					bool Wave = Group.key() == "GameSettings";
					std::string Key = Wave ? "wave" : "cost";
					std::string Val = Wave ? "rate" : "amount";
					const json& Keys = Field->at(Key);
					const json& Values = Field->at(Val);

					if (Field->size() != 2 || !Keys.is_array() || !Values.is_array() || Keys.size() != Values.size() ||
						Keys.empty() || Keys.size() > 128)
					{
						return false;
					}

					Pending[Prefix + ".count"] = static_cast<double>(Keys.size());

					for (std::size_t Index = 0; Index < Keys.size(); ++Index)
					{
						std::string Slot = "." + std::to_string(Index);
						Pending[Prefix + "." + Key + Slot] = Keys[Index].get<double>();
						Pending[Prefix + "." + Val + Slot] = Values[Index].get<double>();
					}
				}
				else if (Library.at(Field.key()).Boolean && Field->is_boolean())
				{
					Pending[Prefix] = Field->get<bool>() ? 1 : 0;
				}
				else if (!Library.at(Field.key()).Boolean && Field->is_number())
				{
					Pending[Prefix] = Field->get<double>();
				}
				else
				{
					return false;
				}
			}
		}

		if (!ModCatalog::Matches(Pending))
		{
			return false;
		}

		Mods.swap(Pending);
		return true;
	}
	catch (const std::invalid_argument&)
	{
		return false;
	}
	catch (const json::exception&)
	{
		return false;
	}
}
