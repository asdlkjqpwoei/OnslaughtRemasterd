#include "Stage.h"
#include <microsoft.ui.xaml.window.h>
#include <winrt/Windows.System.h>
#include <chrono>
#include "Renderer.h"
#undef GetCurrentTime
#include <microsoft.ui.xaml.media.dxinterop.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Input.h>
#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.XamlTypeInfo.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Xaml.Interop.h>
#include <commctrl.h>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string_view>
#include <utility>

namespace Microsoft::Windows::Foundation::UndockedRegFreeWinRT::AutoInitialize
{
	void Initialize();
}

namespace Xaml = winrt::Microsoft::UI::Xaml;
namespace Controls = winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::Foundation::Point;
using Xaml::Input::PointerRoutedEventArgs;

struct LaunchOptions
{
	bool Probe;
	bool Snapshot;
	bool Compare;
	bool Rocket;
	bool Effects;
	int Result = 1;
	winrt::com_ptr<ID3D12Device> Device;
};

static int ReportCurrentException(const LaunchOptions& Options)
{
	const winrt::hresult Error = winrt::to_hresult();
	const std::wstring Message =
		L"Onslaught 2   " + std::to_wstring(Error.value) + L"\n" + std::wstring(winrt::to_message());

	if (Options.Probe)
	{
		std::fwprintf(stderr, L"%ls\n", Message.c_str());
	}
	else
	{
		MessageBoxW(nullptr, Message.c_str(), L"Onslaught 2", MB_ICONERROR);
	}

	return Error.value;
}

class DesktopApp : public Xaml::ApplicationT<DesktopApp, Xaml::Markup::IXamlMetadataProvider>
{
	public:
		explicit DesktopApp(LaunchOptions& Input) : Options(Input) {}

		Xaml::Markup::IXamlType GetXamlType(const winrt::Windows::UI::Xaml::Interop::TypeName& Type)
		{
			return Metadata.GetXamlType(Type);
		}

		Xaml::Markup::IXamlType GetXamlType(const winrt::hstring& Name) { return Metadata.GetXamlType(Name); }

		winrt::com_array<Xaml::Markup::XmlnsDefinition> GetXmlnsDefinitions() { return Metadata.GetXmlnsDefinitions(); }

		void OnLaunched(const Xaml::LaunchActivatedEventArgs&)
		{
			try
			{
				Resources().MergedDictionaries().Append(Controls::XamlControlsResources());
				MainWindow = Xaml::Window();
				MainWindow.Title(L"Onslaught 2");
				MainWindow.AppWindow().Resize({1240, 830});
				Panel = Controls::SwapChainPanel();
				Panel.IsTabStop(false);
				Controls::Grid Root;
				Root.IsTabStop(true);
				Root.RequestedTheme(Xaml::ElementTheme::Dark);
				Root.Children().Append(Panel);
				NameBox = Controls::TextBox();
				NameBox.MaxLength(48);
				NameBox.Width(320);
				Accept = Controls::Button();
				Accept.Click({get_weak(), &DesktopApp::OnAccept});
				Cancel = Controls::Button();
				Cancel.Click({get_weak(), &DesktopApp::OnDismiss});
				Controls::StackPanel Row;
				Row.Orientation(Controls::Orientation::Horizontal);
				Row.Spacing(10);
				Row.Children().Append(Accept);
				Row.Children().Append(Cancel);
				Controls::StackPanel Form;
				Form.Spacing(16);
				Form.VerticalAlignment(Xaml::VerticalAlignment::Center);
				Form.HorizontalAlignment(Xaml::HorizontalAlignment::Center);
				Form.Children().Append(NameBox);
				Form.Children().Append(Row);
				Dialog = Controls::Grid();
				Dialog.Background(Xaml::Media::SolidColorBrush({240, 28, 32, 36}));
				Dialog.Children().Append(Form);
				Dialog.Visibility(Xaml::Visibility::Collapsed);
				Root.Children().Append(Dialog);
				MainWindow.Content(Root);
				Graphics.Initialize(std::move(Options.Device));
				HWND Owner = nullptr;
				winrt::check_hresult(MainWindow.as<IWindowNative>()->get_WindowHandle(&Owner));
				Client.Initialize(Owner, Options.Probe);
				UpdateLabels();
				winrt::check_hresult(Panel.as<ISwapChainPanelNative>()->SetSwapChain(Graphics.GetSwapChain()));

				if (Options.Probe)
				{
					winrt::check_bool(MainWindow.DispatcherQueue().TryEnqueue({get_weak(), &DesktopApp::Probe}));
					return;
				}

				Root.PreviewKeyDown({get_weak(), &DesktopApp::OnKey});
				ConnectEvents();
				Host = Owner;
				winrt::check_bool(SetWindowSubclass(Host, HandleWindow, 1, reinterpret_cast<DWORD_PTR>(this)));
				Options.Result = 0;
				MainWindow.Activate();
				Previous = std::chrono::steady_clock::now();
				RenderToken = Xaml::Media::CompositionTarget::Rendering({get_weak(), &DesktopApp::OnFrame});
			}
			catch (...)
			{
				Fail();
			}
		}

	protected:
		void UpdateLabels()
		{
			UseChinese = Client.IsChinese();
			NameBox.Header(winrt::box_value(winrt::to_hstring(Client.Localize("Notice.MapName"))));
			Accept.Content(winrt::box_value(winrt::to_hstring(Client.Localize("Notice.Apply"))));
			Cancel.Content(winrt::box_value(winrt::to_hstring(Client.Localize("Notice.Cancel"))));
		}

		void ConnectEvents()
		{
			MainWindow.Activated({get_weak(), &DesktopApp::OnActivated});
			MainWindow.Closed({get_weak(), &DesktopApp::OnClosed});
			Panel.SizeChanged({get_weak(), &DesktopApp::OnResize});
			Panel.CompositionScaleChanged({get_weak(), &DesktopApp::OnResize});
			Panel.PointerPressed({get_weak(), &DesktopApp::OnPress});
			Panel.PointerMoved({get_weak(), &DesktopApp::OnMove});
			Panel.PointerReleased({get_weak(), &DesktopApp::OnRelease});
			Panel.PointerCaptureLost({get_weak(), &DesktopApp::OnCancel});
			Panel.PointerCanceled({get_weak(), &DesktopApp::OnCancel});
			Panel.PointerExited({get_weak(), &DesktopApp::OnLeave});
			Panel.PointerWheelChanged({get_weak(), &DesktopApp::OnWheel});
		}

		void Fail()
		{
			Options.Result = ReportCurrentException(Options);
			Exit();
		}

		void Probe()
		{
			try
			{
				if (Options.Effects)
				{
					Client.EffectsPreview(true);
				}
				else if (Options.Compare)
				{
					Client.Compare(Options.Rocket);
				}
				else
				{
					Client.Probe(Options.Snapshot);
				}

				winrt::check_hresult(Panel.as<ISwapChainPanelNative>()->SetSwapChain(nullptr));
				Options.Result = 0;
				MainWindow.Close();
			}
			catch (...)
			{
				Fail();
			}
		}

		void OnAccept(const IInspectable&, const Xaml::RoutedEventArgs&)
		{
			Client.CloseName(winrt::to_string(NameBox.Text()));
			Dialog.Visibility(Xaml::Visibility::Collapsed);
			Panel.Focus(Xaml::FocusState::Programmatic);
		}

		void OnActivated(const IInspectable&, const Xaml::WindowActivatedEventArgs& Args)
		{
			FocusPending = Args.WindowActivationState() != Xaml::WindowActivationState::Deactivated;
		}

		void OnCancel(const IInspectable&, const PointerRoutedEventArgs& Args)
		{
			if (ActivePointer == Args.Pointer().PointerId())
			{
				ActivePointer = 0;
				Client.ClearPointer();
			}
		}

		void OnClosed(const IInspectable&, const Xaml::WindowEventArgs&)
		{
			Active = false;
			RemoveWindowSubclass(Host, HandleWindow, 1);
			Xaml::Media::CompositionTarget::Rendering(RenderToken);
			Client.Save();
			Panel.as<ISwapChainPanelNative>()->SetSwapChain(nullptr);
		}

		void OnDismiss(const IInspectable&, const Xaml::RoutedEventArgs&)
		{
			Client.CloseName("");
			Dialog.Visibility(Xaml::Visibility::Collapsed);
			Panel.Focus(Xaml::FocusState::Programmatic);
		}

		void OnFrame(const IInspectable&, const IInspectable&)
		{
			const std::chrono::steady_clock::time_point Now = std::chrono::steady_clock::now();
			const double Delta = std::chrono::duration<double>(Now - Previous).count();
			Previous = Now;

			if (!Active || Busy)
			{
				return;
			}

			try
			{
				if (UseChinese != Client.IsChinese())
				{
					UpdateLabels();
				}

				if (Client.IsNaming())
				{
					if (Dialog.Visibility() == Xaml::Visibility::Collapsed)
					{
						NameBox.Text(winrt::to_hstring(Client.GetDraftName()));
						Dialog.Visibility(Xaml::Visibility::Visible);
						NameBox.Focus(Xaml::FocusState::Programmatic);
						NameBox.SelectAll();
					}

					return;
				}

				// The panel is not a keyboard target until its first layout completes.
				if (FocusPending && Panel.IsLoaded())
				{
					Panel.IsTabStop(true);
					FocusPending = !Panel.Focus(Xaml::FocusState::Programmatic);
				}

				Client.Frame(Delta);
			}
			catch (...)
			{
				Active = false;
				Fail();
			}
		}

		// A desktop key may target the host HWND instead of the XAML island.
		static LRESULT CALLBACK HandleWindow(
			HWND Window, UINT Message, WPARAM Key, LPARAM Flags, UINT_PTR, DWORD_PTR Data)
		{
			DesktopApp* App = reinterpret_cast<DesktopApp*>(Data);

			if (Message == WM_KEYDOWN && App->HandleKey(static_cast<int>(Key), (Flags & (1LL << 30)) != 0))
			{
				return 0;
			}

			return DefSubclassProc(Window, Message, Key, Flags);
		}

		bool HandleKey(int Key, bool Repeated)
		{
			if (!Active || Busy || Client.IsNaming() || Key == VK_TAB || (GetKeyState(VK_CONTROL) & 0x8000) != 0)
			{
				return false;
			}

			if (!Repeated || (Key >= VK_LEFT && Key <= VK_DOWN))
			{
				Client.Key(Key, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
			}

			return true;
		}

		void OnKey(const IInspectable&, const Xaml::Input::KeyRoutedEventArgs& Args)
		{
			Args.Handled(HandleKey(static_cast<int>(Args.Key()), Args.KeyStatus().WasKeyDown));
		}

		void OnLeave(const IInspectable&, const PointerRoutedEventArgs&) { Client.Move(-500, -500); }

		void OnMove(const IInspectable&, const PointerRoutedEventArgs& Args)
		{
			if (!ActivePointer || ActivePointer == Args.Pointer().PointerId())
			{
				const Point Dip = Args.GetCurrentPoint(Panel).Position();
				Client.Move(Dip.X * Panel.CompositionScaleX(), Dip.Y * Panel.CompositionScaleY());
			}
		}

		void OnPress(const IInspectable& Sender, const PointerRoutedEventArgs& Args)
		{
			if (ActivePointer || Busy)
			{
				return;
			}

			if (Panel.FocusState() == Xaml::FocusState::Unfocused)
			{
				FocusPending = !Panel.Focus(Xaml::FocusState::Programmatic);
			}

			OnMove(Sender, Args);
			const winrt::Microsoft::UI::Input::PointerPointProperties Props = Args.GetCurrentPoint(Panel).Properties();

			if (Props.IsRightButtonPressed())
			{
				Args.Handled(true);
				Client.Press(true);
			}
			else if (Props.IsLeftButtonPressed() && Panel.CapturePointer(Args.Pointer()))
			{
				// The panel owns the gesture. Keep the parent grid from taking
				// focus back between the press and release.
				Args.Handled(true);
				ActivePointer = Args.Pointer().PointerId();
				Client.Press(false, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
			}
		}

		void OnRelease(const IInspectable& Sender, const PointerRoutedEventArgs& Args)
		{
			if (ActivePointer == Args.Pointer().PointerId())
			{
				OnMove(Sender, Args);
				Args.Handled(true);
				ActivePointer = 0;
				Panel.ReleasePointerCapture(Args.Pointer());
				Busy = true;
				Client.Release((GetKeyState(VK_SHIFT) & 0x8000) != 0);
				Busy = false;
			}
		}

		void OnResize(const IInspectable&, const IInspectable&)
		{
			try
			{
				const float ScaleX = Panel.CompositionScaleX();
				const float ScaleY = Panel.CompositionScaleY();
				const int Width = static_cast<int>(std::round(Panel.ActualWidth() * ScaleX));
				const int Height = static_cast<int>(std::round(Panel.ActualHeight() * ScaleY));
				Active = Width > 0 && Height > 0;

				if (Active)
				{
					Graphics.Resize(Width, Height, ScaleX, ScaleY);
					Client.Resize(Width, Height);
				}
			}
			catch (...)
			{
				Fail();
			}
		}

		void OnWheel(const IInspectable&, const PointerRoutedEventArgs& Args)
		{
			Client.Wheel(Args.GetCurrentPoint(Panel).Properties().MouseWheelDelta() > 0 ? -1 : 1);
			Args.Handled(true);
		}

	private:
		LaunchOptions& Options;
		Xaml::XamlTypeInfo::XamlControlsXamlMetaDataProvider Metadata;
		Xaml::Window MainWindow{nullptr};
		Controls::SwapChainPanel Panel{nullptr};
		Controls::Grid Dialog{nullptr};
		Controls::TextBox NameBox{nullptr};
		Controls::Button Accept{nullptr};
		Controls::Button Cancel{nullptr};
		bool UseChinese = false;
		Renderer Graphics;
		Stage Client{Graphics};
		winrt::event_token RenderToken{};
		std::chrono::steady_clock::time_point Previous;
		HWND Host = nullptr;
		uint32_t ActivePointer = 0;
		bool Active = false;
		bool Busy = false;
		bool FocusPending = true;
};

static void StartApp(LaunchOptions& Options, const Xaml::ApplicationInitializationCallbackParams&)
{
	winrt::make<DesktopApp>(Options);
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR Arguments, int)
{
	const std::wstring_view Command(Arguments);
	const bool Rocket = Command == L"--compare-rocket";
	const bool Compare = Rocket || Command == L"--compare";
	const bool Effects = Command == L"--effects";
	LaunchOptions Options{Command == L"--probe" || Command == L"--snapshot" || Compare || Effects,
		Command == L"--snapshot",
		Compare,
		Rocket,
		Effects};

	try
	{
		Microsoft::Windows::Foundation::UndockedRegFreeWinRT::AutoInitialize::Initialize();
		winrt::init_apartment(winrt::apartment_type::single_threaded);
		// Finish the first hardware device creation before XAML starts its compositor.
		Options.Device = Renderer::CreateDevice();
		Xaml::Application::Start(std::bind_front(StartApp, std::ref(Options)));
		return Options.Result;
	}
	catch (...)
	{
		return ReportCurrentException(Options);
	}
}
