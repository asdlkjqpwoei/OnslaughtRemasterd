#pragma once

#include "BattleEffects.h"
#include "Landscape.h"

#include <windows.h>
#include <directx/d3d12.h>
#include <dxgi1_4.h>
#include <winrt/base.h>
#include <array>
#include <bitset>
#include <filesystem>
#include <memory>
#include <vector>
#include <imgui.h>
#include <backends/imgui_impl_dx12.h>

class Renderer final
{
	public:
		Renderer() = default;
		Renderer(const Renderer&) = delete;
		Renderer& operator=(const Renderer&) = delete;
		~Renderer() noexcept;

		static winrt::com_ptr<ID3D12Device> CreateDevice();

		IDXGISwapChain* GetSwapChain() const;

		void Capture(const wchar_t* FileName);
		void Draw();
		void DrawLandscape(ImDrawList* Canvas, const Level& Map, ImVec2 Start, ImVec2 End, bool Preview, bool Front);
		void DrawParticles(ImDrawList* Canvas, const World& State, double Time, ImVec2 Origin, float Scale);
		void Initialize(winrt::com_ptr<ID3D12Device> InDevice);
		ImFont* LoadFont(const std::filesystem::path& Path, bool Merge = false);
		void Resize(UINT Width, UINT Height, float ScaleX, float ScaleY);
		void WaitForIdle();

	protected:
		static void Allocate(
			ImGui_ImplDX12_InitInfo* Info, D3D12_CPU_DESCRIPTOR_HANDLE* Cpu, D3D12_GPU_DESCRIPTOR_HANDLE* Gpu);
		static void Free(
			ImGui_ImplDX12_InitInfo* Info, D3D12_CPU_DESCRIPTOR_HANDLE Cpu, D3D12_GPU_DESCRIPTOR_HANDLE Gpu);

		void CreatePipeline();
		void CreateTargets();

		UINT64 Signal();
		void WaitForFence(UINT64 Value);

	private:
		struct Frame
		{
			winrt::com_ptr<ID3D12CommandAllocator> Allocator;
			winrt::com_ptr<ID3D12GraphicsCommandList> Commands;
			winrt::com_ptr<ID3D12Resource> Buffer;
			D3D12_CPU_DESCRIPTOR_HANDLE Target{};
			UINT64 FenceValue = 0;
		};

		static constexpr UINT FrameCount = 2;
		static constexpr DXGI_FORMAT ColorFormat = DXGI_FORMAT_B8G8R8A8_UNORM;

		winrt::com_ptr<ID3D12Device> Device;
		winrt::com_ptr<ID3D12CommandQueue> Queue;
		winrt::com_ptr<IDXGISwapChain3> SwapChain;
		winrt::com_ptr<ID3D12DescriptorHeap> Images;
		std::bitset<64> Slots;
		// Keep each read-only font mapped until the ImGui context has been destroyed.
		using FontView = std::unique_ptr<void, decltype(&UnmapViewOfFile)>;
		std::vector<FontView> FontFiles;
		bool Started = false;
		winrt::com_ptr<ID3D12DescriptorHeap> TargetHeap;
		winrt::com_ptr<ID3D12Fence> Fence;
		winrt::handle FenceEvent;
		UINT64 LastSignal = 0;
		std::array<Frame, FrameCount> Frames{};
		UINT PixelWidth = 64;
		UINT PixelHeight = 64;
		BattleEffects Effects;
		Landscape Ground;
		bool Ready = false;
};
