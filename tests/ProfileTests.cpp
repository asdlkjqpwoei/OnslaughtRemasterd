#include "TestSuites.h"
#include "Profile.h"
#include "CheckpointWriter.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <thread>

class ProfileTests
{
	public:
		ProfileTests() = delete;

		static void Editor();
		static void Layers();
		static void Modifications();
		static void Persistence();
		static void Records();

	protected:
		static void Check(bool Passed, const char* Message);
		static void Checkpoints(const std::filesystem::path& Path);
		static const ModField& Find(const std::string& Key);
};

void ProfileTests::Editor()
{
	MapEditor Editor;
	Check(!Editor.IsChanged() && MapEditor::Valid(Editor.GetLevel()), "new map");
	Check(!Editor.Erase() && !Editor.Move({60, 100}), "no selection");
	Check(Editor.SetBase({640, 240}) && Editor.GetLevel().Path.back().X == 595, "left gate");
	Check(Editor.SetStart({640, 0}) && Editor.GetLevel().Path.back().Y == 210, "upper gate");
	Check(!Editor.SetBase({800, 240}) && !Editor.SetStart({-1, 10}), "outside");
	Check(!Editor.Append({0, 466}) && Editor.Append({465, 290}), "waypoint area");
	Check(!Editor.Append({465, 290}), "duplicate");
	Editor.SetSnapping(true);
	Check(Editor.Append({85, 115}, true) && Editor.GetLevel().Path[1].Y == 100, "insert at start");
	Check(Editor.Move({102, 112}) && Editor.GetLevel().Path[1].Y == 120, "snap");
	Check(Editor.Nudge(10, -1) && Editor.GetLevel().Path[1].Y == 119, "nudge");
	Editor.Align();
	Check(Editor.GetLevel().Path[1].X == 100 && Editor.GetLevel().Path[1].Y == 120, "align tie");
	Check(Editor.Insert(2, {405, 180}) && Editor.SelectAt({400, 178}) && Editor.GetSelection() == 2, "select");
	Check(Editor.Erase() && Editor.GetLevel().Path.size() == 4, "erase");
	Level Map = Editor.GetLevel();
	Map.Name = "边界 / Δ";
	std::string Text = MapEditor::Export(Map);
	Level Decoded;
	Check(MapEditor::Import(Text, Decoded) && Editor.Load(Decoded), "map import");
	Check(!Editor.IsChanged() && MapEditor::Export(Decoded) == Text, "map round trip");
	Check(!MapEditor::Import(R"({"name":"X","road":false})", Decoded) && Decoded.Name == Map.Name, "map errors");
	Check(!MapEditor::Import(R"({"name":"X","base":{"x":1,"y":2},"road":[]})", Decoded), "empty map");
	Check(!MapEditor::Import(R"({"name":"X","base":{"x":1,"y":2},"road":[{"x":5,"y":0},{"x":700,"y":300}]})", Decoded),
		"unreachable base");
	Editor.Clear();
	Check(Editor.GetLevel().Path.size() == 2, "clear");
}

void ProfileTests::Layers()
{
	const std::string Damage = "TurretBlue.weapon_damage";
	const std::string Price = "TurretBlue.turret_cost";
	const std::string Path = "TurretBlue.upgrade_damage.";
	const std::string Curve = "GameSettings.attacker_hp_rate_easy.";
	ModValues Base;
	ModValues Patch;
	Check(
		ModLibrary::Import(
			R"({"TurretBlue":{"weapon_damage":25,"turret_cost":27,"upgrade_damage":{"cost":[2,3],"amount":[28,42]}},"GameSettings":{"attacker_hp_rate_easy":{"wave":[1,3],"rate":[1.1,1.2]}}})",
			Base),
		"base data");
	Check(
		ModLibrary::Import(
			R"({"TurretBlue":{"weapon_damage":16,"upgrade_damage":{"cost":[5],"amount":[50]}},"GameSettings":{"starting_cash_easy":700,"attacker_hp_rate_easy":{"wave":[9],"rate":[2]}}})",
			Patch),
		"patch data");
	Profile User;
	Check(!User.AddMod("", Base) && !User.AddMod("unknown", {{"Bad.Key", 14}}) && !User.AddMod("Empty", {}),
		"reject bad layers");
	Check(User.AddMod("蓝塔", Base) && User.AddMod("Patch", Patch) && !User.AddMod("Patch", Base), "unique layers");
	const ModValues& Values = User.GetMods();
	Check(Values.at(Damage) == 16 && Values.at(Price) == 27 && Values.at("GameSettings.starting_cash_easy") == 700,
		"merge scalars");
	Check(User.GetModLayers()[0].Overridden == 3 && User.GetModLayers()[1].Overridden == 0, "conflict totals");
	Check(User.FindModSource(Damage)->Layer == 1 && User.FindModSource(Damage)->Contributors == 2 &&
			User.FindModSource(Curve + "wave.0")->Layer == 1 && !User.FindModSource("TurretRed.weapon_rate"),
		"source tracking");
	Check(Values.at(Curve + "wave.0") == 9 && Values.at(Path + "amount.0") == 50 &&
			!Values.contains(Curve + "rate.1") && !Values.contains(Path + "cost.1") &&
			!ModLibrary::Export(Values).empty(),
		"replace tables without trailing rows");

	Session Match;
	SessionRules Rules;
	Rules.Mods = Values;
	Check(Match.Start(Session::Maps().front(), Rules) && Match.GetWorld().Cash == 700 &&
			Match.Build(0, {160, 310}) >= 0 && Match.GetWorld().Cash == 673 && Match.GetWorld().Towers[0].Damage == 16,
		"use both layers in battle");
	Check(!User.MoveMod(0, 7) && !User.ToggleMod(4) && !User.DeleteMod(9), "reject invalid indices");
	Check(User.MoveMod(0, 1) && Values.at(Damage) == 25 && Values.at(Curve + "rate.1") == 1.2 &&
			Values.at(Path + "amount.1") == 42,
		"change priority");
	Check(Match.GetWorld().Towers[0].Damage == 16, "live session is immutable");
	Check(User.ToggleMod(1) && Values.at(Damage) == 16 && !Values.contains(Price) &&
			User.GetModLayers()[0].Overridden == 0,
		"disable layer");
	Check(User.AdjustMod(Find(Damage), -1) && Values.at(Damage) == 15 && User.GetModEdits().at(Damage) == 15,
		"override with factory default");
	Check(User.AdjustMod(Find(Path + "amount.0"), 2) && Values.at(Path + "amount.0") == 52 &&
			Values.at(Path + "cost.0") == 5,
		"edit inherited table");
	Check(User.ToggleMod(1) && Values.at(Damage) == 15 && !Values.contains(Path + "amount.1") &&
			User.FindModSource(Damage)->Contributors == 3,
		"personal edits win");
	User.ResetMod(Find(Path + "cost.0"));
	User.ResetMod(Find(Damage));
	Check(Values.at(Path + "amount.1") == 42 && Values.at(Damage) == 25 && User.GetModEdits().empty(),
		"reset uncovers next layer");
	Check(User.DeleteMod(1) && Values.at(Damage) == 16 && User.DeleteMod(0) && Values.empty(), "remove layers");
}

void ProfileTests::Modifications()
{
	const std::vector<ModField>& Schema = ModLibrary::Fields();
	std::set<std::string> Keys;
	std::set<std::string> Groups;
	ModValues Values;

	for (const ModField& Field : Schema)
	{
		Check(Keys.insert(Field.Key).second, "duplicate field");
		Groups.insert(Field.Group);
		Check(ModLibrary::Value(Values, Field) == Field.Default, "wrong default");
	}

	Check(Groups.size() == 38 && Keys.size() > 650, "mod coverage");
	Check(ModLibrary::Import(R"({"TurretBlue":{"weapon_damage":61,"weapon_must_face":false}})", Values), "mod import");
	Check(Values.size() == 2 && Values.at("TurretBlue.weapon_damage") == 61, "delta");
	Check(ModLibrary::Adjust(Values, Find("TurretBlue.weapon_damage"), 1), "step");
	Check(Values.at("TurretBlue.weapon_damage") == 62, "step amount");
	Check(ModLibrary::Adjust(Values, Find("TurretBlue.weapon_must_face"), 1), "toggle");
	Check(!Values.contains("TurretBlue.weapon_must_face"), "default reset");
	Check(!ModLibrary::Set(Values, Find("TurretBlue.weapon_range"), 801), "bounds");
	Check(ModLibrary::Adjust(Values, Find("TurretBlue.upgrade_damage.cost.0"), 10), "upgrade");
	Check(Values.at("TurretBlue.upgrade_damage.cost.0") == 30, "upgrade cost");
	Check(Values.at("TurretBlue.upgrade_damage.amount.8") == 46000, "array materialization");
	Check(ModLibrary::Adjust(Values, Find("TurretBlue.upgrade_damage.count"), -1), "reduce upgrades");
	Check(ModLibrary::Fields(Values).size() == Schema.size() - 2, "dynamic table");
	Check(ModLibrary::Adjust(Values, Find("GameSettings.attacker_hp_rate_easy.rate.0"), 1), "wave multiplier");
	Check(Values.at("GameSettings.attacker_hp_rate_easy.rate.0") == 1.31, "fraction step");
	Check(ModLibrary::Adjust(Values, Find("Combo_nuke.blast_damage"), 5), "combo");
	std::string Text = ModLibrary::Export(Values);
	ModValues Loaded;
	Check(ModLibrary::Import(Text, Loaded) && Loaded == Values, "mod round trip");
	Check(!ModLibrary::Import(R"({"TurretBlue":{"upgrade_damage":{"cost":[1,2],"amount":[4]}}})", Loaded), "mismatch");
	Check(!ModLibrary::Import(R"({"TurretBlue":{"weapon_damage":false}})", Loaded), "type safety");
	Check(!ModLibrary::Import(R"({"GameSettings":{"attacker_hp_rate_easy":{"wave":[1,1],"rate":[2,3]}}})", Loaded),
		"duplicate wave");
	Check(!ModLibrary::Import(R"({"GameSettings":{"unknown":1}})", Loaded), "unknown field");
	Check(!ModLibrary::Import(R"({"Unknown":{}})", Loaded), "unknown group");
	Check(!ModLibrary::Import(R"({"GameSettings":{"wave_size":8,"wave_size":4}})", Loaded), "duplicate property");
	Check(!ModLibrary::Import(std::string(64, '[') + std::string(64, ']'), Loaded), "invalid depth");
	Check(!ModLibrary::Import(R"({"TurretBlue":{"weapon_range":900}})", Loaded) && Loaded == Values, "atomic import");
	ModLibrary::Reset(Loaded, Find("TurretBlue.upgrade_damage.count"));
	Check(!Loaded.contains("TurretBlue.upgrade_damage.amount.0"), "array reset");
	Check(ModLibrary::Import("{}", Loaded) && Loaded.empty(), "clear mod");
	std::cout << "Fields " << Keys.size() << ", groups " << Groups.size() << '\n';
}

void ProfileTests::Persistence()
{
	std::filesystem::path Path = std::filesystem::temp_directory_path() /
		("Onslaught2-Profile-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())) /
		"Profile.yaml";
	Profile Store;
	Check(!Store.Load(Path), "missing profile");
	PlayerSettings Settings;
	Check(Settings.UseChinese, "default language");
	Check(Settings.SmokeCapacity() == 10000, "full smoke budget");
	Settings.SmokeMax = 50;
	Check(Settings.SmokeCapacity() == 50, "even smoke slots");
	Settings.SmokeMax = 51;
	Check(Settings.SmokeCapacity() == 51, "odd smoke slots");
	Settings.Smoke = false;
	Check(Settings.SmokeCapacity() == 0, "smoke disabled");
	Settings.Smoke = true;
	Settings.SmokeMax = 200;
	Settings.UseChinese = false;
	Settings.SoundVolume = 130;
	Check(!Store.SetSettings(Settings), "invalid settings");
	Settings.SoundVolume = 42;
	Settings.ModActive = true;
	Settings.WaveRemember = true;
	Settings.WaveSpace = 12.5;
	Check(Store.SetSettings(Settings), "settings");
	Check(Store.SetMods({{"TurretRed.turret_cost", 35}}), "mod store");
	Check(Store.AddMod("黄沙.mod.json", {{"TurretBlue.weapon_damage", 29}}) &&
			Store.AddMod("Blue.mod.json", {{"TurretBlue.weapon_damage", 53}}) && Store.ToggleMod(1),
		"store layers");
	PlayerProgress Progress;
	Progress.ChallengesWon[4] = true;
	Progress.Best[4] = 9000000010;
	Store.SetProgress(Progress);
	MapEditor Editor;
	Level Map = Editor.GetLevel();
	Map.Name = "个人地图";
	Check(Store.SaveMap(Map) && !Store.SaveMap(Map), "save collision");
	Check(Editor.Append({300, 345}), "append");

	World State;
	State.Map = Map;
	State.Kills = 4111;
	State.Spent = 1095000;
	State.Wave = 441;
	Check(Store.Record("medium", State, false), "record");
	Check(Store.Save(Path), "first save");
	Map.Path = Editor.GetLevel().Path;
	Check(Store.SaveMap(Map, true) && Store.Save(Path), "overwrite");
	Profile Copy;
	Check(Copy.Load(Path), "restore");
	Check(!Copy.GetSettings().UseChinese && Copy.GetSettings().WaveSpace == 12.5 &&
			Copy.GetSettings().SoundVolume == 42 && Copy.GetSettings().ModActive,
		"settings restore");
	Check(Copy.GetProgress().ChallengesWon[4] && Copy.GetProgress().Best[4] == 9000000010, "challenge restore");
	Check(Copy.GetMods() == Store.GetMods() && Copy.GetModEdits() == Store.GetModEdits() &&
			Copy.GetModLayers().size() == 2 && Copy.GetModLayers()[0].Name == "黄沙.mod.json" &&
			!Copy.GetModLayers()[1].Enabled,
		"mods restore");
	Check(Copy.ToggleMod(1) && Copy.GetMods().at("TurretBlue.weapon_damage") == 53, "restored layer order");
	Check(
		Copy.Best("medium") && Copy.Best("medium")->Score == 4501545000LL && Copy.Available("sandbox"), "64 bit score");
	Check(Copy.GetMaps().size() == 1 && Copy.GetMaps()[0].Path.size() == 3, "maps restore");
	nlohmann::json Legacy;

	{
		std::ifstream Input(Path);
		Input >> Legacy;
	}

	nlohmann::json Broken = Legacy;
	Broken["ModLayers"][1]["Name"] = "黄沙.mod.json";
	std::ofstream(Path) << Broken.dump();
	Check(!Copy.Load(Path) && Copy.GetMods().at("TurretBlue.weapon_damage") == 53, "no partial duplicate load");
	Broken = Legacy;
	Broken["ModLayers"][1]["Values"] = {{"bad", 1}};
	std::ofstream(Path) << Broken.dump();
	Check(!Copy.Load(Path) && Copy.GetMods().at("TurretBlue.weapon_damage") == 53, "validate disabled layers too");
	Legacy["Version"] = 1;
	Legacy["Mods"] = Legacy.at("ModEdits");
	Legacy.erase("ModEdits");
	Legacy.erase("ModLayers");
	Legacy["Settings"]["PrefQuality"] = "low";
	Legacy["Settings"]["PrefSmoke"] = false;
	Legacy["Settings"]["PrefSmokeMax"] = 0;
	Check(Legacy.at("Settings").erase("UseChinese") == 1, "saved language key");
	std::ofstream(Path) << Legacy.dump();
	Check(Copy.Load(Path) && Copy.GetSettings().UseChinese && Copy.GetSettings().SoundVolume == 42 &&
			Copy.GetMaps().size() == 1 && Copy.Available("sandbox"),
		"legacy profile language fallback");
	Check(Copy.GetSettings().Quality == "high" && Copy.GetSettings().SmokeCapacity() == 10000 &&
			Copy.GetModLayers().size() == 1 && Copy.GetModEdits().empty() &&
			Copy.GetMods().at("TurretRed.turret_cost") == 35 && Copy.GetSettings().ModActive,
		"migrate old profile");
	Check(Copy.Save(Path) && Copy.Load(Path) && Copy.GetModLayers().size() == 1, "legacy migration is idempotent");
	std::ofstream(Path) << "{";
	Check(!Copy.Load(Path) && Copy.Available("sandbox"), "bad profile keeps current data");
	Check(Copy.DeleteMap(Map.Name) && !Copy.DeleteMap(Map.Name), "delete");
	Checkpoints(Path);
	std::filesystem::remove(Path);
	std::filesystem::remove(Path.parent_path());
}

void ProfileTests::Records()
{
	Profile Store;
	World State;
	State.Kills = 50;
	State.Spent = 900;
	Check(!Store.Available("challenge") && Store.Record("tutorial", State, true) && Store.Available("challenge"),
		"tutorial");
	Check(!Store.Progress("easy", 1999) && Store.Progress("easy", 2000) && Store.Available("extreme"), "extreme");
	Check(Store.Progress("medium", 4000) && Store.Available("sandbox"), "sandbox");
	Check(Store.Progress("hard", 4000) && Store.Available("sandbox2") && !Store.Available("modding"), "super sandbox");
	Check(Store.Progress("easy", 4050) && Store.Available("modding"), "modding");
	Challenge Goal;
	Goal.KillGoal = 50;
	std::string Key = Profile::ChallengeKey(Goal);
	Check(Key == "challenge;easy;k,50;30;undefined;undefined;10;60", "challenge encoding");
	Check(Store.Record(Key, State, true) && Store.Complete(Key), "challenge complete");
	State.Kills = 49;
	State.Spent = 1200;
	Check(!Store.Record(Key, State, false) && Store.Best(Key)->Kills == 50, "kill record");
	Goal.KillGoal = 0;
	Goal.WaveGoal = 100;
	Key = Profile::ChallengeKey(Goal);
	Check(Store.Record(Key, State, false), "wave record");
	State.Kills = 80;
	State.Spent = 700;
	Check(!Store.Record(Key, State, false) && Store.Best(Key)->Kills == 49, "score record");
}

void ProfileTests::Check(bool Passed, const char* Message)
{
	if (!Passed)
	{
		throw std::runtime_error(Message);
	}
}

void ProfileTests::Checkpoints(const std::filesystem::path& Path)
{
	Profile Store;
	Profile Disk;
	World State;
	State.Spent = 100;
	State.Kills = 100;
	Check(Store.Record("easy", State, false), "initial checkpoint record");

	{
		CheckpointWriter Writer;
		Check(!Writer.Busy() && Writer.Finish(), "empty writer");
		Check(Writer.Start(Store, Path), "start first checkpoint");

		State.Kills = 200;
		Check(Store.Record("easy", State, false), "advance live record");
		Check(!Writer.Start(Store, Path), "reject overlapping checkpoint");

		// Observe completion without collecting the result. Either state is possible immediately after Start.
		const std::chrono::steady_clock::time_point Deadline =
			std::chrono::steady_clock::now() + std::chrono::seconds(10);

		while (Writer.Busy() && std::chrono::steady_clock::now() < Deadline)
		{
			std::this_thread::yield();
		}

		Check(!Writer.Busy() && !Writer.Start(Store, Path), "completed checkpoint still requires collection");
		Check(Writer.Finish() && !Writer.Busy(), "collect first checkpoint");
		Check(Disk.Load(Path) && Disk.Best("easy") && Disk.Best("easy")->Kills == 100, "isolated checkpoint snapshot");

		Check(Writer.Start(Store, Path) && Writer.Finish(), "write newer checkpoint after collection");
		Check(
			Disk.Load(Path) && Disk.Best("easy") && Disk.Best("easy")->Kills == 200, "new record replaces old record");

		State.Kills = 300;
		Check(Store.Record("easy", State, false), "advance final record");
		Check(Writer.Start(Store, Path / "Invalid.yaml") && !Writer.Finish(), "file cannot be a parent directory");
		Check(!Writer.Busy() && Writer.Finish(), "failed result collected once");
		Check(Disk.Load(Path) && Disk.Best("easy") && Disk.Best("easy")->Kills == 200, "failed write preserves record");
		Check(Writer.Start(Store, Path), "retry checkpoint before exit");
	}

	Check(Disk.Load(Path) && Disk.Best("easy") && Disk.Best("easy")->Kills == 300, "writer drains on destruction");
}

const ModField& ProfileTests::Find(const std::string& Key)
{
	const std::vector<ModField>& Fields = ModLibrary::Fields();
	std::vector<ModField>::const_iterator Item = std::ranges::find(Fields, Key, &ModField::Key);
	Check(Item != Fields.end(), "missing field");
	return *Item;
}

int TestSuites::RunProfile()
{
	try
	{
		ProfileTests::Editor();
		ProfileTests::Layers();
		ProfileTests::Modifications();
		ProfileTests::Records();
		ProfileTests::Persistence();
		std::cout << "Editor, mods, records and local profile persistence passed\n";
		return 0;
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << '\n';
		return 1;
	}
}
