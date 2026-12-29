#include "Stage.h"
#include <algorithm>
#include <cmath>
#include <numbers>

std::string Stage::FitName(const std::string& Name, double Width) const
{
	const float Height = static_cast<float>(Ratio * 16);
	const float Max = static_cast<float>(Ratio * Width);

	if (Heavy->CalcTextSizeA(Height, FLT_MAX, 0, Name.c_str()).x <= Max)
	{
		return Name;
	}

	const char* End = nullptr;
	const float Suffix = Heavy->CalcTextSizeA(Height, FLT_MAX, 0, "…").x;
	Heavy->CalcTextSizeA(Height, Max - Suffix, 0, Name.c_str(), nullptr, &End);
	return std::string(Name.c_str(), End) + "…";
}

int Stage::Hit() const
{
	for (std::vector<ButtonArea>::const_reverse_iterator It = Buttons.rbegin(); It != Buttons.rend(); ++It)
	{
		if (Hover(It->X, It->Y, It->W, It->H))
		{
			return It->Action;
		}
	}

	return -1;
}

bool Stage::Hover(double A, double B, double Width, double Height) const
{
	return X >= A && X < A + Width && Y >= B && Y < B + Height;
}

ImVec2 Stage::Pixel(double A, double B) const
{
	return ImVec2(static_cast<float>(Left + Ratio * A), static_cast<float>(Top + Ratio * B));
}

Vec Stage::WorldPoint() const
{
	return Screen == Page::Battle ? Vec{X - BoardX, Y - BoardY} : Vec{X - 16, Y - 46};
}

void Stage::Area(double A, double B, double W, double H, int Code)
{
	Buttons.push_back({A, B, W, H, Code});
}

void Stage::Box(double A, double B, double W, double H, ImU32 Color, double R)
{
	Canvas->AddRectFilled(Pixel(A, B), Pixel(A + W, B + H), Color, static_cast<float>(R * Ratio));
}

void Stage::Button(
	double A, double B, double W, double H, const std::string& Label, int Code, bool Accent, bool Enabled, bool Literal)
{
	const bool Over = Enabled && Hover(A, B, W, H);
	const ImU32 Fill = Accent ? (Over ? IM_COL32(255, 216, 134, 255) : Amber)
							  : (Over ? IM_COL32(45, 99, 110, 255) : IM_COL32(40, 63, 80, 255));
	const bool HomeTool = Screen == Page::Home && ((Code >= 14 && Code <= 19) || Code == 2 || Code == 3 || Code == 4);
	const bool Wave = Screen == Page::Battle && Code == 52;
	const double Cut = std::min(5.0, H * 0.14);
	Plate(A, B, W, H, Enabled ? Fill : IM_COL32(23, 37, 49, 255), Cut, Enabled);

	if (Over && !Accent)
	{
		Line(A + Cut, B + 0.5, A + W - Cut, B + 0.5, Mint, 1.6);
		Line(A + Cut, B + H - 1, A + W - Cut, B + H - 1, IM_COL32(75, 220, 195, 167), 1.25);
	}

	const double Size = H >= 37 ? 17 : 14;
	const std::string Caption = Literal ? Label : Localize(Label);

	if (HomeTool || Wave || Code == 1)
	{
		const double Span =
			Heavy->CalcTextSizeA(static_cast<float>(Size * Ratio), FLT_MAX, 0, Caption.c_str()).x / Ratio;
		const double Space = (W - Span) / 2;
		const double Icon = std::min(H * 0.49, Space - 10.0);

		if (Icon >= 10.5)
		{
			Insignia(Code,
				A + std::min(Space * 0.52, H * 0.62),
				B + H * 0.5,
				Icon,
				!Enabled     ? IM_COL32(116, 140, 155, 255)
					: Accent ? Ink
							 : Mint);
		}
	}

	Text(A + W / 2,
		B + (H - Size) / 2 - 1,
		Size,
		Caption,
		Enabled ? (Accent ? Ink : Paper) : Muted,
		true,
		W - 10,
		true,
		true);

	if (Enabled)
	{
		Area(A, B, W, H, Code);
	}
}

void Stage::Disc(double A, double B, double R, ImU32 Color, double Thickness)
{
	const ImVec2 Middle = Pixel(A, B);

	if (Thickness > 0)
	{
		Canvas->AddCircle(Middle, static_cast<float>(R * Ratio), Color, 0, static_cast<float>(Ratio * Thickness));
	}
	else
	{
		Canvas->AddCircleFilled(Middle, static_cast<float>(R * Ratio), Color);
	}
}

void Stage::Line(double A, double B, double U, double V, ImU32 Color, double Width)
{
	Canvas->AddLine(Pixel(A, B), Pixel(U, V), Color, static_cast<float>(Width * Ratio));
}

void Stage::Outline(double A, double B, double W, double H, ImU32 Color, double R)
{
	Canvas->AddRect(Pixel(A, B), Pixel(A + W, B + H), Color, static_cast<float>(R * Ratio), static_cast<float>(Ratio));
}

void Stage::Route(const Level& Map, double A, double B, double Factor, bool Preview)
{
	const bool Front = Screen == Page::Home;
	const double LeftEdge = Preview ? A - 29 : A;
	const double TopEdge = Preview ? B - 2 : B;
	const double Width = Preview ? 200 : Front ? 940 : 720;
	const double Height = Preview ? 94 : Front ? 580 : 480;
	const ImVec2 Start = Pixel(LeftEdge, TopEdge);
	const ImVec2 End = Pixel(LeftEdge + Width, TopEdge + Height);
	Canvas->PushClipRect(Start, End, true);
	Graphics.DrawLandscape(Canvas, Map, Start, End, Preview, Front);

	if (!Map.Path.empty())
	{
		DrawOutpost(Map, A, B, Factor, Preview);
	}

	Canvas->PopClipRect();
}

void Stage::Text(double A,
	double B,
	double Size,
	const std::string& Source,
	ImU32 Color,
	bool Bold,
	double Width,
	bool Center,
	bool Literal)
{
	const std::string Value = Literal ? Source : Localize(Source);
	ImFont* Font = Bold ? Heavy : Body;
	float Height = static_cast<float>(Ratio * Size);
	ImVec2 Start = Pixel(A, B);
	float Wrap = static_cast<float>(Ratio * Width);

	if (Center)
	{
		float Span = Font->CalcTextSizeA(Height, FLT_MAX, 0, Value.c_str()).x;

		if (Wrap > 0 && Span > Wrap)
		{
			Height *= Wrap / Span;
			Span = Wrap;
		}

		Start.x -= Span / 2;
		Wrap = 0;
	}

	const bool Title = Screen == Page::Home && Size == 63;

	if (Title)
	{
		const ImVec2 Shadow{Start.x, Start.y + static_cast<float>(3.25 * Ratio)};
		Canvas->AddText(Font, Height, Shadow, IM_COL32(1, 9, 15, 255), Value.c_str());
		const ImVec2 Lip{Start.x, Start.y + static_cast<float>(1.72 * Ratio)};
		Canvas->AddText(Font,
			Height,
			Lip,
			Color == Amber ? IM_COL32(153, 75, 28, 255) : IM_COL32(75, 107, 122, 255),
			Value.c_str());
	}

	const int Begin = Canvas->VtxBuffer.Size;
	Canvas->AddText(Font, Height, Start, Color, Value.c_str(), nullptr, Wrap);

	if (Title)
	{
		for (int I = Begin; I < Canvas->VtxBuffer.Size; ++I)
		{
			ImDrawVert& V = Canvas->VtxBuffer[I];
			const double T = std::clamp((V.pos.y - Start.y) / Height, 0.0f, 1.0f);
			const int Tone = static_cast<int>(53 * T);
			V.col = Color == Amber ? IM_COL32(255, 225 - Tone, 148 - Tone * 2, 255)
								   : IM_COL32(255 - Tone, 255 - 3 * Tone / 5, 255 - Tone / 2, 255);
		}
	}
}

void Stage::Turret(int Type, double A, double B, double Scale, double Angle, ImU32 Tint)
{
	const double Time = Screen == Page::Battle ? Game.DisplayTime() : Elapsed;
	DrawTurret(Type, A, B, Scale, Angle, Tint, Time, -1, 0);
}

void Stage::Header(const std::string& Label)
{
	Text(28, 16, 32, Label, Paper, true);
	Line(28, 68, 912, 68, IM_COL32(73, 106, 126, 255));
	Line(28, 68, 99, 68, Mint, 2.1);
	Line(102, 68, 114, 68, Mint, 2.1);
	Line(117, 68, 123, 68, Mint, 2.1);
	Button(828, 18, 84, 32, "Menu.Back", 1);
}

void Stage::Home()
{
	DrawFront();
	Button(838, 20, 78, 31, HasChinese ? "Menu.SwitchLanguage" : "Menu.EN", 5, false, HasChinese);
	Text(470, 31, 13, "Menu.Kicker", Mint, true, 340, true);
	const double Word = Heavy->CalcTextSizeA(static_cast<float>(Ratio * 63), FLT_MAX, 0, "Onslaught").x / Ratio;
	const double Number = Heavy->CalcTextSizeA(static_cast<float>(Ratio * 63), FLT_MAX, 0, "2").x / Ratio;
	const double Start = 470 - (Word + Number + 13) / 2;
	Text(Start, 43, 63, "Onslaught", Paper, true, 0, false, true);
	Text(Start + Word + 13, 43, 63, "2", Amber, true);
	Line(291, 132, 376, 132, Slate);
	Line(564, 132, 649, 132, Slate);
	Text(470, 122, 15, "Menu.ChooseYourOperation", Muted, true, 175, true);
	const char* Titles[] = {"Menu.Easy", "Options.Medium", "Menu.Hard", "Menu.Extreme"};
	const char* Labels[] = {"Menu.FirstLine", "Menu.Standard", "Menu.Veteran", "Menu.Elite"};

	for (int I = 0; I < 4; ++I)
	{
		const double A = 290 + 185 * (I % 2);
		const double B = 154 + 74 * (I / 2);
		const bool Enabled = I < 3 || User.Available("extreme");
		const bool Over = Enabled && Hover(A, B, 175, 64);
		const bool Primary = I == 0;
		const ImU32 Fill = Primary ? (Over ? IM_COL32(255, 216, 145, 255) : Amber) : Over ? Slate : Panel;
		Plate(A, B, 175, 64, Enabled ? Fill : IM_COL32(24, 39, 52, 255), 8, Enabled);
		const ImU32 Stripe = Primary ? IM_COL32(102, 66, 27, 69) : IM_COL32(119, 176, 189, 27);

		for (int J = 0; J < 4; ++J)
		{
			const double S = A + 104 + J * 6;
			Line(S, B + 59, S + 26, B + 5, Stripe, 2.3);
		}

		Disc(A + 143, B + 33, 25.4, IM_COL32(5, 15, 24, 118));
		Disc(A + 143, B + 33, 25.4, Primary ? IM_COL32(255, 239, 175, 214) : IM_COL32(155, 199, 225, 88), 1);
		Line(A + 4, B + 12, A + 4, B + 52, Primary ? Ink : Enabled ? Mint : Slate, 2.1);

		if (Over && !Primary)
		{
			Line(A + 8, B + 0.65, A + 167, B + 0.65, Mint, 1.5);
		}

		Text(A + 14, B + 6, 21, Titles[I], Primary ? Ink : Enabled ? Paper : Muted, true);
		Text(A + 14,
			B + 35,
			13,
			Enabled ? (User.GetProgress().Completed[I] ? "Menu.Completed" : Labels[I]) : "Menu.ExtremeGoal",
			Primary ? Ink : Muted,
			false,
			110);
		Turret(
			I, A + 143, B + 33, 1.19, -45 + (Over ? std::sin(Elapsed * 3) * 16 : 0), Enabled ? 0xffffffff : 0x70ffffff);

		if (Enabled)
		{
			Area(A, B, 175, 64, 10 + I);
		}
		else
		{
			Disc(A + 158, B + 48, 10, Ink);
			Insignia(1005, A + 158, B + 48, 13, Muted);
		}
	}

	Line(290, 308, 650, 308, Slate);
	Button(290, 325, 175, 37, "Menu.QuickTutorial", 14);
	Button(475, 325, 175, 37, "Options.Challenges", 15, false, User.Available("challenge"));
	Button(290, 370, 175, 37, "Menu.CustomMaps", 16);
	Button(475, 370, 175, 37, "Options.Sandbox", 17, false, User.Available("sandbox"));
	Button(290, 415, 175, 37, "Menu.Mods", 18, Prefs.ModActive);
	Button(475, 415, 175, 37, "Menu.MyRecords", 19);
	Line(290, 469, 650, 469, Slate);
	Button(290, 486, 114, 32, "Battle.Controls", 3);
	Button(413, 486, 114, 32, "Battle.Combos", 4);
	Button(536, 486, 114, 32, "Battle.Settings", 2);
	std::string Note = "Gaby Vanhegan     /     2350-gaby";

	if (Hover(475, 325, 175, 37) && !User.Available("challenge"))
	{
		Note = "Menu.OpenTheTutorialToUnlockChallenges";
	}
	else if (Hover(475, 370, 175, 37) && !User.Available("sandbox"))
	{
		Note = "Menu.CompleteMediumToUnlockSandbox";
	}

	Text(470, 534, 13, Note, Muted, false, 372, true);
}

void Stage::MapMenu()
{
	const bool Local = Screen == Page::Workshop;
	const std::vector<Level>& Maps = Local ? User.GetMaps() : Session::Maps();
	const int Count = Local ? static_cast<int>(Maps.size()) : 12;
	Header(Local ? "Menu.CustomMaps" : "Menu.ChooseAMap");
	std::string Label = RankName(Rules.Rank);

	if (Rules.Mode == GameMode::Challenge)
	{
		Label = Rules.Goal.Name;
	}
	else if (Rules.Mode == GameMode::Sandbox || Rules.Mode == GameMode::SuperSandbox)
	{
		Label = Rules.Mode == GameMode::Sandbox ? "Options.Sandbox" : "Options.SuperSandbox";
	}

	Text(28, 79, 17, Local ? "Menu.SavedOnThisDevice" : Label, Amber, true);

	if (Local)
	{
		Button(607, 76, 143, 30, "Menu.ImportJSON", 22);
		Button(760, 76, 152, 30, "Menu.CreateMap", 23, true);
	}
	else
	{
		Button(760, 76, 152, 30, "Menu.CustomMaps", 16);

		if ((Rules.Mode == GameMode::Sandbox || Rules.Mode == GameMode::SuperSandbox) && User.Available("sandbox2"))
		{
			Button(552, 76, 196, 30, "Menu.SwitchSandboxTier", 21);
		}
	}

	if (!Count)
	{
		Text(470, 247, 30, "Menu.BuildYourOwnRoute", Paper, true, 600, true);
		Text(470, 291, 17, "Menu.ImportHint", Muted, false, 720, true);
	}

	for (int I = 0; I < 12 && I + Index * 12 < Count; ++I)
	{
		const int Id = Index * 12 + I;
		const Level& Map = Maps[Id];
		const double A = 28 + (I % 4) * 224;
		const double B = 117 + (I / 4) * 143;
		const bool Pointed = Hover(A, B, 212, 134);
		Plate(A, B, 212, 134, Pointed ? Slate : Panel, 6, Pointed);
		Box(A + 5, B + 5, 202, 96, Ink, 1);
		Route(Map, A + 35, B + 8, 0.19, true);
		Outline(A + 6, B + 6, 200, 94, Pointed ? Mint : IM_COL32(128, 161, 167, 155));

		if (!Local)
		{
			// Keep the name field clear even for translated maps.
			const std::string Name = Localize(Map.Name);
			const double Span =
				Heavy->CalcTextSizeA(static_cast<float>(16 * Ratio), FLT_MAX, 0, Name.c_str()).x / Ratio;

			if (Span < 165)
			{
				for (int J = 0; J < 3; ++J)
				{
					Line(A + 185 + 6 * J,
						B + 122,
						A + 189 + 6 * J,
						B + 112,
						Pointed ? Mint : IM_COL32(89, 118, 131, 141),
						2.5);
				}
			}
		}

		Text(A + 12,
			B + 105,
			16,
			FitName(Local ? Map.Name : Localize(Map.Name), Local ? 102 : 190),
			Paper,
			true,
			0,
			false,
			true);
		Area(A, B, 212, 134, 100 + I);

		if (Local)
		{
			Button(A + 119, B + 103, 50, 26, "Menu.Edit", 120 + I);
			Button(A + 174, B + 103, 32, 26, "X", 140 + I);
		}
	}

	if (Local)
	{
		Button(28, 548, 92, 25, "Weapon.Previous", 24, false, Index > 0);
		Text(470, 550, 14, "Menu.EditHint", Muted, false, 500, true);
		Button(820, 548, 92, 25, "Weapon.Next", 25, false, Count > 12 * (Index + 1));
	}
}
