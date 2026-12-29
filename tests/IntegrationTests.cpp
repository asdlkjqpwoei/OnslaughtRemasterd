#include "TestSuites.h"
#include "Combat.h"
#include "Profile.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

static void Check(bool Passed, const char* Message)
{
	if (!Passed)
	{
		throw std::runtime_error(Message);
	}
}

class TestDirectory
{
	public:
		TestDirectory();
		~TestDirectory();

		TestDirectory(const TestDirectory&) = delete;
		TestDirectory& operator=(const TestDirectory&) = delete;

		std::filesystem::path File(const char* Name) const;
		std::string WriteAndRead(const char* Name, const std::string& Contents) const;

	private:
		std::filesystem::path Root;
};

TestDirectory::TestDirectory()
{
	const std::string Stamp = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
	Root = std::filesystem::current_path() / ("OnslaughtIntegration-" + Stamp);
	Check(std::filesystem::create_directory(Root), "Could not create an isolated test directory");
}

TestDirectory::~TestDirectory()
{
	std::error_code Error;
	std::filesystem::remove(File("Test.map"), Error);
	std::filesystem::remove(File("Test.mod"), Error);
	std::filesystem::remove(File("Test.yaml"), Error);
	std::filesystem::remove(Root, Error);
}

std::filesystem::path TestDirectory::File(const char* Name) const
{
	return Root / Name;
}

std::string TestDirectory::WriteAndRead(const char* Name, const std::string& Contents) const
{
	std::ofstream Output(File(Name), std::ios::binary);
	Output << Contents;
	Output.close();
	Check(Output.good(), "Could not write test data");

	std::ifstream Input(File(Name), std::ios::binary);
	const std::string Read{std::istreambuf_iterator<char>(Input), std::istreambuf_iterator<char>()};
	Check(!Input.bad() && Read == Contents, "Could not read back test data");
	return Read;
}

static std::string Sample(const char* Name)
{
	std::ifstream File(std::filesystem::path("Samples") / Name, std::ios::binary);
	Check(File.good(), "Missing sample");
	return {std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>()};
}

static Profile ImportFiles(const TestDirectory& Files)
{
	const std::string Layout = Files.WriteAndRead("Test.map", Sample("Runway.map.json"));
	const std::string Tuning = Files.WriteAndRead("Test.mod", Sample("Blue.mod.json"));

	Level Map;
	ModValues Mods;
	Profile Store;
	PlayerSettings Settings;
	Settings.ModActive = true;
	Check(MapEditor::Import(Layout, Map) && Store.SaveMap(Map), "Map import");
	Check(ModLibrary::Import(Tuning, Mods) && Store.SetMods(Mods), "Mod import");
	Check(Store.SetSettings(Settings), "Enable imported mod");
	return Store;
}

using Replay = std::vector<std::array<std::int64_t, 10>>;

static Replay Play(const Profile& Store, Session& Game)
{
	Check(Store.GetMaps().size() == 1 && Store.GetSettings().ModActive, "Missing saved content");
	SessionRules Options;
	Options.Seed = 4567;
	Options.Mods = Store.GetMods();
	Game.SetProgress(Store.GetProgress());
	Check(Game.Start(Store.GetMaps().front(), Options), "Start custom game");
	const World& State = Game.GetWorld();
	Check(State.Map.Name == "Runway" && State.Map.Path.size() == 3 && State.Map.Path[1].X == 340, "Loaded map");
	Check(State.Cash == 700 && Combat::Price(State, 0) == 27, "Starting funds and price");
	Check(Game.GetWaveLeft() == 5 && !Game.CanBuild(0, {300, 240}), "Wave interval and path");
	const int Cannon = Game.Build(0, {300, 305});
	Check(Cannon > 0 && State.Cash == 673 && State.Spent == 27, "Purchase");
	Check(Game.FindTower(Cannon)->Damage == 181 && Game.FindTower(Cannon)->Rate == 220, "Applied combat values");

	Replay Samples;
	constexpr int FramesPerSecond = 60;
	constexpr int Seconds = 720;
	Samples.reserve(Seconds);

	for (int Frame = 1; Frame <= Seconds * FramesPerSecond; ++Frame)
	{
		Game.Step(1.0 / FramesPerSecond);

		if (Frame == 5 * FramesPerSecond + FramesPerSecond / 2)
		{
			Check(State.Wave == 1 && State.Enemies.size() == 1, "First wave");
			const Enemy& First = State.Enemies.front();
			Check(First.Speed == 75 && First.Bounty == 2 && std::abs(First.Hp - 20.2) < 1e-8, "Enemy scaling");
		}

		if (Frame == 9 * FramesPerSecond)
		{
			Check(State.Enemies.size() + State.Kills == 5, "Five enemies per wave");
		}

		if (Frame % FramesPerSecond == 0)
		{
			const Vec Position = State.Enemies.empty() ? Vec{} : State.Enemies.front().Pos;
			Samples.push_back({State.Wave,
				State.Kills,
				State.Cash,
				State.Lives,
				State.Shots,
				State.Seed,
				Game.GetScore(),
				static_cast<std::int64_t>(State.Enemies.size()),
				std::llround(Position.X * 1000),
				std::llround(Position.Y * 1000)});
		}
	}

	Check(Game.GetOutcome() == Outcome::Playing && State.Wave >= 135 && State.Kills >= 650, "Long defence");
	Check(Game.IsUnlocked(4) && State.Shots >= State.Kills && Game.GetScore() == State.Kills * 27, "Late economy");
	return Samples;
}

static void RoundTrip(const TestDirectory& Files)
{
	Profile Store = ImportFiles(Files);
	Session First;
	const Replay Expected = Play(Store, First);
	Store.SetProgress(First.GetProgress());
	Check(Store.Record("easy", First.GetWorld(), false), "Record simulation");
	Check(Store.Save(Files.File("Test.yaml")), "Save profile");

	Profile Restored;
	Check(Restored.Load(Files.File("Test.yaml")), "Reload profile");
	Check(Restored.GetMods() == Store.GetMods(), "Restored mod values");
	const GameRecord* Best = Restored.Best("easy");
	Check(Best && Best->Map == "Runway" && Best->Score == First.GetScore(), "Restored score");

	Session Second;
	Check(Play(Restored, Second) == Expected, "Fixed-step replay diverged after reload");
	Check(Play(Restored, Second) == Expected, "Restart retained earlier simulation state");
	const World& State = Second.GetWorld();
	std::cout << "Replayed " << Expected.size() << " seconds, " << State.Wave << " waves, " << State.Kills
			  << " kills\n";
}

int TestSuites::RunIntegration()
{
	try
	{
		const TestDirectory Files;
		RoundTrip(Files);
		return 0;
	}
	catch (const std::exception& Failure)
	{
		std::cerr << Failure.what() << '\n';
		return 1;
	}
}
