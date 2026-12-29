#include "Stage.h"

namespace
{
	constexpr int Warning(int Lives)
	{
		return Lives <= 0 ? 977 : Lives <= 3 ? 955 - Lives : 0;
	}

	static_assert(Warning(9) == 0 && Warning(4) == 0 && Warning(3) == 952 && Warning(2) == 953 && Warning(1) == 954 &&
		Warning(0) == 977);
}

void Stage::SoundEvents(double Before)
{
	const World& State = Game.GetWorld();

	if (State.Lives < LastLives)
	{
		Play(960);

		if (Warning(State.Lives))
		{
			Play(Warning(State.Lives));
		}
	}

	if (!Prefs.Sound || Before >= State.Time)
	{
		return;
	}

	if (State.Kills > LastKills)
	{
		Play(971, State.Rewards.empty() ? 360 : State.Rewards.back().Pos.X);
	}

	for (const Tower& Gun : State.Towers)
	{
		if (Gun.FreakUntil > Before && Gun.FreakUntil <= State.Time)
		{
			Play(984, Gun.Pos.X);
			break;
		}
	}

	// Use the simulation clock. Short pulses can start and end between two display frames.
	static constexpr int Bursts[] = {
		989, 989, 989, 989, 989, 988, 989, 989, 988, 988, 992, 992, 987, 0, 989, 0, 0, 0, 0, 992};
	bool Played[43] = {};

	for (const Effect& Item : State.Effects)
	{
		if (Item.Start <= Before || Item.Start > State.Time)
		{
			continue;
		}

		int Id = 0;

		if (Item.Type == 16 && Item.Combo >= 0 && Item.Combo < 20)
		{
			Id = Bursts[Item.Combo];
		}
		else if (Item.Type == 18 && Item.Radius > 0)
		{
			Id = 990;
		}
		else if (Item.Type == 20 || Item.Type == 21)
		{
			Id = Item.Type == 20 ? 982 : 983;
		}

		if (Id && !Played[Id - 951])
		{
			Play(Id, Item.From.X);
			Played[Id - 951] = true;
		}
	}
}
