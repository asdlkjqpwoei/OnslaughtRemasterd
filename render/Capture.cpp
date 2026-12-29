#include "Renderer.h"
#include <directx/d3dx12.h>
#include <wincodec.h>

void Renderer::Capture(const wchar_t* FileName)
{
	if (!FileName || !*FileName)
	{
		winrt::throw_hresult(E_INVALIDARG);
	}

	// FLIP_SEQUENTIAL preserves the last image. The current DXGI index points at the next draw.
	Frame* Latest = &Frames.front();

	for (Frame& Candidate : Frames)
	{
		if (Candidate.FenceValue > Latest->FenceValue)
		{
			Latest = &Candidate;
		}
	}

	if (!Ready || Latest->FenceValue == 0)
	{
		winrt::throw_hresult(E_UNEXPECTED);
	}

	const D3D12_RESOURCE_DESC Texture = Latest->Buffer->GetDesc();
	D3D12_PLACED_SUBRESOURCE_FOOTPRINT Layout{};
	Device->GetCopyableFootprints(&Texture, 0, 1, 0, &Layout, nullptr, nullptr, nullptr);
	const UINT Pitch = Layout.Footprint.RowPitch;
	const UINT64 Size = static_cast<UINT64>(Pitch) * PixelHeight;

	if (Size > UINT_MAX)
	{
		winrt::throw_hresult(WINCODEC_ERR_IMAGESIZEOUTOFRANGE);
	}

	const CD3DX12_HEAP_PROPERTIES Heap(D3D12_HEAP_TYPE_READBACK);
	const CD3DX12_RESOURCE_DESC Buffer = CD3DX12_RESOURCE_DESC::Buffer(Size);
	winrt::com_ptr<ID3D12Resource> Readback;
	winrt::check_hresult(Device->CreateCommittedResource(
		&Heap, D3D12_HEAP_FLAG_NONE, &Buffer, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(Readback.put())));

	WaitForFence(Latest->FenceValue);
	winrt::check_hresult(Latest->Allocator->Reset());
	ID3D12GraphicsCommandList* Commands = Latest->Commands.get();
	winrt::check_hresult(Commands->Reset(Latest->Allocator.get(), nullptr));
	const CD3DX12_TEXTURE_COPY_LOCATION Source(Latest->Buffer.get(), 0);
	const CD3DX12_TEXTURE_COPY_LOCATION Destination(Readback.get(), Layout);
	const D3D12_RESOURCE_BARRIER Begin = CD3DX12_RESOURCE_BARRIER::Transition(
		Latest->Buffer.get(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_SOURCE);
	const D3D12_RESOURCE_BARRIER End = CD3DX12_RESOURCE_BARRIER::Transition(
		Latest->Buffer.get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PRESENT);
	Commands->ResourceBarrier(1, &Begin);
	Commands->CopyTextureRegion(&Destination, 0, 0, 0, &Source, nullptr);
	Commands->ResourceBarrier(1, &End);
	winrt::check_hresult(Commands->Close());
	ID3D12CommandList* Lists[] = {Commands};
	Queue->ExecuteCommandLists(1, Lists);
	Latest->FenceValue = Signal();
	WaitForFence(Latest->FenceValue);

	winrt::com_ptr<IWICImagingFactory> Factory;
	winrt::check_hresult(
		CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(Factory.put())));
	winrt::com_ptr<IWICStream> Stream;
	winrt::check_hresult(Factory->CreateStream(Stream.put()));
	winrt::check_hresult(Stream->InitializeFromFilename(FileName, GENERIC_WRITE));
	winrt::com_ptr<IWICBitmapEncoder> Encoder;
	winrt::check_hresult(Factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, Encoder.put()));
	winrt::check_hresult(Encoder->Initialize(Stream.get(), WICBitmapEncoderNoCache));
	winrt::com_ptr<IWICBitmapFrameEncode> Image;
	winrt::check_hresult(Encoder->CreateNewFrame(Image.put(), nullptr));
	winrt::check_hresult(Image->Initialize(nullptr));
	winrt::check_hresult(Image->SetSize(PixelWidth, PixelHeight));
	WICPixelFormatGUID Format = GUID_WICPixelFormat32bppBGRA;
	winrt::check_hresult(Image->SetPixelFormat(&Format));

	if (Format != GUID_WICPixelFormat32bppBGRA)
	{
		winrt::throw_hresult(WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT);
	}

	void* Pixels = nullptr;
	const D3D12_RANGE ReadRange{0, static_cast<SIZE_T>(Size)};
	const D3D12_RANGE NoWrites{0, 0};
	winrt::check_hresult(Readback->Map(0, &ReadRange, &Pixels));
	const HRESULT Written = Image->WritePixels(PixelHeight, Pitch, static_cast<UINT>(Size), static_cast<BYTE*>(Pixels));
	Readback->Unmap(0, &NoWrites);
	winrt::check_hresult(Written);
	winrt::check_hresult(Image->Commit());
	winrt::check_hresult(Encoder->Commit());
}
