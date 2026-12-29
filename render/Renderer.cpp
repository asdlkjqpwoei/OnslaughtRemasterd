#include "Renderer.h"
#include <directx/d3dx12.h>
#include <cmath>
#include <utility>

Renderer::~Renderer() noexcept
{
	try
	{
		WaitForIdle();
	}
	catch (...)
	{
		// A removed device cannot be drained. Destruction must still release the COM objects.
	}

	if (Started)
	{
		ImGui_ImplDX12_Shutdown();
		ImGui::DestroyContext();
	}
}

winrt::com_ptr<ID3D12Device> Renderer::CreateDevice()
{
	winrt::com_ptr<ID3D12Device> Hardware;
	winrt::check_hresult(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(Hardware.put())));
	return Hardware;
}

IDXGISwapChain* Renderer::GetSwapChain() const
{
	return SwapChain.get();
}

void Renderer::Draw()
{
	if (!Ready)
	{
		return;
	}

	const UINT FrameIndex = SwapChain->GetCurrentBackBufferIndex();
	Frame& Current = Frames[FrameIndex];
	WaitForFence(Current.FenceValue);
	winrt::check_hresult(Current.Allocator->Reset());
	ID3D12GraphicsCommandList* Commands = Current.Commands.get();
	winrt::check_hresult(Commands->Reset(Current.Allocator.get(), nullptr));

	const D3D12_RESOURCE_BARRIER Begin = CD3DX12_RESOURCE_BARRIER::Transition(
		Current.Buffer.get(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
	const D3D12_RESOURCE_BARRIER End = CD3DX12_RESOURCE_BARRIER::Transition(
		Current.Buffer.get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
	Commands->ResourceBarrier(1, &Begin);
	Commands->OMSetRenderTargets(1, &Current.Target, FALSE, nullptr);
	const float Background[] = {0.035f, 0.042f, 0.065f, 1};
	Commands->ClearRenderTargetView(Current.Target, Background, 0, nullptr);
	ID3D12DescriptorHeap* Heaps[] = {Images.get()};
	Commands->SetDescriptorHeaps(1, Heaps);
	Ground.Prepare(Commands, FrameIndex);
	ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), Commands);
	Commands->ResourceBarrier(1, &End);
	winrt::check_hresult(Commands->Close());

	ID3D12CommandList* Lists[] = {Commands};
	Queue->ExecuteCommandLists(1, Lists);
	const HRESULT Presented = SwapChain->Present(1, 0);
	Current.FenceValue = Signal();
	winrt::check_hresult(Presented);
}

void Renderer::DrawLandscape(ImDrawList* Canvas, const Level& Map, ImVec2 Start, ImVec2 End, bool Preview, bool Front)
{
	Ground.Queue(Canvas, Map, Start, End, Preview, Front);
}

void Renderer::DrawParticles(ImDrawList* Canvas, const World& State, double Time, ImVec2 Origin, float Scale)
{
	Effects.Queue(Canvas, State, Time, Origin, Scale, SwapChain->GetCurrentBackBufferIndex());
}

void Renderer::Initialize(winrt::com_ptr<ID3D12Device> InDevice)
{
	if (Device || !InDevice)
	{
		winrt::throw_hresult(E_UNEXPECTED);
	}

	Device = std::move(InDevice);
	winrt::com_ptr<IDXGIFactory2> Factory;
	winrt::check_hresult(CreateDXGIFactory2(0, IID_PPV_ARGS(Factory.put())));
	D3D12_COMMAND_QUEUE_DESC QueueDescription{};
	QueueDescription.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
	winrt::check_hresult(Device->CreateCommandQueue(&QueueDescription, IID_PPV_ARGS(Queue.put())));
	winrt::check_hresult(Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(Fence.put())));
	FenceEvent.attach(winrt::check_pointer(CreateEventW(nullptr, FALSE, FALSE, nullptr)));

	DXGI_SWAP_CHAIN_DESC1 Description{};
	Description.Width = PixelWidth;
	Description.Height = PixelHeight;
	Description.Format = ColorFormat;
	Description.SampleDesc.Count = 1;
	Description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	Description.BufferCount = FrameCount;
	Description.Scaling = DXGI_SCALING_STRETCH;
	Description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
	Description.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
	winrt::com_ptr<IDXGISwapChain1> Composition;
	winrt::check_hresult(Factory->CreateSwapChainForComposition(Queue.get(), &Description, nullptr, Composition.put()));
	SwapChain = Composition.as<IDXGISwapChain3>();
	CreatePipeline();
	Effects.Create(Device.get(), ColorFormat, FrameCount);

	D3D12_DESCRIPTOR_HEAP_DESC HeapDescription{};
	HeapDescription.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	HeapDescription.NumDescriptors = FrameCount;
	winrt::check_hresult(Device->CreateDescriptorHeap(&HeapDescription, IID_PPV_ARGS(TargetHeap.put())));

	for (Frame& Current : Frames)
	{
		winrt::check_hresult(
			Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(Current.Allocator.put())));
		winrt::check_hresult(Device->CreateCommandList(
			0, D3D12_COMMAND_LIST_TYPE_DIRECT, Current.Allocator.get(), nullptr, IID_PPV_ARGS(Current.Commands.put())));
		winrt::check_hresult(Current.Commands->Close());
	}

	CreateTargets();
	Ready = true;
}

void Renderer::Resize(UINT Width, UINT Height, float ScaleX, float ScaleY)
{
	if (!Ready || Width == 0 || Height == 0)
	{
		return;
	}

	if (!std::isfinite(ScaleX) || !std::isfinite(ScaleY) || ScaleX <= 0.0f || ScaleY <= 0.0f)
	{
		winrt::throw_hresult(E_INVALIDARG);
	}

	if (Width != PixelWidth || Height != PixelHeight)
	{
		WaitForIdle();
		Ready = false;

		for (Frame& Current : Frames)
		{
			Current.Buffer = nullptr;
		}

		winrt::check_hresult(SwapChain->ResizeBuffers(FrameCount, Width, Height, ColorFormat, 0));
		PixelWidth = Width;
		PixelHeight = Height;
		CreateTargets();
		Ready = true;
	}

	// The panel is sized in DIPs even when the swap chain's pixel dimensions have not changed.
	const DXGI_MATRIX_3X2_F Transform{1.0f / ScaleX, 0.0f, 0.0f, 1.0f / ScaleY, 0.0f, 0.0f};
	winrt::check_hresult(SwapChain->SetMatrixTransform(&Transform));
}

void Renderer::WaitForIdle()
{
	if (Ready)
	{
		WaitForFence(Signal());
	}
}

void Renderer::Allocate(
	ImGui_ImplDX12_InitInfo* Info, D3D12_CPU_DESCRIPTOR_HANDLE* Cpu, D3D12_GPU_DESCRIPTOR_HANDLE* Gpu)
{
	Renderer& Self = *static_cast<Renderer*>(Info->UserData);
	UINT Slot = 0;

	while (Slot < Self.Slots.size() && Self.Slots.test(Slot))
	{
		++Slot;
	}

	if (Slot == Self.Slots.size())
	{
		winrt::throw_hresult(E_OUTOFMEMORY);
	}

	Self.Slots.set(Slot);
	const UINT Size = Self.Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	*Cpu = CD3DX12_CPU_DESCRIPTOR_HANDLE(Self.Images->GetCPUDescriptorHandleForHeapStart(), Slot, Size);
	*Gpu = CD3DX12_GPU_DESCRIPTOR_HANDLE(Self.Images->GetGPUDescriptorHandleForHeapStart(), Slot, Size);
}

void Renderer::Free(ImGui_ImplDX12_InitInfo* Info, D3D12_CPU_DESCRIPTOR_HANDLE Cpu, D3D12_GPU_DESCRIPTOR_HANDLE)
{
	Renderer& Self = *static_cast<Renderer*>(Info->UserData);
	const UINT Size = Self.Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
	Self.Slots.reset((Cpu.ptr - Self.Images->GetCPUDescriptorHandleForHeapStart().ptr) / Size);
}

ImFont* Renderer::LoadFont(const std::filesystem::path& Path, bool Merge)
{
	ImFontAtlas* Atlas = ImGui::GetIO().Fonts;
	ImFontConfig Config;
	Config.MergeMode = Merge;
	const HANDLE Raw = CreateFileW(Path.c_str(),
		GENERIC_READ,
		FILE_SHARE_READ | FILE_SHARE_DELETE,
		nullptr,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,
		nullptr);

	if (Raw != INVALID_HANDLE_VALUE)
	{
		winrt::handle File;
		File.attach(Raw);
		LARGE_INTEGER Size{};

		if (GetFileSizeEx(File.get(), &Size) && Size.QuadPart > 100 && Size.QuadPart <= INT_MAX)
		{
			winrt::handle Mapping;
			Mapping.attach(CreateFileMappingW(File.get(), nullptr, PAGE_READONLY, 0, 0, nullptr));

			if (Mapping)
			{
				FontView View(MapViewOfFile(Mapping.get(), FILE_MAP_READ, 0, 0, 0), UnmapViewOfFile);

				if (View)
				{
					FontFiles.push_back(std::move(View));
					Config.FontDataOwnedByAtlas = false;
					return Atlas->AddFontFromMemoryTTF(
						FontFiles.back().get(), static_cast<int>(Size.QuadPart), 16, &Config);
				}
			}
		}
	}

	return Atlas->AddFontFromFileTTF(Path.string().c_str(), 16, &Config);
}

void Renderer::CreatePipeline()
{
	D3D12_DESCRIPTOR_HEAP_DESC Desc{};
	Desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
	Desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
	Desc.NumDescriptors = static_cast<UINT>(Slots.size());
	winrt::check_hresult(Device->CreateDescriptorHeap(&Desc, IID_PPV_ARGS(Images.put())));
	ImGui::CreateContext();
	ImGui::GetIO().IniFilename = nullptr;
	ImGui::GetIO().LogFilename = nullptr;
	ImGui_ImplDX12_InitInfo Info;
	Info.Device = Device.get();
	Info.CommandQueue = Queue.get();
	Info.NumFramesInFlight = FrameCount;
	Info.RTVFormat = ColorFormat;
	Info.UserData = this;
	Info.SrvDescriptorHeap = Images.get();
	Info.SrvDescriptorAllocFn = Allocate;
	Info.SrvDescriptorFreeFn = Free;
	// Reserve two permanent handles from the same heap as the UI.
	Slots.set(0);
	Slots.set(1);
	Ground.Create(Device.get(), Images.get(), FrameCount);
	winrt::check_bool(ImGui_ImplDX12_Init(&Info));
	Started = true;
	// Finish creating the UI pipeline before the first composition callback.
	winrt::check_bool(ImGui_ImplDX12_CreateDeviceObjects());
}

void Renderer::CreateTargets()
{
	const UINT Increment = Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
	CD3DX12_CPU_DESCRIPTOR_HANDLE Target(TargetHeap->GetCPUDescriptorHandleForHeapStart());

	for (UINT Index = 0; Index < FrameCount; ++Index)
	{
		Frame& Current = Frames[Index];
		winrt::check_hresult(SwapChain->GetBuffer(Index, IID_PPV_ARGS(Current.Buffer.put())));
		Current.FenceValue = 0;
		Current.Target = Target;
		Device->CreateRenderTargetView(Current.Buffer.get(), nullptr, Current.Target);
		Target.Offset(1, Increment);
	}
}

UINT64 Renderer::Signal()
{
	const UINT64 Value = LastSignal + 1;
	winrt::check_hresult(Queue->Signal(Fence.get(), Value));
	LastSignal = Value;
	return Value;
}

void Renderer::WaitForFence(UINT64 Value)
{
	UINT64 Completed = Fence->GetCompletedValue();

	if (Completed < Value)
	{
		winrt::check_hresult(Fence->SetEventOnCompletion(Value, FenceEvent.get()));
		const DWORD Result = WaitForSingleObject(FenceEvent.get(), 5000);

		if (Result == WAIT_FAILED)
		{
			winrt::throw_last_error();
		}

		Completed = Fence->GetCompletedValue();
	}

	if (Completed == UINT64_MAX || Completed < Value)
	{
		winrt::check_hresult(Device->GetDeviceRemovedReason());
		winrt::throw_hresult(HRESULT_FROM_WIN32(ERROR_TIMEOUT));
	}
}
