#pragma once

#include "Model.h"

#include <windows.h>
#include <directx/d3d12.h>
#include <winrt/base.h>
#include <imgui.h>
#include <array>
#include <vector>

// A single static surface holds either a battlefield or the twelve map previews.
// Changes are baked on the existing graphics queue before the UI reads it.
class Landscape final
{
	public:
		void Create(ID3D12Device* Device, ID3D12DescriptorHeap* Heap, UINT Frames);
		void Prepare(ID3D12GraphicsCommandList* Commands, UINT Frame);
		void Queue(ImDrawList* Canvas, const Level& Map, ImVec2 Start, ImVec2 End, bool Preview, bool Front);

	protected:
		void BuildPath(const Level& Map);
		static UINT ChooseBiome(const Level& Map, UINT Seed, bool Front);

	private:
		struct Segment
		{
			float X;
			float Y;
			float U;
			float V;
			float Length;
			float Offset;

			bool operator==(const Segment&) const = default;
		};

		struct Region
		{
			UINT X;
			UINT Y;
			UINT Width;
			UINT Height;
			UINT Count;
			UINT Seed;
			float Scale;
			UINT Biome;
		};

		struct Tile
		{
			Region View{};
			std::vector<Vec> Points;
			std::vector<Segment> Path;
			bool Dirty = false;
		};

		static constexpr UINT MaxSegments = 1024;
		static constexpr UINT Detail = 3;
		static constexpr UINT Width = 940 * Detail;
		static constexpr UINT Height = 580 * Detail;
		std::array<Tile, 12> Tiles{};
		std::vector<Segment> Edges;
		std::vector<winrt::com_ptr<ID3D12Resource>> Inputs;
		winrt::com_ptr<ID3D12Resource> Surface;
		winrt::com_ptr<ID3D12RootSignature> Layout;
		winrt::com_ptr<ID3D12PipelineState> Bake;
		D3D12_GPU_DESCRIPTOR_HANDLE Read{};
		D3D12_GPU_DESCRIPTOR_HANDLE Write{};
		UINT Pending = 0;
		bool Thumbnails = false;
};
