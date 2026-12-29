#include "Landscape.h"
#include "TerrainBytecode.h"

#include <directx/d3dx12.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string_view>
#include <type_traits>

void Landscape::BuildPath(const Level& Map)
{
	Edges.clear();
	float Along = 0;

	for (std::size_t I = 1; I < Map.Path.size(); ++I)
	{
		const Vec From = Map.Path[I - 1];
		const Vec To = Map.Path[I];
		const double Length = std::hypot(To.X - From.X, To.Y - From.Y);

		if (Length > 0.0001)
		{
			Edges.push_back({static_cast<float>(From.X),
				static_cast<float>(From.Y),
				static_cast<float>((To.X - From.X) / Length),
				static_cast<float>((To.Y - From.Y) / Length),
				static_cast<float>(Length),
				Along});
			Along += static_cast<float>(Length);
		}
	}

	if (Edges.size() > MaxSegments)
	{
		throw std::length_error("Terrain path exceeds the map limit");
	}
}

// Indices correspond to the material branches in Terrain.hlsl. Dispatch by
// the untranslated map name, independently of menu order, language and gameplay.
UINT Landscape::ChooseBiome(const Level& Map, UINT Seed, bool Front)
{
	if (Front)
	{
		return 0;
	}

	static constexpr std::array<std::string_view, 13> Names{"Classic",
		"Incoming",
		"Ells",
		"Looping",
		"Sinus",
		"Puzzle",
		"Squarely",
		"Inspired",
		"Lyne",
		"Penta",
		"Bad Pipe",
		"Miss Direction",
		"Quick Tutorial"};
	const std::array<std::string_view, 13>::const_iterator Entry = std::find(Names.begin(), Names.end(), Map.Name);
	return Entry == Names.end() ? Seed % static_cast<UINT>(Names.size()) : static_cast<UINT>(Entry - Names.begin());
}

void Landscape::Create(ID3D12Device* Device, ID3D12DescriptorHeap* Heap, UINT Frames)
{
	CD3DX12_DESCRIPTOR_RANGE Output;
	Output.Init(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 0);
	CD3DX12_ROOT_PARAMETER Parameters[3];
	Parameters[0].InitAsConstants(8, 0);
	Parameters[1].InitAsShaderResourceView(0);
	Parameters[2].InitAsDescriptorTable(1, &Output);
	const CD3DX12_ROOT_SIGNATURE_DESC Description(3, Parameters);
	winrt::com_ptr<ID3DBlob> Blob;
	winrt::check_hresult(D3D12SerializeRootSignature(&Description, D3D_ROOT_SIGNATURE_VERSION_1, Blob.put(), nullptr));
	winrt::check_hresult(
		Device->CreateRootSignature(0, Blob->GetBufferPointer(), Blob->GetBufferSize(), IID_PPV_ARGS(Layout.put())));

	D3D12_COMPUTE_PIPELINE_STATE_DESC State{};
	State.pRootSignature = Layout.get();
	State.CS = {TerrainBytecode, sizeof(TerrainBytecode)};
	winrt::check_hresult(Device->CreateComputePipelineState(&State, IID_PPV_ARGS(Bake.put())));
	const CD3DX12_HEAP_PROPERTIES Local(D3D12_HEAP_TYPE_DEFAULT);
	const CD3DX12_RESOURCE_DESC Texture = CD3DX12_RESOURCE_DESC::Tex2D(
		DXGI_FORMAT_R8G8B8A8_UNORM, Width, Height, 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
	winrt::check_hresult(Device->CreateCommittedResource(&Local,
		D3D12_HEAP_FLAG_NONE,
		&Texture,
		D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
		nullptr,
		IID_PPV_ARGS(Surface.put())));
	const UINT Stride = Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	Read = Heap->GetGPUDescriptorHandleForHeapStart();
	Write = CD3DX12_GPU_DESCRIPTOR_HANDLE(Read, 1, Stride);
	const D3D12_CPU_DESCRIPTOR_HANDLE Cpu = Heap->GetCPUDescriptorHandleForHeapStart();
	Device->CreateShaderResourceView(Surface.get(), nullptr, Cpu);
	Device->CreateUnorderedAccessView(Surface.get(), nullptr, nullptr, CD3DX12_CPU_DESCRIPTOR_HANDLE(Cpu, 1, Stride));
	static_assert(sizeof(Segment) == 24 && sizeof(Region) == 32);
	const CD3DX12_HEAP_PROPERTIES Upload(D3D12_HEAP_TYPE_UPLOAD);
	const CD3DX12_RESOURCE_DESC Buffer = CD3DX12_RESOURCE_DESC::Buffer(MaxSegments * sizeof(Segment) * Tiles.size());
	Inputs.resize(Frames);

	for (winrt::com_ptr<ID3D12Resource>& Input : Inputs)
	{
		winrt::check_hresult(Device->CreateCommittedResource(&Upload,
			D3D12_HEAP_FLAG_NONE,
			&Buffer,
			D3D12_RESOURCE_STATE_GENERIC_READ,
			nullptr,
			IID_PPV_ARGS(Input.put())));
	}
}

void Landscape::Prepare(ID3D12GraphicsCommandList* Commands, UINT Frame)
{
	// Renderer has waited for this frame's fence. The surface itself remains on
	// one queue; the two transitions also order writes after the preceding draw.
	const UINT Count = Pending;
	Pending = 0;
	bool Changed = false;

	for (UINT I = 0; I < Count; ++I)
	{
		Changed = Changed || Tiles[I].Dirty;
	}

	if (!Changed)
	{
		return;
	}

	ID3D12Resource* Input = Inputs.at(Frame).get();
	const D3D12_RANGE Empty{};
	void* Data = nullptr;
	winrt::check_hresult(Input->Map(0, &Empty, &Data));
	const D3D12_RESOURCE_BARRIER Begin = CD3DX12_RESOURCE_BARRIER::Transition(
		Surface.get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	Commands->ResourceBarrier(1, &Begin);
	Commands->SetComputeRootSignature(Layout.get());
	Commands->SetPipelineState(Bake.get());
	Commands->SetComputeRootDescriptorTable(2, Write);

	for (UINT I = 0; I < Count; ++I)
	{
		Tile& Part = Tiles[I];

		if (!Part.Dirty)
		{
			continue;
		}

		const Region& R = Part.View;
		const UINT64 Offset = I * MaxSegments * sizeof(Segment);

		if (R.Count > 0)
		{
			std::memcpy(
				static_cast<unsigned char*>(Data) + Offset, Part.Path.data(), Part.Path.size() * sizeof(Segment));
		}

		Commands->SetComputeRoot32BitConstants(0, 8, &R, 0);
		Commands->SetComputeRootShaderResourceView(1, Input->GetGPUVirtualAddress() + Offset);
		Commands->Dispatch((R.Width + 15) / 16, (R.Height + 15) / 16, 1);
		Part.Dirty = false;
	}

	Input->Unmap(0, nullptr);
	const D3D12_RESOURCE_BARRIER End = CD3DX12_RESOURCE_BARRIER::Transition(
		Surface.get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	Commands->ResourceBarrier(1, &End);
}

void Landscape::Queue(ImDrawList* Canvas, const Level& Map, ImVec2 Start, ImVec2 End, bool Preview, bool Front)
{
	if (Thumbnails != Preview)
	{
		Thumbnails = Preview;

		for (Tile& Cached : Tiles)
		{
			Cached.Dirty = true;
		}
	}

	const UINT Index = Pending++;
	Tile& Part = Tiles.at(Index);

	// An editor can move points in place. Only identical input may skip resampling.
	static_assert(std::is_trivially_copyable_v<Vec> && sizeof(Vec) == 2 * sizeof(double));
	const bool Changed = Part.Points.size() != Map.Path.size() ||
		(!Map.Path.empty() && std::memcmp(Part.Points.data(), Map.Path.data(), Map.Path.size() * sizeof(Vec)) != 0);

	if (Changed)
	{
		BuildPath(Map);
		Part.Points = Map.Path;
	}

	// Use the name to keep the setting stable as the player drags waypoints.
	UINT Seed = 27;

	for (const unsigned char Letter : Map.Name)
	{
		Seed = (Seed * 31 + Letter) % 4093;
	}

	const UINT Biome = ChooseBiome(Map, Seed, Front);
	const UINT W = (Preview ? 200u : Front ? 940u : 720u) * Detail;
	const UINT H = (Preview ? 94u : Front ? 580u : 480u) * Detail;
	const UINT X = (Index % 4) * W;
	const UINT Y = (Index / 4) * H;

	if (Part.View.Width != W || Part.View.Seed != Seed || Part.View.Biome != Biome || (Changed && Part.Path != Edges))
	{
		if (Changed)
		{
			Part.Path.swap(Edges);
		}

		Part.View = {X,
			Y,
			W,
			H,
			static_cast<UINT>(Part.Path.size()),
			Seed,
			Preview ? 0.19f * Detail : static_cast<float>(Detail),
			Biome};
		Part.Dirty = true;
	}

	// Half-texel inset keeps neighbouring thumbnails out of the bilinear filter.
	const ImVec2 Min{(X + 0.5f) / Width, (Y + 0.5f) / Height};
	const ImVec2 Max{(X + W - 0.5f) / Width, (Y + H - 0.5f) / Height};
	Canvas->AddImage(ImTextureRef(Read.ptr), Start, End, Min, Max);
}
