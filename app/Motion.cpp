#include "Stage.h"

#include <algorithm>
#include <cmath>

void Stage::DrawRewards(const World& State)
{
	for (const FloatingReward& Reward : State.Rewards)
	{
		const double Progress = std::clamp((Game.DisplayTime() - Reward.Start) / FloatingReward::Lifetime, 0.0, 1.0);
		const double A = BoardX + Reward.Pos.X;
		const double B = BoardY + Reward.Pos.Y - 9 - 25 * Progress;
		const int Alpha = static_cast<int>(255 * std::min(1.0, (1 - Progress) * 3));
		const std::string Label = "$" + std::to_string(Reward.Amount);
		Text(A + 1, B + 1, 13, Label, IM_COL32(7, 19, 24, Alpha), true, 72, true, true);
		Text(A, B, 13, Label, IM_COL32(255, 231, 130, Alpha), true, 72, true, true);
	}
}
