#include "BattleEffects.h"
#include "Combat.h"
#include "EmitBytecode.h"
#include "ExpandBytecode.h"
#include "ShadeBytecode.h"

#include <directx/d3dx12.h>
#include <backends/imgui_impl_dx12.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string_view>

void BattleEffects::Create(ID3D12Device* Device, DXGI_FORMAT Format, UINT Frames)
{
	CD3DX12_ROOT_PARAMETER Parameters[4];
	Parameters[0].InitAsConstants(4, 0);
	Parameters[1].InitAsShaderResourceView(0);
	Parameters[2].InitAsUnorderedAccessView(0);
	Parameters[3].InitAsShaderResourceView(1);
	const CD3DX12_ROOT_SIGNATURE_DESC Layout(4, Parameters);
	winrt::com_ptr<ID3DBlob> Blob;
	winrt::check_hresult(D3D12SerializeRootSignature(&Layout, D3D_ROOT_SIGNATURE_VERSION_1, Blob.put(), nullptr));
	winrt::check_hresult(
		Device->CreateRootSignature(0, Blob->GetBufferPointer(), Blob->GetBufferSize(), IID_PPV_ARGS(Signature.put())));

	D3D12_COMPUTE_PIPELINE_STATE_DESC Simulation{};
	Simulation.pRootSignature = Signature.get();
	Simulation.CS = {EmitBytecode, sizeof(EmitBytecode)};
	winrt::check_hresult(Device->CreateComputePipelineState(&Simulation, IID_PPV_ARGS(Generate.put())));

	D3D12_GRAPHICS_PIPELINE_STATE_DESC Pass{};
	Pass.pRootSignature = Signature.get();
	Pass.VS = {ExpandBytecode, sizeof(ExpandBytecode)};
	Pass.PS = {ShadeBytecode, sizeof(ShadeBytecode)};
	Pass.NumRenderTargets = 1;
	Pass.RTVFormats[0] = Format;
	Pass.SampleDesc.Count = 1;
	Pass.SampleMask = UINT_MAX;
	Pass.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	Pass.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
	Pass.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	Pass.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
	Pass.DepthStencilState.DepthEnable = FALSE;
	Pass.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
	Pass.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
	D3D12_RENDER_TARGET_BLEND_DESC& Blend = Pass.BlendState.RenderTarget[0];
	Blend.BlendEnable = TRUE;
	Blend.SrcBlend = D3D12_BLEND_ONE;
	Blend.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
	Blend.SrcBlendAlpha = D3D12_BLEND_ZERO;
	Blend.DestBlendAlpha = D3D12_BLEND_ONE;
	winrt::check_hresult(Device->CreateGraphicsPipelineState(&Pass, IID_PPV_ARGS(Compose.put())));

	static_assert(sizeof(Emitter) == 48);
	const CD3DX12_HEAP_PROPERTIES Upload(D3D12_HEAP_TYPE_UPLOAD);
	const CD3DX12_HEAP_PROPERTIES Local(D3D12_HEAP_TYPE_DEFAULT);
	const CD3DX12_RESOURCE_DESC Input = CD3DX12_RESOURCE_DESC::Buffer(sizeof(Emitter) * Capacity);
	const CD3DX12_RESOURCE_DESC Output =
		CD3DX12_RESOURCE_DESC::Buffer(64ull * Capacity * GroupSize, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
	Sources.reserve(Capacity);
	Slots.resize(Frames);

	for (Slot& Frame : Slots)
	{
		winrt::check_hresult(Device->CreateCommittedResource(&Upload,
			D3D12_HEAP_FLAG_NONE,
			&Input,
			D3D12_RESOURCE_STATE_GENERIC_READ,
			nullptr,
			IID_PPV_ARGS(Frame.Inputs.put())));
		winrt::check_hresult(Device->CreateCommittedResource(&Local,
			D3D12_HEAP_FLAG_NONE,
			&Output,
			D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
			nullptr,
			IID_PPV_ARGS(Frame.Instances.put())));
	}
}

void BattleEffects::Queue(ImDrawList* Canvas, const World& State, double Time, ImVec2 Origin, float InScale, UINT Frame)
{
	Current = Frame;
	Scale = InScale;
	Sources.clear();

	// Prefer recent impacts to old smoke under extreme load. This budget has
	// no connection to the combat state or its random streams.
	for (std::vector<Effect>::const_reverse_iterator It = State.Effects.crbegin();
		It != State.Effects.crend() && Sources.size() < Capacity;
		++It)
	{
		const Effect& Item = *It;

		const bool Impact = (Item.Type == 16 || Item.Type == 18) && Item.Radius > 0;
		const bool Spark = Item.Type == 1 || Item.Type == 3 || Item.Type == 14 || Item.Type == 12 || Item.Type == 13;

		if (Item.Start > Time || Item.End <= Time || !(Impact || Spark || Item.Type == 2))
		{
			continue;
		}

		const float Age = static_cast<float>((Time - Item.Start) / (Item.End - Item.Start));
		const float X = Origin.x + static_cast<float>(Item.To.X) * Scale;
		const float Y = Origin.y + static_cast<float>(Item.To.Y) * Scale;

		// Anchor turbulence in game coordinates, never to screen resolution or the frame number.
		const float Variation =
			static_cast<float>(std::fmod(Item.Start * 1.73 + Item.To.X * 0.73 + Item.To.Y * 0.39, 17.0));

		if (Item.Type == 2)
		{
			Sources.push_back({X, Y, Age, 12, 0.62f, 0.78f, 0.84f, Style::Exhaust, 0, 1, Variation});
		}
		else if (Impact)
		{
			const bool Hole = Item.Type == 18;
			const std::string_view Key = Item.Combo >= 0 && Item.Combo < static_cast<int>(Combat::Recipes().size())
				? std::string_view(Combat::Recipes()[Item.Combo].Key)
				: std::string_view{};
			const float Seconds = static_cast<float>(Time - Item.Start);
			const double Growth = Hole ? 0.2 : Item.Grow > 0 ? Item.Grow : 0.08;
			const float Expansion = static_cast<float>(std::clamp((Time - Item.Start) / Growth, 0.0, 1.0));
			const float Strength = Hole ? static_cast<float>(std::min(1.0, (Item.End - Time) / 0.2)) : 1.0f;
			const float Radius = static_cast<float>(std::clamp(Item.Radius, 0.25, 1400.0));
			const Style Mode = Hole      ? Style::Gravity
				: Key == "napalm"        ? Style::Fire
				: Key == "poison_rocket" ? Style::Gas
				: Key == "nuke"          ? Style::Nucleus
				: Key == "shockwave"     ? Style::Wave
				: Key.ends_with("bfg")   ? Style::Plasma
										 : Style::Impact;
			const bool Electrical = Key.starts_with("sparky") || Key == "tazer_bfg";
			const bool Laser = Key.find("laser") != std::string_view::npos || Key == "bfg";
			const bool Cool = Electrical || Mode == Style::Wave;
			const float Red = Cool ? 0.25f : Laser ? 0.24f : 1.0f;
			const float Green = Cool ? 0.83f : Laser ? 1.0f : 0.54f;
			const float Blue = Cool ? 1.0f : Laser ? 0.52f : 0.14f;
			Sources.push_back({X, Y, Age, Radius, Red, Green, Blue, Mode, Seconds, Expansion, Variation, Strength});
		}
		else
		{
			const bool Laser = Item.Type == 1;
			Sources.push_back(
				{X, Y, Age, 19, Laser ? 0.14f : 0.34f, 0.9f, Laser ? 0.58f : 1.0f, Style::Spark, 0, 1, Variation});
		}
	}

	for (const FloatingReward& Reward : State.Rewards)
	{
		const double Age = (Time - Reward.Start) / 0.36;

		if (Age >= 0 && Age < 1 && Sources.size() < Capacity)
		{
			Sources.push_back({Origin.x + static_cast<float>(Reward.Pos.X) * Scale,
				Origin.y + static_cast<float>(Reward.Pos.Y) * Scale,
				static_cast<float>(Age),
				22,
				1,
				0.64f,
				0.19f,
				Style::Reward});
		}
	}

	for (const Tower& Gun : State.Towers)
	{
		const double Age = (Time - Gun.LastShot) / 0.15;

		if (Age >= 0 && Age < 1 && (Gun.Shots > 0 || Gun.Combos > 0) && Sources.size() < Capacity)
		{
			const Vec Muzzle = Gun.LastMuzzle;
			Sources.push_back({Origin.x + static_cast<float>(Muzzle.X) * Scale,
				Origin.y + static_cast<float>(Muzzle.Y) * Scale,
				static_cast<float>(Age),
				12,
				1,
				0.68f,
				0.22f,
				Style::Flash});
		}
	}

	if (!Sources.empty())
	{
		Canvas->AddCallback(Callback, this);
		Canvas->AddCallback(ImGui::GetPlatformIO().DrawCallback_ResetRenderState, nullptr);
	}
}

void BattleEffects::Callback(const ImDrawList*, const ImDrawCmd* Command)
{
	BattleEffects* Pass = static_cast<BattleEffects*>(Command->UserCallbackData);
	Pass->Render(ImGui_ImplDX12_GetRenderState()->CommandList, Command->ClipRect);
}

void BattleEffects::Render(ID3D12GraphicsCommandList* Commands, ImVec4 Clip)
{
	// Renderer::Draw has waited for this back buffer's fence before invoking us.
	Slot& Frame = Slots.at(Current);
	const D3D12_RANGE Read{0, 0};
	void* Destination = nullptr;
	winrt::check_hresult(Frame.Inputs->Map(0, &Read, &Destination));
	const D3D12_RANGE Written{0, Sources.size() * sizeof(Emitter)};
	std::memcpy(Destination, Sources.data(), Written.End);
	Frame.Inputs->Unmap(0, &Written);

	const ImVec2 Screen = ImGui::GetIO().DisplaySize;
	const float View[] = {Screen.x, Screen.y, Scale, 0};
	const UINT Count = static_cast<UINT>(Sources.size());
	Commands->SetComputeRootSignature(Signature.get());
	Commands->SetPipelineState(Generate.get());
	Commands->SetComputeRoot32BitConstants(0, 4, View, 0);
	Commands->SetComputeRootShaderResourceView(1, Frame.Inputs->GetGPUVirtualAddress());
	Commands->SetComputeRootUnorderedAccessView(2, Frame.Instances->GetGPUVirtualAddress());
	Commands->Dispatch(Count, 1, 1);
	const D3D12_RESOURCE_BARRIER Begin = CD3DX12_RESOURCE_BARRIER::Transition(
		Frame.Instances.get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	Commands->ResourceBarrier(1, &Begin);
	Commands->SetGraphicsRootSignature(Signature.get());
	Commands->SetPipelineState(Compose.get());
	Commands->SetGraphicsRoot32BitConstants(0, 4, View, 0);
	Commands->SetGraphicsRootShaderResourceView(3, Frame.Instances->GetGPUVirtualAddress());
	const D3D12_RECT Scissor{
		static_cast<LONG>(Clip.x), static_cast<LONG>(Clip.y), static_cast<LONG>(Clip.z), static_cast<LONG>(Clip.w)};
	Commands->RSSetScissorRects(1, &Scissor);
	Commands->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	Commands->DrawInstanced(4, Count * GroupSize, 0, 0);
	const D3D12_RESOURCE_BARRIER End = CD3DX12_RESOURCE_BARRIER::Transition(
		Frame.Instances.get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	Commands->ResourceBarrier(1, &End);
}
