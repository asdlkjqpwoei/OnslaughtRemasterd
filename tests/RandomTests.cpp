#include "TestSuites.h"
#include "Combat.h"
#include "Random.h"
#include "Session.h"

#include <array>
#include <iostream>
#include <stdexcept>

static void Require(bool Value, const char* Detail)
{
	if (!Value)
	{
		throw std::runtime_error(Detail);
	}
}

static void Distribution()
{
	std::array<int, 19> Counts{};
	int Left = 0;
	constexpr unsigned Samples = 190000;

	for (unsigned Seed = 0; Seed < Samples; ++Seed)
	{
		const EventRandom Source(Seed, 1, 3);
		const int Offset = Source.Jitter(RandomUse::SpawnX);
		const double Direction = Source.Draw(RandomUse::RocketDirection);
		Require(Offset >= -9 && Offset <= 9 && Direction >= 0 && Direction < 1, "draw outside bounds");
		++Counts[Offset + 9];
		Left += Direction < 0.5;
	}

	for (int Count : Counts)
	{
		Require(Count >= 9400 && Count <= 10600, "spawn offset distribution");
	}

	Require(Left >= 93500 && Left <= 96500, "rocket spin distribution");
}

static void KnownAnswers()
{
	const EventRandom Use(2350, 1, 1);
	Require(Use.Draw(RandomUse::SpawnX) == 1639830141.0 / 4294967296.0, "spawn X");
	Require(Use.Draw(RandomUse::SpawnY) == 1645113450.0 / 4294967296.0, "spawn Y");
	Require(Use.Draw(RandomUse::RocketDirection) == 3170295729.0 / 4294967296.0, "rocket direction");
	Require(Use.Draw(RandomUse::NapalmX, 1) == 3528294979.0 / 4294967296.0, "napalm slot");

	for (unsigned Slot = 0; Slot < 500; ++Slot)
	{
		Require(Use.Draw(RandomUse::SparkAngle, Slot) != Use.Draw(RandomUse::SparkLength, Slot), "visual channels");
	}

	Require(Use.Draw(RandomUse::SpawnX) == 1639830141.0 / 4294967296.0, "visual draws advanced gameplay");
}

static void Overlap()
{
	// The same second wave can have different global IDs when wave 1 starts
	// earlier. Its ordinal within wave 2 is the only relevant identity.
	Session Early;
	Session Late;
	const Level Map{"Road", {{20, 200}, {300, 200}, {690, 200}}, {690, 200}};

	for (Session* Game : {&Early, &Late})
	{
		Require(Game->Start(Map) && Game->SendWave(), "wave one");

		if (Game == &Late)
		{
			Game->Step(3.0);
		}

		Require(Game->SendWave(), "wave two");
		Game->Step(2.0);
	}

	int Checked = 0;

	for (const Enemy& First : Early.GetWorld().Enemies)
	{
		if (First.WaveNumber != 2)
		{
			continue;
		}

		for (const Enemy& Other : Late.GetWorld().Enemies)
		{
			if (Other.WaveNumber == 2 && Other.SpawnIndex == First.SpawnIndex)
			{
				Require(First.Id != Other.Id && First.LegOrigin.X == Other.LegOrigin.X &&
						First.LegOrigin.Y == Other.LegOrigin.Y && First.Goal.X == Other.Goal.X &&
						First.Goal.Y == Other.Goal.Y,
					"overlap changed path");
				++Checked;
			}
		}
	}

	Require(Checked == 3, "overlapping wave population");
}

static void Rocket()
{
	for (unsigned Seed = 1; Seed <= 128; ++Seed)
	{
		World State;
		State.Seed = Seed;
		Tower Gun;
		Gun.Type = 2;
		Gun.Pos = {100, 100};
		Gun.Id = 45;
		State.Towers.push_back(Gun);
		Enemy Target;
		Target.Id = 1;
		Target.Pos = {180, 100};
		Target.Hp = 10000;
		State.Enemies.push_back(Target);
		Combat::Refresh(State);

		for (int Tick = 1; Tick <= 90 && !State.Shots; ++Tick)
		{
			State.Time = Tick / 60.0;
			Combat::Step(State, 1.0 / 60);
		}

		const EventRandom Launch(Seed, Gun.Id, 1);
		const int Direction = Launch.Draw(RandomUse::RocketDirection) < 0.5 ? 1 : -1;
		Require(State.Seed == Seed && State.Rounds.size() == 1 && State.Rounds.front().LaunchIndex == 1 &&
				State.Rounds.front().Direction == Direction,
			"rocket must use its owner's shot index");
	}
}

int TestSuites::RunRandom()
{
	try
	{
		Distribution();
		KnownAnswers();
		Overlap();
		Rocket();
		std::cout << "Random: 190000 distribution samples, domain isolation, overlapping waves, 128 rocket seeds\n";
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << '\n';
		return 1;
	}

	return 0;
}
