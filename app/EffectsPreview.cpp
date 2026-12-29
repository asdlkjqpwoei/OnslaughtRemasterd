#include "Stage.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <numbers>
#include <stdexcept>

// Only called by isolated command-line probes. The plates exercise production
// draw paths without changing the selected map, profile or simulation.
void Stage::EffectsPreview(bool Animate)
{
	if (!Demo || (Animate && !std::filesystem::create_directory("EffectFrames")))
	{
		throw std::runtime_error("An empty effects output directory is required");
	}

	if (Animate)
	{
		Graphics.Resize(1504, 928, 1.6f, 1.6f);
		Resize(1504, 928);
	}

	const int Frames = Animate ? 180 : 1;

	for (int PageIndex = 0; PageIndex < 2; ++PageIndex)
	{
		for (int I = 0; I < Frames; ++I)
		{
			ImGui::GetIO().DeltaTime = 1.0f / 60;
			ImGui_ImplDX12_NewFrame();
			ImGui::NewFrame();
			Canvas = ImGui::GetBackgroundDrawList();
			Box(0, 0, 940, 580, Ink);
			Text(27, 17, 25, "Onslaught 2", Paper, true);
			const bool Impacts = PageIndex == 1;
			const char* Chinese = Impacts ? "爆炸与能量场" : "组合技与弹体";
			const char* English = Impacts ? "Impacts and fields" : "Combos and ordnance";
			Text(331, 23, 17, IsChinese() ? Chinese : English, Mint, true, 278, true, true);
			Text(773, 25, 13, Impacts ? "02   /   02" : "01   /   02", Muted, true, 142, true, true);
			Line(27, 62, 913, 62, Slate);

			if (Impacts)
			{
				PreviewImpacts(Animate ? I / 60.0 : 0.34);
			}
			else
			{
				PreviewProjectiles(Animate ? I / 60.0 : 1.35);
			}

			ImGui::Render();
			Graphics.Draw();

			if (Animate)
			{
				Graphics.Capture(std::format(L"EffectFrames/{:04}.png", PageIndex * Frames + I).c_str());
			}
			else
			{
				Graphics.Capture(Impacts ? L"Impacts.png" : L"Ordnance.png");
			}
		}
	}
}

void Stage::PreviewImpacts(double Time)
{
	World Scene;
	static constexpr int Ids[] = {8, 12, 13, 14, 10, 19, 18, 17};
	const double Clock = Time + 1.0;

	for (int I = 0; I < 8; ++I)
	{
		const double X = 134 + (I % 4) * 224;
		const double Y = 155 + (I / 4) * 196;
		const int Id = Ids[I];
		Box(X - 107, Y - 79, 214, 187, Panel, 9);

		for (int J : {-2, -1, 0, 1, 2})
		{
			Line(X - 98, Y + J * 27, X + 98, Y + J * 27, IM_COL32(30, 65, 78, 140));
			Line(X + J * 27, Y - 69, X + J * 27, Y + 69, IM_COL32(30, 65, 78, 140));
		}

		const Vec Center{X, Y};
		const double Age = std::fmod(Time, 1.5);
		const double Duration = Id == 8 ? 1.57 : 2.59;

		if (Id == 17)
		{
			Scene.Effects.push_back({Center, Center, 18, 1, 4, 70, Id});

			for (int J = 0; J < 3; ++J)
			{
				const double A = 2.1 * J + Time * 1.25;
				const Vec Outside{X + std::cos(A) * 61, Y + std::sin(A) * 61};
				const double Start = Clock - std::fmod(Time + J * 0.23, 0.88);
				Effect Captured{Outside, Center, 18, Start, Start + 0.83};
				Captured.SubjectType = J == 0 ? 5 : -1;
				Captured.Payload = RoundKind::Rocket;
				Captured.Angle = A * 180 / std::numbers::pi + 160;
				Scene.Effects.push_back(Captured);
			}
		}
		else if (Id == 13)
		{
			for (int J = 0; J < 5; ++J)
			{
				const Vec P{X + (J - 2) * 29, Y - (J - 2) * 14 + std::sin(7 * J) * 8};
				const double Start = Clock - Age + J * 0.065;
				Scene.Effects.push_back({P, P, 16, Start, Start + 1.56, 34, Id, 0.06});
			}
		}
		else
		{
			const double Start = Clock - Age;
			Scene.Effects.push_back(
				{Center, Center, 16, Start, Start + Duration, Id == 12 ? 73.0 : 65.0, Id, Id == 18 ? 0.105 : 0.09});
		}

		Text(X, Y + 77, 14, Combat::Recipes()[Id].Name, Paper, true, 192, true);
	}

	Graphics.DrawParticles(Canvas, Scene, Clock, Pixel(0, 0), static_cast<float>(Ratio));
	DrawSignals(Scene, {0, 0}, Clock);
	constexpr int Types[] = {1, 3, 13, 14};
	constexpr const char* Labels[] = {"Laser", "Tazer", "Fusion", "Railgun"};

	for (int I = 0; I < 4; ++I)
	{
		const double X = 134 + I * 224;
		Box(X - 107, 470, 214, 89, Panel, 9);
		const Vec Start{X - 75, 509};
		const Vec End{X + 75, 494};
		const double Born = Clock - std::fmod(Time + I * 0.13, 0.64);
		const Effect Ray{Start, End, Types[I], Born, Born + 0.82};
		DrawBeam(Ray, Start, End, Clock);
		Text(X, 525, 14, Labels[I], Paper, true, 192, true);
	}
}

void Stage::PreviewProjectiles(double Time)
{
	World Scene;
	const double Clock = Time + 1;
	const std::array<Recipe, 20>& Recipes = Combat::Recipes();

	for (int I = 0; I < static_cast<int>(Recipes.size()); ++I)
	{
		const std::string& Key = Recipes[I].Key;
		const double X = 111 + (I % 5) * 179.5;
		const double Y = 127 + (I / 5) * 123.5;
		Box(X - 85, Y - 51, 170, 116, Panel, 9);
		Text(X - 76, Y - 43, 10, std::format("{:02}", I + 1), Muted, true, 40, false, true);
		Text(X, Y + 37, 13, Recipes[I].Name, Paper, true, 153, true);
		World::Round Shot;
		Shot.Combo = I;
		Shot.Birth = 1;
		Shot.Angle = -28 + std::sin(Time * 3 + I) * 4;
		Shot.Pos = {X, Y};
		Shot.PreviousPos = {X - 1, Y + 0.25};

		if (Key == "blackhole")
		{
			Scene.Effects.push_back({Shot.Pos, Shot.Pos, 18, 1, 4, 40, I});
		}
		else if (Key == "shockwave")
		{
			Shot.Type = RoundKind::Wave;
			DrawBeam({{X - 55, Y + 8}, {X + 55, Y - 8}, 3, Clock - 0.08, Clock + 0.31},
				{X - 55, Y + 8},
				{X + 55, Y - 8},
				Clock);

			for (int Side : {-1, 1})
			{
				const double D = Side * (20 + std::fmod(Time * 70, 32.0));
				Shot.Birth = Clock - 0.5;
				Shot.PreviousPos = {X - Side * 1.0, Y + Side * 0.15};
				DrawWave(Shot, {X + D, Y - D * 0.15}, Clock);
			}
		}
		else
		{
			const bool Mine = Key.ends_with("landmine");
			const bool Bomb = Key.ends_with("clusterbomb");
			Shot.Type = Mine ? RoundKind::Mine : Bomb ? RoundKind::Cluster : RoundKind::Rocket;

			if (Mine)
			{
				Shot.Angle = 0;
			}

			const double Scale = Mine ? 3.1 : Bomb ? 3.3 : Key.ends_with("bfg") ? 1.67 : 2.92;
			DrawRound(Shot, Shot.Pos, 4, Clock, Scale);
		}
	}

	Graphics.DrawParticles(Canvas, Scene, Clock, Pixel(0, 0), static_cast<float>(Ratio));
}
