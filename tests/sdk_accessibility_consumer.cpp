#include "desktop_boundary.hpp"
#include "PackageMeter.hpp"
#include <dcl/windows_accessibility.hpp>
#include <dcl/windows_actions.hpp>
#include <dcl/windows_bars.hpp>
#include <dcl/windows_menus.hpp>
#include <dcl/windows_deferred_failure.hpp>
#include <array>
#include <dcl_example/meter.hpp>
#include "accessibility_event_client.hpp"
#include <cmath>
#include <commctrl.h>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <system_error>
#include <typeinfo>
#include <type_traits>

namespace
{
	using namespace Dcl;
	using namespace DclTests;
	using Microsoft::WRL::ComPtr;

	void Require(bool Value, const char* Text)
	{
		if (!Value)
			throw std::runtime_error(Text);
	}

	void ReportSdkException(const char* Phase, const char* Channel, const std::exception_ptr& Error)
	{
		if (!Error)
		{
			std::printf("SDK_MSAA_EXCEPTION phase=%s channel=%s present=0%c", Phase, Channel, 10);
			return;
		}
		try
		{
			std::rethrow_exception(Error);
		}
		catch (const std::system_error& E)
		{
			std::printf("SDK_MSAA_EXCEPTION phase=%s channel=%s present=1 token=%p type=[%s] category=[%s] code=%d message=[%s]%c", Phase, Channel,
				static_cast<const void*>(&E), typeid(E).name(), E.code().category().name(), E.code().value(), E.what(), 10);
		}
		catch (const std::exception& E)
		{
			std::printf("SDK_MSAA_EXCEPTION phase=%s channel=%s present=1 token=%p type=[%s] category=standard_exception message=[%s]%c", Phase,
				Channel, static_cast<const void*>(&E), typeid(E).name(), E.what(), 10);
		}
		catch (...)
		{
			std::printf("SDK_MSAA_EXCEPTION phase=%s channel=%s present=1 token=opaque category=nonstandard_exception%c", Phase, Channel, 10);
		}
	}

	class TSdkMeterForm final : public TForm
	{
	public:
		explicit TSdkMeterForm(TConstructionKey Key)
			: TForm(Key)
		{
		}

		DclForm_CustomMeterOracle::Fields FormFields;
		unsigned Changes = 0;
		std::int64_t Last = 0;

		void Handle_LevelChanged(TComponent& Sender)
		{
			++Changes;
			Last = static_cast<DclExample::TMeter&>(Sender).GetLevel();
		}
	};

	void SdkActionProjection(TUiContext& Ui, TApplication& App)
	{
		for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
		{
			auto Form = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
			Form->Visible = false;
			auto& Actions = Form->Create<TActionList>();
			Form->SetActionList(TComponentRef<TActionList>(Actions));
			auto& Action = Actions.Add();
			Action.Caption = L"SDK Alpha";
			auto& Button = Form->Create<TButton>();
			Button.Parent = Form.get();
			Button.SetAction(TComponentRef<TAction>(Action));
			auto& Bar = Form->Create<TToolBar>();
			Bar.Parent = Form.get();
			Bar.SetShowCaptions(true);
			auto& Item = Bar.AddItem(TToolBarButtonStyle::Check);
			Item.SetAction(TComponentRef<TAction>(Action));
			auto& Status = Form->Create<TStatusBar>();
			Status.Parent = Form.get();
			Status.SetPanels(std::array{ TStatusBarPanel{ L"SDK unrelated", 120 } });
			auto& Menu = Form->Create<TMainMenu>();
			Menu.AddItem(TMenuItemKind::Command).SetAction(TComponentRef<TAction>(Action));
			Form->SetMainMenu(TComponentRef<TMainMenu>(Menu));
			unsigned Updates = 0, Executions = 0;
			Action.GetOnUpdate().BindRuntime(*Form,
				[&](TComponent&)
				{
					++Updates;
				});
			Action.GetOnExecute().BindRuntime(*Form,
				[&](TComponent&)
				{
					++Executions;
				});
			Form->Realize();
			const auto Window = Button.GetHandle(), Toolbar = Bar.GetHandle(), StatusWindow = Status.GetHandle();
			const auto Id = Item.GetNativeCommandId();
			const auto BaselineUpdates = Updates;
			ComPtr<IAccessible> Held;
			Require(AccessibleObjectFromWindow(Window, static_cast<DWORD>(OBJID_CLIENT), IID_PPV_ARGS(&Held)) == S_OK && Held,
				"SDK Action MSAA discovery");
			VARIANT Self{};
			Self.vt = VT_I4;
			Self.lVal = CHILDID_SELF;
			const auto ReadName = [&](std::wstring_view Expected)
			{
				BSTR Name = nullptr;
				const auto Code = Held->get_accName(Self, &Name);
				const bool Equal = Code == S_OK && Name && std::wstring_view(Name, SysStringLen(Name)) == Expected;
				SysFreeString(Name);
				Require(Equal, "SDK held Action Name");
			};
			Action.Caption = L"SDK Bravo";
			ReadName(L"SDK Bravo");
			if (Mode.GetCreationMode() == TCreationMode::Runtime)
			{
				auto Edit = Action.StaticClass().PrepareEdit(Action, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"SDK Cedar") } });
				Edit.Apply();
				Require(Edit.WasPublished(), "SDK prepared Action publish");
			}
			else
			{
				bool Refused = false;
				try
				{
					auto Edit = Action.StaticClass().PrepareEdit(Action, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"SDK Cedar") } });
				}
				catch (const std::logic_error&)
				{
					Refused = true;
				}
				Require(Refused && Action.GetCaption() == L"SDK Bravo", "SDK Design edit precondition");
				Action.Caption = L"SDK Cedar";
			}
			ReadName(L"SDK Cedar");
			Action.SetShortcut(TShortcut{ 'B', true });
			Action.Checked = true;
			Action.Enabled = false;
			VARIANT State{};
			Require(Held->get_accState(Self, &State) == S_OK && State.vt == VT_I4 && (State.lVal & STATE_SYSTEM_UNAVAILABLE),
				"SDK installed disabled Action");
			VariantClear(&State);
			Action.Enabled = true;
			wchar_t Text[64]{};
			const auto ButtonLength = GetWindowTextW(Window, Text, 64);
			Require(ButtonLength == 9 && std::wstring_view(Text) == L"SDK Cedar", "SDK synchronous Button caption");
			Text[0] = 0;
			const auto ToolbarLength = SendMessageW(Toolbar, TB_GETBUTTONTEXTW, Id, reinterpret_cast<LPARAM>(Text));
			Require(ToolbarLength == 9 && std::wstring_view(Text) == L"SDK Cedar", "SDK synchronous Toolbar caption");
			const auto ToolbarState = SendMessageW(Toolbar, TB_GETSTATE, Id, 0);
			Require(ToolbarState != -1 && (ToolbarState & TBSTATE_CHECKED), "SDK synchronous Toolbar Checked");
			Text[0] = 0;
			const auto StatusLength = SendMessageW(StatusWindow, SB_GETTEXTW, 0, reinterpret_cast<LPARAM>(Text));
			Require(LOWORD(StatusLength) == 13 && std::wstring_view(Text) == L"SDK unrelated", "SDK unrelated StatusBar");
			if (Mode.GetCreationMode() == TCreationMode::Runtime)
			{
				Require(GetMenuStringW(GetMenu(Form->GetHandle()), 0, Text, 64, MF_BYPOSITION) > 0 && std::wstring_view(Text) == L"SDK Cedar\tCtrl+B",
					"SDK installed menu caption and shortcut");
			}
			Require(
				Button.GetHandle() == Window && Bar.GetHandle() == Toolbar && Status.GetHandle() == StatusWindow && Item.GetNativeCommandId() == Id,
				"SDK Action native identity");
			Require(Updates == BaselineUpdates && !Executions, "SDK setter invoked application callbacks");
			Require(!App.GetLastException() && !App.GetLastDeferredFailure(), "SDK Action failure state");

			std::printf(
				"SDK_ACTION_PROJECTION mode=%u direct=1 prepared=%u refused=%u held_name=1 native_identity=1 checked=1 menu=%u status_isolated=1 setter_onupdate=0%c",
				static_cast<unsigned>(Mode.GetCreationMode()), Mode.GetCreationMode() == TCreationMode::Runtime ? 1u : 0u,
				Mode.GetCreationMode() == TCreationMode::Design ? 1u : 0u, Mode.GetCreationMode() == TCreationMode::Runtime ? 1u : 0u, 10);
			Form.reset();
		}
	}

}

int main()
{
	try
	{
		static_assert(std::is_base_of_v<TAccessiblePeer, TWinControlAccessiblePeer>);
		TUiContext Ui;
		TApplication App(Ui);
		const TDesktopBoundary Desktop("sdk-source-lifetime");

		const auto Components = DclForm_CustomMeterOracle::MakeComponentSet();
		TComponentRef<DclExample::TMeter> Weak;
		std::unique_ptr<TAccessibilityEventClient> Client;
		ComPtr<IAccessible> Accessible;
		{
			const auto Adapter = DclForm_CustomMeterOracle::MakeAdapter<TSdkMeterForm>();
			TCompiledFormLoadOptions Options;
			Options.RuntimeAdapter = &Adapter;

			auto Loaded = DclForm_CustomMeterOracle::Load(Ui, Options);

			auto& Root = static_cast<TSdkMeterForm&>(Loaded.GetRoot());
			auto& Meter = *Root.FormFields.Field_Meter.Get();
			Weak = TComponentRef<DclExample::TMeter>(Meter);
			Require(Meter.GetLevel() == 65 && !Root.Changes && !Root.GetVisible() && !Root.HandleAllocated(), "SDK initial form state");

			Root.Realize();
			Require(!IsWindowVisible(Root.GetHandle()) && Meter.HandleAllocated(), "SDK hidden native realization");

			const auto DiscoveryWindow = Meter.GetHandle();
			const auto ExceptionBefore = App.GetLastException();
			const auto DeferredBefore = App.GetLastDeferredFailure();
			const auto DiscoveryCode = AccessibleObjectFromWindow(DiscoveryWindow, static_cast<DWORD>(OBJID_CLIENT), IID_PPV_ARGS(&Accessible));
			const auto ExceptionAfter = App.GetLastException();
			const auto DeferredAfter = App.GetLastDeferredFailure();
			DWORD DiscoveryPid = 0;
			GetWindowThreadProcessId(DiscoveryWindow, &DiscoveryPid);
			wchar_t DiscoveryClass[256]{};
			const auto ClassLength = GetClassNameW(DiscoveryWindow, DiscoveryClass, 256);
			std::printf(
				"SDK_MSAA_DISCOVERY hr=%08lx interface=%p target=%p pid=%lu class=[%ls] class_length=%d valid=%d visible=%d app_token_same=%d deferred_token_same=%d deferred_before=%d deferred_after=%d source_before=%d source_after=%d%c",
				static_cast<unsigned long>(DiscoveryCode), static_cast<void*>(Accessible.Get()), DiscoveryWindow, DiscoveryPid, DiscoveryClass,
				ClassLength, IsWindow(DiscoveryWindow) != FALSE, IsWindowVisible(DiscoveryWindow) != FALSE, ExceptionBefore == ExceptionAfter,
				(!DeferredBefore && !DeferredAfter) || (DeferredBefore && DeferredAfter && DeferredBefore->Exception == DeferredAfter->Exception),
				DeferredBefore.has_value(), DeferredAfter.has_value(), DeferredBefore ? static_cast<int>(DeferredBefore->Source) : -1,
				DeferredAfter ? static_cast<int>(DeferredAfter->Source) : -1, 10);
			ReportSdkException("before", "application", ExceptionBefore);
			ReportSdkException("after", "application", ExceptionAfter);
			ReportSdkException("before", "deferred", DeferredBefore ? DeferredBefore->Exception : std::exception_ptr{});
			ReportSdkException("after", "deferred", DeferredAfter ? DeferredAfter->Exception : std::exception_ptr{});
			std::fflush(stdout);
			Require(DiscoveryCode == S_OK && Accessible, "SDK MSAA discovery");

			VARIANT Self{};
			Self.vt = VT_I4;
			Self.lVal = CHILDID_SELF;
			VARIANT Role{};
			Require(Accessible->get_accRole(Self, &Role) == S_OK && Role.vt == VT_I4 && Role.lVal == ROLE_SYSTEM_PROGRESSBAR, "SDK Meter role");
			VariantClear(&Role);
			const std::array<PROPERTYID, 8> Properties{ UIA_ValueValuePropertyId, UIA_ValueIsReadOnlyPropertyId, UIA_RangeValueValuePropertyId,
				UIA_RangeValueMinimumPropertyId, UIA_RangeValueMaximumPropertyId, UIA_RangeValueSmallChangePropertyId,
				UIA_RangeValueLargeChangePropertyId, UIA_RangeValueIsReadOnlyPropertyId };

			Client = std::make_unique<TAccessibilityEventClient>(
				Meter.GetHandle(), false, nullptr, std::span<const EVENTID>{}, Properties, TAccessibilityEventClient::TFocusPolicy::Preserve);

			Require(Client->Code == S_OK && !Client->RootRuntime.empty(), "SDK MTA readiness");
			const TDesktopBoundary GetterDesktop("sdk-focusable-getter");
			Client->ReadFocusability();
			std::printf("SDK_HIDDEN_FOCUSABILITY focusable_hr=%08lx focusable=%d public_current_getter=1%c", static_cast<unsigned long>(Client->Code),
				Client->KeyboardFocusable != FALSE, 10);
			Require(Client->Code == S_OK && Client->KeyboardFocusable == FALSE, "SDK hidden focusable state");
			Require(GetterDesktop.Unchanged(), "SDK focusable getter changed local state or owned foreground");

			Client->ReadRange();
			Require(Client->Code == S_OK && Client->RangeValue == 65 && Client->RangeMinimum == 0 && Client->RangeMaximum == 100 &&
					Client->RangeReadOnly && std::isnan(Client->RangeSmallChange) && std::isnan(Client->RangeLargeChange),
				"SDK RangeValue methods");
			Client->ReadValue();
			Require(Client->Code == S_OK && Client->ValueText == L"65" && Client->ValueReadOnly, "SDK Value methods");
			Client->SetRange(66);
			Require(Client->Code == UIA_E_INVALIDOPERATION && !Root.Changes && Meter.GetLevel() == 65, "SDK readonly range refusal");
			std::vector<TAccessibleClientExpectedEvent> Expected;
			const auto Await = [&]
			{
				Expected.push_back({ UIA_ValueValuePropertyId, Client->RootRuntime });
				Expected.push_back({ UIA_RangeValueValuePropertyId, Client->RootRuntime });

				Client->Wait(
					[&](const auto& Events)
					{
						return AccessibleClientSequenceMatches(
							Events, UIA_AutomationPropertyChangedEventId, Expected, false, TAccessibleClientEvent::TKind::Property);
					});
			};

			Client->InvokeRoot();
			Require(Client->Code == S_OK, "SDK Invoke admission");
			Await();
			Require(Meter.GetLevel() == 66 && Root.Changes == 1 && Root.Last == 66, "SDK real Increment reducer");

			Meter.SetLevel(70);
			Await();
			Require(Root.Changes == 2 && Root.Last == 70, "SDK direct Level event");

			auto Edit = Meter.StaticClass().PrepareEdit(Meter, std::array{ TPropertyAssignment{ "Level", std::int64_t{ 75 } } });
			Edit.Apply();
			Await();
			Require(Root.Changes == 3 && Root.Last == 75, "SDK prepared Level event");
			Meter.SetLevel(75);
			Client->ReadRange();
			Require(Client->Code == S_OK && Client->RangeValue == 75 && Root.Changes == 3, "SDK equal value quiet");
			Require(AccessibleClientSequenceMatches(
						Client->Events(), UIA_AutomationPropertyChangedEventId, Expected, true, TAccessibleClientEvent::TKind::Property),
				"SDK event streams");

			const auto Capture = CaptureForm(Loaded, { {}, Components });
			const auto Text = WriteForm(Capture.GetDocument(), Components->GetCatalog());
			TFormLoadOptions DesignOptions;
			DesignOptions.Components = Components;
			DesignOptions.Mode = TConstructionMode::Design();

			auto Design = LoadForm(Ui, Text, DesignOptions);

			auto* DesignMeter = Design.GetReference<DclExample::TMeter>("00000000000000000000000000000002").Get();
			Require(DesignMeter && DesignMeter->GetLevel() == 75 && !Design.GetRoot().HandleAllocated() && !DesignMeter->HandleAllocated() &&
					DesignMeter->GetOnLevelChange().GetBindingKind() == TEventBindingKind::Empty,
				"SDK typed capture and inert Design reload");
		}

		Require(!Weak, "SDK client retained component");
		Client->ReadRange();
		Require(Client->Code == UIA_E_ELEMENTNOTAVAILABLE, "SDK held range survived owner");
		Client->ReadValue();
		Require(Client->Code == UIA_E_ELEMENTNOTAVAILABLE, "SDK held value survived owner");
		Client->InvokeRoot();
		Require(Client->Code == UIA_E_ELEMENTNOTAVAILABLE, "SDK held Invoke survived owner");
		VARIANT Self{};
		Self.vt = VT_I4;
		Self.lVal = CHILDID_SELF;
		BSTR Name = nullptr;
		Require(Accessible->get_accName(Self, &Name) == CO_E_OBJNOTCONNECTED && !Name, "SDK held MSAA survived owner");

		Client->Close();
		Require(!App.GetLastException(), "SDK teardown state");
		SdkActionProjection(Ui, App);
		for (const auto* Module : { L"dcl_runtime.dll", L"dcl_runtime_test.dll", L"dcl_meter_package.dll" })
			Require(!GetModuleHandleW(Module), "SDK static application imported DCL DLL");

		std::puts(
			"SDK_ACCESSIBILITY_METER range_methods=6 readonly_value=1 root_invoke=1 events=typed capture=preserved design=inert held_stale=1 static_link=1 visible=0 foreground_taken=0");
		return 0;
	}
	catch (const std::exception& E)
	{
		std::fprintf(stderr, "SDK accessibility: %s\n", E.what());
		return 1;
	}
}
