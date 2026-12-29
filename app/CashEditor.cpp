#include "Stage.h"

#include <limits>

static constexpr int CashLimit = std::numeric_limits<int>::max();
static constexpr int FirstAddition = 256;

void Stage::CashInput(int Code)
{
	CashEdit& Draft = *CashEditor;

	if (Code == VK_RETURN || Code == VK_ESCAPE || Code == VK_F2)
	{
		if (Code == VK_RETURN && (Draft.Value > CashLimit || !Game.SetCash(static_cast<int>(Draft.Value))))
		{
			return;
		}

		Game.Pause(Draft.WasPaused);
		CashEditor.reset();
		Pressed = -1;
		Buttons.clear();
		return;
	}

	if (Code == VK_BACK || Code == VK_DELETE)
	{
		Draft.Value = Code == VK_DELETE || Draft.Replace ? 0 : Draft.Value / 10;
		Draft.Replace = false;
		return;
	}

	// Keep one overflowing digit visible so Apply can never silently accept a truncated amount.
	if (Draft.Value > CashLimit)
	{
		return;
	}

	if (Code >= VK_NUMPAD0 && Code <= VK_NUMPAD9)
	{
		Code = '0' + Code - VK_NUMPAD0;
	}

	if (Code >= '0' && Code <= '9')
	{
		Draft.Value = (Draft.Replace ? 0 : Draft.Value * 10) + (Code - '0');
		Draft.Replace = false;
		return;
	}

	const std::array<int, 3>& Additions = Settings::Get().CashAdditions;

	if (Code >= FirstAddition && Code < FirstAddition + static_cast<int>(Additions.size()))
	{
		const int Amount = Additions[Code - FirstAddition];

		if (Draft.Value <= CashLimit - Amount)
		{
			Draft.Value += Amount;
			Draft.Replace = false;
			return;
		}
	}
}

void Stage::DrawCashEditor()
{
	const CashEdit& Draft = *CashEditor;
	const bool Valid = Draft.Value <= CashLimit;
	Buttons.clear();
	Box(0, 0, 940, BattleHeight, IM_COL32(3, 11, 19, 184));
	Plate(250, 102, 440, 460, Panel, 12);
	Insignia(1004, 289, 141, 26, Amber);
	Text(316, 124, 25, "Battle.CashEditor", Paper, true);
	Text(595, 132, 15, "Battle.ThisGameOnly", Mint, true, 138, true);
	Plate(276, 173, 388, 65, Ink, 6);
	Text(302, 186, 32, "$", Amber, true);
	Text(483, 184, 34, std::to_string(Draft.Value), Valid ? Paper : Coral, true, 303, true, true);
	Line(282, 237, 658, 237, Valid ? Mint : Coral, 2);
	Text(470,
		247,
		14,
		!Valid              ? "Battle.CashLimit"
			: Draft.Replace ? "Battle.CashEntry"
							: "Battle.CashConfirm",
		Valid ? Muted : Coral,
		false,
		380,
		true);

	for (int Row = 0; Row < 3; ++Row)
	{
		const double B = 279 + Row * 48;

		for (int Col = 0; Col < 3; ++Col)
		{
			const int Digit = 7 - Row * 3 + Col;
			Button(276 + Col * 86, B, 78, 40, std::to_string(Digit), VK_NUMPAD0 + Digit, false, Valid);
		}

		const int Add = Settings::Get().CashAdditions[Row];
		Button(538, B, 126, 40, "+" + std::to_string(Add), FirstAddition + Row, false, Draft.Value <= CashLimit - Add);
	}

	Button(276, 423, 78, 40, "Battle.Clear", VK_DELETE);
	Button(362, 423, 78, 40, "0", VK_NUMPAD0, false, Valid);
	Button(448, 423, 216, 40, "Battle.Backspace", VK_BACK);
	Line(276, 480, 664, 480, Slate);
	Button(276, 497, 148, 42, "Notice.Cancel", VK_ESCAPE);
	Button(434, 497, 230, 42, "Notice.Apply", VK_RETURN, true, Valid);
}

void Stage::OpenCashEditor()
{
	if (Screen != Page::Battle || Game.GetOutcome() != Outcome::Playing || CashEditor)
	{
		return;
	}

	CashEditor = CashEdit{Game.GetWorld().Cash, Game.IsPaused()};
	Game.Pause(true);
	Dragging = false;
	Pressed = -1;
	Buttons.clear();
}
