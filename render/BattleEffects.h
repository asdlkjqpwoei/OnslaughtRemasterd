#pragma once

#include <windows.h>
#include <directx/d3d12.h>
#include <winrt/base.h>
#include <imgui.h>
#include <vector>

struct World;

class BattleEffects final
{
	public:
		void Create(ID3D12Device* Device, DXGI_FORMAT Format, UINT Frames);
		void Queue(ImDrawList* Canvas, const World& State, double Time, ImVec2 Origin, float Scale, UINT Frame);

	protected:
		enum class Style : UINT
		{
			Exhaust,
			Reward,
			Spark,
			Flash,
			Impact,
			Fire,
			Gas,
			Nucleus,
			Plasma,
			Wave,
			Gravity
		};

		struct Emitter
		{
			float X;
			float Y;
			float Age;
			float Radius;
			float Red;
			float Green;
			float Blue;
			Style Mode;
			float Seconds = 0;
			float Expansion = 1;
			float Variation = 0;
			float Strength = 1;
		};

		static void Callback(const ImDrawList* List, const ImDrawCmd* Command);
		void Render(ID3D12GraphicsCommandList* Commands, ImVec4 Clip);

	private:
		struct Slot
		{
			winrt::com_ptr<ID3D12Resource> Inputs;
			winrt::com_ptr<ID3D12Resource> Instances;
		};

		static constexpr UINT Capacity = 4096;
		static constexpr UINT GroupSize = 16;
		winrt::com_ptr<ID3D12RootSignature> Signature;
		winrt::com_ptr<ID3D12PipelineState> Generate;
		winrt::com_ptr<ID3D12PipelineState> Compose;
		std::vector<Slot> Slots;
		std::vector<Emitter> Sources;
		UINT Current = 0;
		float Scale = 1;
};
