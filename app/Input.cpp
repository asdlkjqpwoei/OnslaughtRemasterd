#include "Stage.h"
#include <algorithm>
#include <cmath>
#include <numbers>

void Stage::CloseName(const std::string& Value)
{
	if (!Value.empty())
	{
		DraftName = Value;
	}

	Naming = false;
}

void Stage::ClearPointer()
{
	Dragging = false;
	Pressed = -1;
	X = -500;
	Y = -500;
}

void Stage::Key(int Code, bool Shift)
{
	if (CashEditor)
	{
		CashInput(Code);
		return;
	}

	if (Code == VK_ESCAPE)
	{
		Back();
		return;
	}

	if (Screen == Page::Editor)
	{
		DiscardUntil = 0;
		const int Step = Shift ? 10 : 1;

		if (Code == VK_LEFT)
		{
			Editor.Nudge(-Step, 0);
		}
		else if (Code == VK_RIGHT)
		{
			Editor.Nudge(Step, 0);
		}
		else if (Code == VK_UP)
		{
			Editor.Nudge(0, -Step);
		}
		else if (Code == VK_DOWN)
		{
			Editor.Nudge(0, Step);
		}
		else if (Code == VK_BACK || Code == VK_DELETE)
		{
			Editor.Erase();
		}
		else if (Code == '1')
		{
			Editor.SetStart(WorldPoint());
		}
		else if (Code == '2')
		{
			Editor.Append(WorldPoint(), Shift);
		}
		else if (Code == '3')
		{
			Editor.SetBase(WorldPoint());
		}

		return;
	}

	if (Screen == Page::Home && Code == VK_RETURN)
	{
		Action(10);
		return;
	}

	if (Screen != Page::Battle)
	{
		return;
	}

	if (Code == VK_F2)
	{
		OpenCashEditor();
	}
	else if (Code >= '1' && Code <= '8')
	{
		SelectTool(Code - '1' + (Shift ? 8 : 0));
	}
	else if (Code == '9')
	{
		SelectTool(10);
	}
	else if (Code == '0')
	{
		SelectTool(7);
	}
	else if (Code == VK_INSERT)
	{
		SelectTool(6);
	}
	else if (Code == 'P')
	{
		Action(51);
	}
	else if (Code == 'G')
	{
		Open(Page::Settings);
	}
	else if (Code == 'H')
	{
		Open(Page::Help);
	}
	else if (Code == 'I')
	{
		Info = !Info;
	}
	else if (Code == 'C')
	{
		ComboView = !ComboView;
	}
	else if (Code == 'R')
	{
		Range = !Range;
	}
	else if (Code == 'M')
	{
		Action(67);
	}
	else if (Code == 'Q')
	{
		Action(60, Shift);
	}
	else if (Code == 'W')
	{
		Action(61, Shift);
	}
	else if (Code == 'E')
	{
		Action(62, Shift);
	}
	else if (Code == 'D')
	{
		const Tower* Gun = Game.FindTower(Selected);

		if (Gun)
		{
			const Vec P = WorldPoint();
			const double Next = Gun->Arc == 360 ? 100 : Gun->Arc == 100 ? 60 : Gun->Arc == 60 ? 30 : 360;
			const double Arc = Shift ? (Gun->Arc == 360 ? 60 : Gun->Arc) : Next;
			Game.Direct(Selected, std::atan2(P.Y - Gun->Pos.Y, P.X - Gun->Pos.X) * 180 / std::numbers::pi, Arc);
		}
	}
	else if (Code == 'T')
	{
		Action(63);
	}
	else if (Code == 'L')
	{
		Action(64);
	}
	else if (Code == 'J')
	{
		Action(70);
	}
	else if (Code == 'S')
	{
		Action(66);
	}
	else if (Code == 'B' || Code == VK_RETURN)
	{
		SelectTool(Choice);
	}
	else if (Code == VK_SPACE)
	{
		Action(52);
	}
	else if (Code == VK_LEFT || Code == VK_RIGHT)
	{
		const int Step = Code == VK_LEFT ? -1 : 1;

		for (int Next = Choice + Step; Next >= 0 && Next < 16; Next += Step)
		{
			if (Game.IsUnlocked(Next))
			{
				Choice = Next;
				Selected = -1;
				Tool = -1;
				break;
			}
		}
	}
	else if (Code == 'F')
	{
		Tool = -5;
		Notice("Notice.Focus");
	}
}

void Stage::Move(double A, double B)
{
	X = (A - Left) / Ratio;
	Y = (B - Top) / Ratio;

	if (Screen == Page::Editor && Dragging && Hover(16, 46, 720, 480))
	{
		const Vec P = WorldPoint();
		DragMoved = DragMoved || Distance(P, DragAnchor) > 3;

		if (DragMoved)
		{
			Editor.Move({DragNode.X + P.X - DragAnchor.X, DragNode.Y + P.Y - DragAnchor.Y});
		}
	}
}

void Stage::Press(bool Right, bool Shift)
{
	if (CashEditor)
	{
		if (Right)
		{
			CashInput(VK_ESCAPE);
		}
		else
		{
			Pressed = Hit();
		}

		return;
	}

	if (Right)
	{
		if (Screen == Page::Battle)
		{
			Tool = -1;
			Selected = -1;
		}
		else if (Screen == Page::Editor)
		{
			Editor.Select(-1);
		}
		else
		{
			Back();
		}

		return;
	}

	Pressed = Hit();

	if (Pressed >= 200 && Pressed < 216)
	{
		SelectTool(Pressed - 200);
		Dragging = Tool >= 0;
		return;
	}

	if (!(Screen == Page::Battle ? Hover(BoardX, BoardY, 720, 480) : Hover(16, 46, 720, 480)))
	{
		return;
	}

	if (Screen == Page::Editor)
	{
		DiscardUntil = 0;
		const Vec P = WorldPoint();

		if (Editor.SelectAt(P, 12) || (Pressed < 0 && Editor.Append(P, Shift)))
		{
			Pressed = -1;
			DragAnchor = P;
			const Level& Map = Editor.GetLevel();
			const int Node = Editor.GetSelection();
			DragNode =
				Node == static_cast<int>(Map.Path.size()) - 1 ? Vec{Map.Base.X + 50, Map.Base.Y + 47} : Map.Path[Node];
			DragMoved = false;
			Dragging = true;
		}
	}
	else if (Screen == Page::Battle && Pressed < 0)
	{
		if (Tool == -1)
		{
			const Vec P = WorldPoint();
			const int Picked = PickTower(P, -1);
			Selected = Picked == Selected ? -1 : Picked;

			if (Selected >= 0)
			{
				Play(986, P.X);
			}

			return;
		}

		Dragging = true;
	}
}

void Stage::Release(bool Shift)
{
	const int Was = Pressed;
	Pressed = -1;
	const bool Drag = Dragging;
	Dragging = false;

	if (Drag && Screen == Page::Battle && Hover(BoardX, BoardY, 720, 480) && Hit() < 0)
	{
		Place(WorldPoint(), Shift);
		return;
	}

	if (Was >= 0 && Was == Hit() && !(Was >= 200 && Was < 216))
	{
		Action(Was, Shift);
	}
}

void Stage::Wheel(int Steps)
{
	if (Screen == Page::Mods)
	{
		WorkshopAction(Steps < 0 ? 3005 : 3006, false);
	}
	else if (Screen == Page::Battle && !CashEditor)
	{
		for (int I = 0; I < 16; ++I)
		{
			Choice = (Choice + Steps + 16) % 16;

			if (Game.IsUnlocked(Choice))
			{
				break;
			}
		}

		SelectTool(Choice);
	}
}

void Stage::Action(int Code, bool Shift)
{
	if (CashEditor)
	{
		CashInput(Code);
		return;
	}

	if (Code == 5 && HasChinese)
	{
		Prefs.UseChinese = !Prefs.UseChinese;
		Save();
		return;
	}

	if (Code >= 3000)
	{
		WorkshopAction(Code, Shift);
		return;
	}

	if (Code >= 2000)
	{
		OptionAction(Code, Shift);
		return;
	}

	if (Code == 1)
	{
		Back();
		return;
	}

	if (Code == 2)
	{
		Open(Page::Settings);
		return;
	}

	if (Code == 3)
	{
		Open(Page::Help);
		return;
	}

	if (Code == 4)
	{
		Open(Page::Recipes);
		return;
	}

	if (Code >= 10 && Code <= 19)
	{
		Play(973);

		if (Screen == Page::Home)
		{
			Rules = {};
			FromMaps = false;
			CustomGoal = false;
		}

		if (Code <= 13)
		{
			Rules.Rank = static_cast<Difficulty>(Code - 10);
			Change(Page::Maps);
		}
		else if (Code == 14)
		{
			Rules.Mode = GameMode::Tutorial;
			Begin(Session::Maps().back());
		}
		else if (Code == 15)
		{
			Rules.Mode = GameMode::Challenge;
			Change(Page::Challenge);
		}
		else if (Code == 16)
		{
			FromMaps = Screen == Page::Maps;
			Change(Page::Workshop);
		}
		else if (Code == 17)
		{
			Rules.Mode = GameMode::Sandbox;
			Change(Page::Maps);
		}
		else if (Code == 18)
		{
			Choice = 0;
			Group = 0;
			Change(Page::Mods);
		}
		else if (Code == 19)
		{
			Change(Page::Records);
		}

		return;
	}

	if (Code == 21)
	{
		Rules.Mode = Rules.Mode == GameMode::Sandbox ? GameMode::SuperSandbox : GameMode::Sandbox;
		return;
	}

	if (Code == 22)
	{
		Import(false);
		return;
	}

	if (Code == 23)
	{
		CurrentMap = -1;
		DraftName.clear();
		Editor.Clear();
		Change(Page::Editor);
		return;
	}

	if (Code == 24 || Code == 25)
	{
		Index += Code == 24 ? -1 : 1;
		WaitingDelete = false;
		return;
	}

	if (Code >= 100 && Code < 160)
	{
		const bool Local = Screen == Page::Workshop;
		const std::vector<Level>& List = Local ? User.GetMaps() : Session::Maps();
		const int Item = Index * 12 + (Code - 100) % 20;

		if (Item >= static_cast<int>(List.size()))
		{
			return;
		}

		if (Code >= 140)
		{
			if (!WaitingDelete || Item != CurrentMap || Elapsed > ToastUntil)
			{
				WaitingDelete = true;
				CurrentMap = Item;
				Notice("Notice.ConfirmDelete");
				return;
			}

			const std::string Name = List[Item].Name;
			User.DeleteMap(Name);
			Save();
			Change(Page::Workshop);
		}
		else if (Code >= 120)
		{
			CurrentMap = Item;
			DraftName = List[Item].Name;
			Editor.Load(List[Item]);
			Change(Page::Editor);
		}
		else
		{
			Begin(List[Item]);
		}

		return;
	}

	if (Code == 51)
	{
		Game.Pause(!Game.IsPaused());
		Play(Game.IsPaused() ? 957 : 955);
	}
	else if (Code == 52)
	{
		Game.SendWave();
	}
	else if (Code == 53)
	{
		Open(Page::Quit);
	}
	else if (Code == 54)
	{
		Prefs.Sound = !Prefs.Sound;
		Play(973);
		Save();
	}
	else if (Code == 55)
	{
		Range = !Range;
	}
	else if (Code == 56)
	{
		ComboView = !ComboView;
	}
	else if (Code == 57)
	{
		ShowTutorial = !ShowTutorial;
	}
	else if (Code == 58)
	{
		Tool = -1;
		Selected = -1;
	}
	else if (Code == EditCash)
	{
		OpenCashEditor();
	}
	else if (Code == 80 || Code == 81)
	{
		if (Code == 80)
		{
			TutorialIndex = std::max(0, TutorialIndex - 1);
		}
		else if (TutorialIndex + 1 == static_cast<int>(Session::Tutorial().size()))
		{
			ShowTutorial = false;
		}
		else
		{
			++TutorialIndex;
		}

		if (Session::Tutorial().at(TutorialIndex).Target == "Waypoint1")
		{
			TutorialSide = Game.GetWorld().Map.Path.front().X >= 360;
		}

		HighlightUntil = 0;
	}
	else if (Code == 82)
	{
		if (TutorialIndex == 10 || TutorialIndex == 11 || TutorialIndex == 16)
		{
			if (Game.GetWorld().Towers.empty())
			{
				Notice("Notice.BuildTower");
				return;
			}

			if (!Game.FindTower(Selected))
			{
				Selected = Game.GetWorld().Towers.front().Id;
			}

			if (TutorialIndex == 10)
			{
				TutorialSide = Game.GetWorld().Towers.front().Pos.X >= 360;
			}

			Info = true;
			Tool = -1;
		}

		Game.ShowTutorial(TutorialIndex);
		HighlightUntil = Elapsed + 4;
	}
	else if (Code == 83)
	{
		ShowTutorial = false;
	}
	else if (Code == 84)
	{
		TutorialSide = !TutorialSide;
	}
	else if (Code == 90)
	{
		Save();
		Change(TestingMap ? Page::Editor : Page::Home);
	}
	else if (Code == 91)
	{
		const Level Again = Game.GetWorld().Map;
		Begin(Again);
	}
	else if (Code == 92)
	{
		Back();
	}
	else if (Code >= 60 && Code <= 74)
	{
		const Tower* Gun = Game.FindTower(Selected);

		if (!Gun)
		{
			return;
		}

		if (Code <= 62)
		{
			if (Game.Upgrade(Selected, Code - 60, Shift))
			{
				Play(974);
			}
			else
			{
				Play(966);
				Notice("Notice.UpgradeUnavailable");
			}
		}
		else if (Code == 63)
		{
			Game.CycleTarget(Selected);
		}
		else if (Code == 64)
		{
			Game.ToggleLock(Selected);
		}
		else if (Code == 65)
		{
			const double Arc = Gun->Arc == 360 ? 100 : Gun->Arc == 100 ? 60 : Gun->Arc == 60 ? 30 : 360;
			Game.Direct(Selected, Gun->Angle, Arc);
		}
		else if (Code == 66)
		{
			const double Position = Gun->Pos.X;

			if (Game.Sell(Selected))
			{
				Selected = -1;
				Tool = -1;
				Play(951, Position);
			}
		}
		else if (Code == 67)
		{
			Tool = -2;
			Notice("Notice.MoveCost");
		}
		else if (Code == 68)
		{
			if (Game.Freak(Selected))
			{
				Play(982, Gun->Pos.X);
			}
			else
			{
				Notice("Notice.FreakRequirements");
			}
		}
		else if (Code == 69)
		{
			Tool = -3;
			Notice("Notice.Aim");
		}
		else if (Code == 70)
		{
			Tool = -4;
			Notice("Notice.LinkTarget");
		}
		else if (Code >= 71 && !Game.Fuse(Selected, Code - 71))
		{
			Notice("Notice.NoEligibleComboPartnersInRange");
		}
	}
}

void Stage::Place(Vec P, bool Shift)
{
	if (Game.IsPaused())
	{
		Notice("Notice.PressPToResume");
		return;
	}

	if (Tool >= 0)
	{
		const int Id = Game.Build(Tool, P);

		if (!Shift)
		{
			Tool = -1;
		}

		if (Id < 0)
		{
			Notice("Notice.InvalidPlacementOrInsufficientCash");
			return;
		}

		Selected = Id;
		Play(958, P.X);

		return;
	}

	const Tower* SelectedGun = Game.FindTower(Selected);

	if (Tool == -2)
	{
		Tool = -1;

		if (Game.Move(Selected, P))
		{
			Play(958, P.X);
		}
		else
		{
			Notice("Notice.CannotMove");
		}

		return;
	}

	if (Tool == -3 && SelectedGun)
	{
		const Vec From = SelectedGun->Pos;
		Game.Direct(Selected,
			std::atan2(P.Y - From.Y, P.X - From.X) * 180 / std::numbers::pi,
			SelectedGun->Arc == 360 ? 100 : SelectedGun->Arc);
		Tool = -1;
		return;
	}

	if (Tool == -5)
	{
		int Target = -1;
		double Nearest = 25;

		for (const Enemy& Unit : Game.GetWorld().Enemies)
		{
			const double Gap = Distance(Unit.Pos, P);

			if (!Unit.Captured && Unit.Hp > 0 && Gap < Nearest)
			{
				Nearest = Gap;
				Target = Unit.Id;
			}
		}

		if (Target >= 0 && Game.Focus(Target))
		{
			FocusedId = Target;
			FocusStart = Game.GetWorld().Time;
		}

		Toast.clear();
	}
	else if (Tool == -4)
	{
		const int Target = PickTower(P, Selected);

		if (Target < 0 || !Game.Join(Selected, Target))
		{
			Notice("Notice.SelectTargeter");
		}
		else
		{
			Play(986, P.X);
		}
	}

	Tool = -1;
}

void Stage::RenameMap()
{
	Naming = true;
}

void Stage::SelectTool(int Type)
{
	if (!Game.IsUnlocked(Type))
	{
		Notice("Notice.ThisDefenseIsStillLocked");
		return;
	}

	if (Game.IsPaused())
	{
		Notice("Notice.PressPToResume");
		return;
	}

	Tool = Type;
	Choice = Type;
	Selected = -1;
	Play(986);
}

int Stage::PickTower(Vec P, int Exclude) const
{
	int Target = -1;
	double Nearest = 17;

	for (const Tower& Gun : Game.GetWorld().Towers)
	{
		const double Gap = Distance(Gun.Pos, P);

		if (Gun.Enabled && Gun.Id != Exclude && Gap <= Nearest)
		{
			Nearest = Gap;
			Target = Gun.Id;
		}
	}

	return Target;
}
