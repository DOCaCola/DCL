#include "../src/forms/form_candidate.hpp"
#include "test_support.hpp"
#include "private_desktop.hpp"
#include <dcl/windows_trend_graph.hpp>
#include <dcl/windows_tree.hpp>
#include <commctrl.h>
#include "designer_grid_fixture.hpp"
#include "native_callback.hpp"
#include "window_image_diagnostics.hpp"
#include "../src/platform/windows/callback_failure.hpp"
#include "../src/platform/windows/layout_test_access.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"
#include "../src/platform/windows/native_font.hpp"
#include "../src/platform/windows/native_paint.hpp"
#include <dcl/windows_design.hpp>
#include <dcl/form_files.hpp>
#include <dcl_example/meter.hpp>
#include <dcl_example/provider.hpp>
#include "custom_graph_components.hpp"
#include "CustomMeterOracle.hpp"
#include "ExternallyGeneratedMeter.hpp"
#include <array>
#include <algorithm>

namespace DclTests::CustomControls
{
	using namespace Dcl;

	namespace
	{
		constexpr auto MeterId = "00000000000000000000000000000002";

		class TOracleForm final : public TForm
		{
		public:
			explicit TOracleForm(TConstructionKey Key)
				: TForm(Key)
			{
			}

			DclForm_CustomMeterOracle::Fields FormFields;
			unsigned Changes = 0;

			void Handle_LevelChanged(TComponent& Sender)
			{
				CHECK(dynamic_cast<DclExample::TMeter*>(&Sender));
				++Changes;
			}
		};

		class TRuntimeOnly final : public TCustomControl
		{
		public:
			inline static unsigned Bodies = 0;

			explicit TRuntimeOnly(TConstructionKey Key)
				: TCustomControl(Key, TConstructionModes::RuntimeOnly)
			{
				++Bodies;
			}
		};

		struct TNativeReceipt
		{
			UINT Message = 0;
			unsigned Before = 0, After = 0, Count = 0;
			bool Overflow = false;
			std::array<UINT, 64> Seen{};
		};

		class THookProbe final : public TCustomControl
		{
		public:
			explicit THookProbe(TConstructionKey Key)
				: TCustomControl(Key)
			{
				SetTabStop(true);
			}

			mutable unsigned Theme = 0, Background = 0, Dialog = 0, Cursors = 0;
			unsigned Paints = 0, Inputs = 0, NativeInputs = 0, Platform = 0, Cancels = 0, Releases = 0, Resizes = 0, ChildDpi = 0;
			TNativeReceipt* Recording = nullptr;
			bool FailPaint = false, FailResize = false, FailInput = false, EraseInPaint = false;
			COLORREF Color = RGB(29, 119, 61);
			HFONT PaintedFont = nullptr;
			TCustomInput LastInput{ TCustomInputKind::Cancel };
			unsigned Presentations = 0;
			std::function<void(const TPresentationChange&)> OnPresentation;

		protected:
			void Paint(HDC Dc, const RECT& R) override
			{
				++Paints;
				PaintedFont = static_cast<HFONT>(GetCurrentObject(Dc, OBJ_FONT));
				if (FailPaint)
					throw std::runtime_error("custom paint failure");
				if (EraseInPaint)
				{
					GetOwner()->Erase(*this);
					return;
				}
				const auto Brush = CreateSolidBrush(Color);
				CHECK(Brush);
				CHECK(FillRect(Dc, &R, Brush));
				CHECK(DeleteObject(Brush));
				CHECK(SetMapMode(Dc, MM_ANISOTROPIC) != 0);
			}

			bool Input(const TCustomInput& Value) override
			{
				++Inputs;
				LastInput = Value;
				if (FailInput)
					throw std::runtime_error("custom input failure");
				return false;
			}

			void PresentationChanged(const TPresentationChange& Change) override
			{
				++Presentations;
				if (OnPresentation)
					OnPresentation(Change);
			}

			bool NativeMessage(UINT M, WPARAM, LPARAM, LRESULT& R) override
			{
				if (Recording)
				{
					if (Recording->Count < Recording->Seen.size())
						Recording->Seen[Recording->Count++] = M;
					else
						Recording->Overflow = true;
				}
				if ((M >= WM_KEYFIRST && M <= WM_KEYLAST) || (M >= WM_MOUSEFIRST && M <= WM_MOUSELAST) || M == WM_CONTEXTMENU || M == WM_COMMAND ||
					M == WM_NOTIFY || M == WM_HSCROLL || M == WM_VSCROLL || M == WM_SETFOCUS || M == WM_KILLFOCUS)
					++NativeInputs;
				if (M == WM_SETFONT || M == WM_DPICHANGED || M == WM_THEMECHANGED || M == WM_APP + 72)
					++Platform;
				if (M == WM_DPICHANGED_AFTERPARENT)
					++ChildDpi;
				R = 0;
				return false;
			}

			std::optional<TThemeElement> GetThemeElement() const override
			{
				++Theme;
				return {};
			}

			std::optional<TContentColorDefaults> GetContentColorDefaults() const override
			{
				++Background;
				return {};
			}

			UINT GetDialogCode() const override
			{
				++Dialog;
				return DLGC_WANTARROWS;
			}

			HCURSOR GetClientCursor() const override
			{
				++Cursors;
				return nullptr;
			}

			void CancelInteraction() override
			{
				++Cancels;
			}

			void ReleaseInteraction() override
			{
				++Releases;
			}

			void Resize(Dcl::TPixelSize) override
			{
				++Resizes;
				if (FailResize)
					throw std::runtime_error("custom resize failure");
			}
		};

		class TConstructedPanel final : public TPanel
		{
		public:
			explicit TConstructedPanel(TConstructionKey Key)
				: TPanel(Key)
			{
				SetBevelOuter(TPanelBevel::Raised);
				SetCaption(L"Constructor caption");
				SetAccessibleName(TExplicitAccessibleText{ L"Constructor name" });
				CHECK(!TComponentRef<TPanel>(*this));
			}
		};

		class TNestedAppearancePanel final : public TPanel
		{
		public:
			explicit TNestedAppearancePanel(TConstructionKey Key)
				: TPanel(Key)
				, DetailPanel(Create<TPanel>())
				, Graph(Create<TTrendGraph>())
				, Tree(Create<TTreeView>())
			{
				DetailPanel.Parent = this;
				Graph.Parent = &DetailPanel;
				Tree.Parent = &DetailPanel;
				Graph.SetFont(TExplicitFont{ L"Segoe UI", 8 * 64, FW_NORMAL });
				DetailPanel.SetBackgroundColor(TRgbColor{ 12, 34, 56 });
				Tree.SetBackgroundColor(TParentColor{});
				CHECK(!Graph.HandleAllocated() && !Tree.HandleAllocated());
			}

			TPanel& DetailPanel;
			TTrendGraph& Graph;
			TTreeView& Tree;
		};

		void NestedConstructionAppearance()
		{
			OnPrivateDesktop(
				[]
				{
					TUiContext Ui;
					TApplication App(Ui);
					auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
					auto& Panel = Form->Create<TNestedAppearancePanel>();
					Panel.Parent = Form.get();
					Form->Show(SW_SHOWNOACTIVATE);
					CHECK(IsWindowVisible(Panel.Graph.GetHandle()));
					const auto CheckFont = [&](int Points, int Weight)
					{
						LOGFONTW Font{};
						const auto Handle = reinterpret_cast<HFONT>(NativeSendMessage(Panel.Graph.GetHandle(), WM_GETFONT, 0, 0));
						CHECK(Handle && GetObjectW(Handle, sizeof(Font), &Font) == sizeof(Font));
						CHECK(std::wstring_view(Font.lfFaceName) == L"Segoe UI" && Font.lfWeight == Weight);
						CHECK(Font.lfHeight == -MulDiv(Points, GetDpiForWindow(Panel.Graph.GetHandle()), 72));
					};
					CheckFont(8, FW_NORMAL);
					CHECK(NativeSendMessage(Panel.Tree.GetHandle(), TVM_GETBKCOLOR, 0, 0) == RGB(12, 34, 56));
					Panel.Graph.SetFont(TExplicitFont{ L"Segoe UI", 11 * 64, FW_BOLD });
					CheckFont(11, FW_BOLD);
					CHECK(!App.GetLastException());
					return 0;
				});
		}

		void Construction()
		{
			NestedConstructionAppearance();
			for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
			{
				TUiContext Ui;
				TConstructionContext Context(Ui, Mode);
				auto Panel = MakeComponent<TConstructedPanel>(Context);
				CHECK(Panel->GetAccessibleName() == TAccessibleText{ TExplicitAccessibleText{ L"Constructor name" } });
				CHECK(Panel->GetBevelOuter() == TPanelBevel::Raised && Panel->GetCaption() == L"Constructor caption");
				auto Base = MakeComponent<TCustomControl>(Context);
				auto Meter = MakeComponent<DclExample::TMeter>(Context);
				CHECK(Base->GetMode() == Mode.GetCreationMode() && Meter->GetMode() == Mode.GetCreationMode());
				CHECK(!Base->HandleAllocated() && !Meter->HandleAllocated());
				CHECK(!Base->StaticClass().CanConstruct() && Base->StaticClass().GetDeclaredProperties().empty());
				const auto Before = TRuntimeOnly::Bodies;
				if (Mode.GetCreationMode() == TCreationMode::Design)
				{
					CHECK(Throws<std::invalid_argument>(
						[&]
						{
							MakeComponent<TRuntimeOnly>(Context);
						}));
					CHECK(TRuntimeOnly::Bodies == Before);
				}
				else
				{
					auto Restricted = MakeComponent<TRuntimeOnly>(Context);
					CHECK(TRuntimeOnly::Bodies == Before + 1);
				}
				CHECK(Meter->GetLevel() == 40 && Meter->GetEmphasized() == false &&
					std::get<Dcl::TChildGeometry>(Meter->GetGeometry()).Width == 180 && !Meter->GetNativeBounds());
				const auto& Type = DclExample::TMeter::StaticClass();
				CHECK(Type.FindProperty("Caption") && Type.FindProperty("Align") && Type.FindProperty("Level"));
				CHECK(Type.FindEvent("OnLevelChange") && Type.GetLayoutCapabilities() == GetCustomControlLayoutMetadata().Capabilities);
				CHECK(Throws<std::out_of_range>(
					[&]
					{
						Type.PreparePersistentValues(std::array{ TPropertyAssignment{ "Level", std::int64_t{ 101 } } });
					}));
				CHECK(Meter->GetLevel() == 40);
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Type.PreparePersistentValues(std::array{ TPropertyAssignment{ "Unpublished", false } });
					}));
				if (Mode.GetCreationMode() == TCreationMode::Runtime)
				{
					unsigned Events = 0;
					Meter->GetOnLevelChange().BindRuntime(*Meter,
						[&](TComponent& Sender)
						{
							++Events;
							CHECK(&Sender == Meter.get() && Meter->GetLevel() == 65);
						});
					auto Level = Type.PrepareEdit(*Meter, std::array{ TPropertyAssignment{ "Level", std::int64_t{ 65 } } });
					Meter->SetEmphasized(true);
					CHECK(Level.IsCurrent() && Meter->GetLevel() == 40 && Events == 0);
					Level.Apply();
					CHECK(Level.WasPublished() && Meter->GetLevel() == 65 && Meter->GetEmphasized() && Events == 1);
					auto Emphasis = Type.PrepareEdit(*Meter, std::array{ TPropertyAssignment{ "Emphasized", false } });
					Emphasis.Apply();
					CHECK(Emphasis.WasPublished() && !Meter->GetEmphasized() && Events == 1);
					auto Noop = Type.PrepareEdit(*Meter, std::array{ TPropertyAssignment{ "Level", std::int64_t{ 65 } } });
					Noop.Apply();
					CHECK(!Noop.WasPublished() && Events == 1);
					auto Stale = Type.PrepareEdit(*Meter, std::array{ TPropertyAssignment{ "Level", std::int64_t{ 75 } } });
					Meter->GetOnLevelChange().Clear();
					Meter->SetLevel(55);
					CHECK(!Stale.IsCurrent() &&
						Throws<std::logic_error>(
							[&]
							{
								Stale.Apply();
							}) &&
						!Stale.WasPublished() && Meter->GetLevel() == 55);

					const std::array Patch{ TPropertyAssignment{ "Level", std::int64_t{ 80 } } };
					{
						auto Write = Type.PrepareEdit(*Meter, Patch);
						Write.Apply();

						CHECK(Meter->GetLevel() == 80);
					}

					unsigned FailuresObserved = 0;
					Meter->GetOnLevelChange().BindRuntime(*Meter,
						[&](TComponent&)
						{
							++FailuresObserved;
							throw std::runtime_error("meter prepared callback");
						});
					auto Callback = Type.PrepareEdit(*Meter, std::array{ TPropertyAssignment{ "Level", std::int64_t{ 85 } } });
					CHECK(Throws<std::runtime_error>(
							  [&]
							  {
								  Callback.Apply();
							  }) &&
						Callback.WasPublished() && Meter->GetLevel() == 85 && FailuresObserved == 1 &&
						Throws<std::logic_error>(
							[&]
							{
								Callback.Apply();
							}));
					Meter->GetOnLevelChange().BindRuntime(*Meter,
						[&](TComponent&)
						{
							Meter.reset();
						});
					auto Dispose = Type.PrepareEdit(*Meter, std::array{ TPropertyAssignment{ "Level", std::int64_t{ 90 } } });
					Dispose.Apply();
					CHECK(!Meter && Dispose.WasPublished());
				}
			}
		}

		void Hooks()
		{
			for (unsigned Kind = 0; Kind < 3; ++Kind)
			{
				const auto Mode = Kind ? TConstructionMode::Design() : TConstructionMode::Runtime();
				TUiContext Ui;
				TApplication App(Ui);
				TNativeCallbackScope Callbacks;
				Callbacks.Enter(App);
				auto Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
				Root->Visible = false;
				Root->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 400, 220 } });
				auto& Probe = Root->Create<THookProbe>();
				Probe.Parent = Root.get();
				Probe.SetGeometry(Dcl::TChildGeometry{ { 8, 8 }, 180, 64 });
				TComponentPtr<TForm> Host;
				TDesignSurface* Surface = nullptr;
				if (Kind == 2)
				{
					Host = MakeComponent<TForm>(TConstructionContext(Ui));
					Host->Visible = false;
					Surface = &Host->Create<TDesignSurface>();
					Surface->Parent = Host.get();
					Surface->SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 700, 450 });
					Host->Realize();
					Surface->Attach(*Root);
					Surface->RefreshView();
				}
				else
					Root->Realize();
				CHECK(!IsWindowVisible(Probe.GetHandle()));
				CHECK((GetWindowLongPtrW(Probe.GetHandle(), GWL_STYLE) & WS_TABSTOP) ==
					(Mode.GetCreationMode() == TCreationMode::Runtime ? WS_TABSTOP : 0));
				Probe.Inputs = Probe.NativeInputs = Probe.Dialog = Probe.Cursors = 0;
				const auto Window = Probe.GetHandle();
				for (const auto M : { WM_LBUTTONDOWN, WM_LBUTTONUP, WM_MOUSEMOVE, WM_KEYDOWN, WM_KEYUP, WM_CHAR, WM_MOUSEWHEEL, WM_CONTEXTMENU,
						 WM_COMMAND, WM_NOTIFY, WM_HSCROLL, WM_VSCROLL, WM_SETFOCUS, WM_KILLFOCUS })
				{
					NMHDR Notify{ Window, 0, 0 };
					NativeSendMessage(Window, M, M == WM_KEYDOWN ? VK_SPACE : 0, M == WM_NOTIFY ? reinterpret_cast<LPARAM>(&Notify) : 0);
				}
				NativeSendMessage(Window, WM_GETDLGCODE, 0, 0);
				NativeSendMessage(Window, WM_SETCURSOR, reinterpret_cast<WPARAM>(Window), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
				if (Mode.GetCreationMode() == TCreationMode::Design)
					CHECK(Probe.Inputs == 0 && Probe.NativeInputs == 0 && Probe.Dialog == 0 && Probe.Cursors == 0);
				else
					CHECK(Probe.Inputs > 0 && Probe.NativeInputs > 0 && Probe.Dialog == 1 && Probe.Cursors == 1);
				CHECK(PostMessageW(Window, WM_KEYDOWN, VK_SPACE, 0));
				MSG Message{};
				CHECK(PeekMessageW(&Message, Window, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE));
				DispatchMessageW(&Message);
				if (Mode.GetCreationMode() == TCreationMode::Design)
					CHECK(Probe.Inputs == 0 && Probe.NativeInputs == 0);
				const auto Platform = Probe.Platform;
				std::array<TNativeReceipt, 3> Receipts{};
				const auto SendPlatform = [&](unsigned Index, UINT Message, WPARAM W, LPARAM L)
				{
					auto& Receipt = Receipts[Index];
					Receipt.Message = Message;
					Receipt.Before = Probe.Platform;
					Probe.Recording = &Receipt;
					NativeSendMessage(Window, Message, W, L);
					Probe.Recording = nullptr;
					Receipt.After = Probe.Platform;
				};
				SendPlatform(0, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), FALSE);
				SendPlatform(1, WM_THEMECHANGED, 0, 0);
				SendPlatform(2, WM_APP + 72, 0, 0);
				for (const auto& Receipt : Receipts)
				{
					std::printf("7R_NATIVE_RECEIPT kind=%u message=%04x before=%u after=%u count=%u overflow=%d seen=", Kind, Receipt.Message,
						Receipt.Before, Receipt.After, Receipt.Count, Receipt.Overflow);
					for (unsigned I = 0; I < Receipt.Count; ++I)
						std::printf("%04x,", Receipt.Seen[I]);
					std::fputc(10, stdout);
				}
				for (const auto& Receipt : Receipts)
				{
					CHECK(Receipt.After == Receipt.Before + 1 && Receipt.Count == 1 && !Receipt.Overflow);
					CHECK(Receipt.Seen[0] == Receipt.Message);
				}
				CHECK(Probe.Platform == Platform + 3);
				if (Kind != 1)
				{
					auto& PhysicalRoot = Host ? *Host : *Root;
					const auto Canonical = Probe.GetGeometry(), RootGeometry = Root->GetGeometry();
					const auto ExpectedGeneration = Detail::TFormTestAccess::PresentationGeneration(PhysicalRoot) + 1;
					Probe.OnPresentation = [&](const TPresentationChange& Change)
					{
						CHECK(Change.Flags == TPresentationChangeFlags::Dpi && Change.Dpi == Probe.GetWindowDpi().value());
						CHECK(Change.Generation == ExpectedGeneration && !Probe.GetLayoutPending());
						CHECK(Probe.GetGeometry() == Canonical && Root->GetGeometry() == RootGeometry);
					};
					Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(PhysicalRoot);
					CHECK(Probe.Presentations == 0);
					MSG Completion{};
					const auto Id = Detail::TFormTestAccess::DpiCompletionMessageId();
					CHECK(PeekMessageW(&Completion, PhysicalRoot.GetHandle(), Id, Id, PM_REMOVE));
					DispatchMessageW(&Completion);
					CHECK(Probe.Presentations == 1 && !App.GetLastException() && !App.GetLastDeferredFailure());
					Probe.OnPresentation = {};
				}
				if (Mode.GetCreationMode() == TCreationMode::Runtime)
				{
					NativeSendMessage(Window, WM_MOUSEMOVE, 0, MAKELPARAM(-12, -7));
					CHECK((Probe.LastInput.ClientPosition == TPixelPoint{ -12, -7 }));
					POINT Wheel{ -12, -7 };
					CHECK(ClientToScreen(Window, &Wheel));
					NativeSendMessage(Window, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), MAKELPARAM(Wheel.x, Wheel.y));
					CHECK(Probe.LastInput.Kind == TCustomInputKind::Wheel && Probe.LastInput.WheelDelta == WHEEL_DELTA);
					CHECK((Probe.LastInput.ClientPosition == TPixelPoint{ -12, -7 }));
				}
				const auto Cancels = Probe.Cancels;
				NativeSendMessage(Window, WM_CANCELMODE, 0, 0);
				NativeSendMessage(Window, WM_CAPTURECHANGED, 0, 0);
				CHECK(Probe.Cancels == Cancels + 2);
				if (Mode.GetCreationMode() == TCreationMode::Design)
					CHECK(Probe.Inputs == 0);
				const auto Resizes = Probe.Resizes;
				Probe.SetGeometry(Dcl::TChildGeometry{ { 8, 8 }, 200, 70 });
				CHECK(Mode.GetCreationMode() == TCreationMode::Runtime ? Probe.Resizes > Resizes : Probe.Resizes == 0);
				TImageBitmap Memory(200, 70);
				const auto Map = GetMapMode(Memory.Dc);
				const auto Paints = Probe.Paints;
				NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Memory.Dc), PRF_CLIENT);
				CHECK(Probe.Paints == Paints + 1 && Probe.Theme > 0 && Probe.Background > 0);
				CHECK(GetMapMode(Memory.Dc) == Map && GetPixel(Memory.Dc, 10, 10) == Probe.Color);
				Probe.Color = RGB(128, 39, 147);
				NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Memory.Dc), PRF_CLIENT);
				CHECK(GetPixel(Memory.Dc, 10, 10) == Probe.Color && GetMapMode(Memory.Dc) == Map);
				const auto Releases = Probe.Releases;
				if (Surface)
					Surface->Detach();
				else
					Root->ReleaseHandle();
				CHECK(Probe.Releases == Releases + 1 && !Probe.HandleAllocated() && !App.GetLastException());
			}
		}

		void PresentationRetirement()
		{
			for (const bool Fail : { false, true })
			{
				TUiContext Ui;
				TApplication App(Ui);
				TNativeCallbackScope Callbacks(Fail ? "custom presentation failure" : "");
				Callbacks.Enter(App);
				auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
				Root->Visible = false;
				Root->SetGeometry(TFormGeometry{ { 0, 0 }, { 400, 220 } });
				auto& First = Root->Create<THookProbe>();
				First.Parent = Root.get();
				auto& Later = Root->Create<THookProbe>();
				Later.Parent = Root.get();
				const TComponentRef<THookProbe> LaterRef(Later);
				Root->Realize();
				const auto Canonical = Root->GetGeometry();
				First.OnPresentation = [&](const TPresentationChange&)
				{
					if (Fail)
						throw std::runtime_error("custom presentation failure");
					Root->Erase(Later);
				};
				Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(*Root);
				MSG Completion{};
				const auto Id = Detail::TFormTestAccess::DpiCompletionMessageId();
				CHECK(PeekMessageW(&Completion, Root->GetHandle(), Id, Id, PM_REMOVE));
				DispatchMessageW(&Completion);
				CHECK(First.Presentations == 1 && Root->GetGeometry() == Canonical);
				if (Fail)
				{
					CHECK(App.GetLastException() != nullptr && !App.GetLastDeferredFailure());
					if (const auto Error = App.GetLastException())
						try
						{
							std::rethrow_exception(Error);
						}
						catch (const std::runtime_error& E)
						{
							CHECK(std::string_view(E.what()) == "custom presentation failure");
						}
					CHECK(LaterRef && Later.Presentations == 0);
				}
				else
					CHECK(!LaterRef && !App.GetLastException() && !App.GetLastDeferredFailure());
			}
		}

		void PaintFailure()
		{
			for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
			{
				TUiContext Ui;
				TApplication App(Ui);
				TNativeCallbackScope Callbacks;
				Callbacks.Enter(App);
				auto Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
				Root->Visible = false;
				auto& Probe = Root->Create<THookProbe>();
				Probe.Parent = Root.get();
				Probe.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 120, 60 });
				Root->Realize();
				TImageBitmap Memory(120, 60);
				const auto Map = GetMapMode(Memory.Dc);
				const auto Window = Probe.GetHandle();
				Probe.FailPaint = true;
				{
					Detail::TCallbackFailureScope Caller(Detail::TProjectionContext::Throwing);
					CHECK(Throws<std::runtime_error>(
						[&]
						{
							Detail::CallbackSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Memory.Dc), PRF_CLIENT);
						}));
				}
				CHECK(GetMapMode(Memory.Dc) == Map && GetPixel(Memory.Dc, 10, 10) == GetSysColor(COLOR_BTNFACE));
				CHECK(!App.GetLastException() && Probe.HandleAllocated());
				Probe.FailPaint = false;
				for (const auto Message : { WM_SIZE, WM_KEYDOWN })
				{
					Probe.FailResize = Message == WM_SIZE;
					Probe.FailInput = Message == WM_KEYDOWN;
					Detail::TApplicationFailureScope ApplicationOrigin;
					Detail::TCallbackFailureScope Caller(Detail::TProjectionContext::Throwing);
					std::exception_ptr Failure;
					try
					{
						if (Message == WM_SIZE)
							Probe.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 121, 61 });
						else
							Detail::CallbackSendMessage(Window, Message, 'A', 0);
					}
					catch (const std::runtime_error& E)
					{
						Failure = std::current_exception();
						CHECK(std::string_view(E.what()) == (Message == WM_SIZE ? "custom resize failure" : "custom input failure"));
					}
					const bool Invoked = Mode.GetCreationMode() == TCreationMode::Runtime;
					CHECK(static_cast<bool>(Failure) == Invoked);
					const auto Origin = Detail::TApplicationFailureScope::CurrentError();
					CHECK(static_cast<bool>(Origin) == Invoked);
					if (Origin)
						try
						{
							std::rethrow_exception(Origin);
						}
						catch (const std::runtime_error& E)
						{
							CHECK(std::string_view(E.what()) == (Message == WM_SIZE ? "custom resize failure" : "custom input failure"));
						}
					CHECK(!App.GetLastException() && !App.GetLastDeferredFailure() && Probe.HandleAllocated());
					Detail::TCallbackFailureScope::Check();
					Probe.FailResize = false;
					Probe.FailInput = false;
				}
				Probe.FailPaint = false;
				Probe.EraseInPaint = true;
				TComponentRef<THookProbe> Weak(Probe);
				NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Memory.Dc), PRF_CLIENT);
				CHECK(!Weak && !IsWindow(Window) && GetMapMode(Memory.Dc) == Map && Root->GetComponentCount() == 0);
				CHECK(!App.GetLastException());
			}
		}

		void Fonts()
		{
			for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
			{
				TUiContext Ui;
				TApplication App(Ui);
				TNativeCallbackScope Callbacks;
				Callbacks.Enter(App);
				auto Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
				Root->Visible = false;
				auto& Probe = Root->Create<THookProbe>();
				Probe.Parent = Root.get();
				Probe.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 180, 80 });
				Root->Realize();
				const auto Window = Probe.GetHandle();
				const auto Gui = reinterpret_cast<HFONT>(NativeSendMessage(Window, WM_GETFONT, 0, 0));
				CHECK(Gui);
				const auto Dpi = GetDpiForWindow(Window);
				CHECK(Dpi);
				NONCLIENTMETRICSW Metrics{};
				Metrics.cbSize = sizeof(Metrics);
				CHECK(SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(Metrics), &Metrics, 0, Dpi));
				LOGFONTW Actual{};
				CHECK(GetObjectW(Gui, sizeof(Actual), &Actual) == sizeof(Actual));
				const auto& Expected = Metrics.lfMessageFont;
				const auto Field = [](const char* Name, LONG A, LONG B)
				{
					if (A != B)
						std::printf("CUSTOM_SYSTEM_FONT field=%s actual=%ld expected=%ld\n", Name, A, B);
					CHECK(A == B);
				};
				Field("height", Actual.lfHeight, Expected.lfHeight);
				Field("width", Actual.lfWidth, Expected.lfWidth);
				Field("escapement", Actual.lfEscapement, Expected.lfEscapement);
				Field("orientation", Actual.lfOrientation, Expected.lfOrientation);
				Field("weight", Actual.lfWeight, Expected.lfWeight);
				Field("italic", Actual.lfItalic, Expected.lfItalic);
				Field("underline", Actual.lfUnderline, Expected.lfUnderline);
				Field("strikeout", Actual.lfStrikeOut, Expected.lfStrikeOut);
				Field("charset", Actual.lfCharSet, Expected.lfCharSet);
				Field("out_precision", Actual.lfOutPrecision, Expected.lfOutPrecision);
				Field("clip_precision", Actual.lfClipPrecision, Expected.lfClipPrecision);
				Field("quality", Actual.lfQuality, Expected.lfQuality);
				Field("pitch_family", Actual.lfPitchAndFamily, Expected.lfPitchAndFamily);
				std::printf("CUSTOM_SYSTEM_FONT mode=%d dpi=%u actual=%ls expected=%ls height=%ld/%ld weight=%ld/%ld\n",
					static_cast<int>(Mode.GetCreationMode()), Dpi, Actual.lfFaceName, Expected.lfFaceName, Actual.lfHeight, Expected.lfHeight,
					Actual.lfWeight, Expected.lfWeight);
				CHECK(std::wstring_view(Actual.lfFaceName) == Expected.lfFaceName);
				TImageBitmap Memory(180, 80);
				const auto Original = GetCurrentObject(Memory.Dc, OBJ_FONT);
				LOGFONTW Description{};
				CHECK(GetObjectW(Gui, sizeof(Description), &Description) == sizeof(Description));
				Description.lfHeight = -23;
				Description.lfWeight = FW_NORMAL;
				const auto Font = CreateFontIndirectW(&Description);
				CHECK(Font);
				if (!Font)
					throw TScenarioFailure{};

				struct TFont
				{
					HFONT Value;

					~TFont()
					{
						CHECK(DeleteObject(Value));
					}
				} FontGuard{ Font };

				NativeSendMessage(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Font), FALSE);
				CHECK(reinterpret_cast<HFONT>(NativeSendMessage(Window, WM_GETFONT, 0, 0)) == Font);
				NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Memory.Dc), PRF_CLIENT);
				CHECK(Probe.PaintedFont == Font && GetCurrentObject(Memory.Dc, OBJ_FONT) == Original);
				Probe.FailPaint = true;
				{
					Detail::TCallbackFailureScope Caller(Detail::TProjectionContext::Throwing);
					CHECK(Throws<std::runtime_error>(
						[&]
						{
							Detail::CallbackSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Memory.Dc), PRF_CLIENT);
						}));
				}
				CHECK(Probe.PaintedFont == Font && GetCurrentObject(Memory.Dc, OBJ_FONT) == Original);
				Probe.FailPaint = false;
				NativeSendMessage(Window, WM_SETFONT, 0, FALSE);
				CHECK(!NativeSendMessage(Window, WM_GETFONT, 0, 0));
				CHECK(SelectObject(Memory.Dc, Font) == Original);
				NativeSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Memory.Dc), PRF_CLIENT);
				CHECK(Probe.PaintedFont == GetStockObject(SYSTEM_FONT) && GetCurrentObject(Memory.Dc, OBJ_FONT) == Font);
				CHECK(SelectObject(Memory.Dc, Original) == Font);
				CHECK(GetObjectW(Font, sizeof(Description), &Description) == sizeof(Description));
				Root->ReleaseHandle();
				CHECK(!App.GetLastException());
			}
		}

		class TPaintOwnerProbe final : public TCustomControl
		{
		public:
			explicit TPaintOwnerProbe(TConstructionKey Key)
				: TCustomControl(Key)
			{
			}

			TPaintOwnerProbe(TConstructionKey Key, TCustomPaintStyle Style)
				: TCustomControl(Key, Style)
			{
			}

			std::function<void(TPaintOwnerProbe&, HDC)> OnPaint;
			unsigned Paints = 0;

		protected:
			void Paint(HDC Dc, const RECT&) override
			{
				++Paints;
				if (auto Call = std::exchange(OnPaint, {}))
					Call(*this, Dc);
			}
		};

		void OpaquePainting()
		{
			TUiContext Ui;
			TApplication App(Ui);
			TNativeCallbackScope Callbacks;
			Callbacks.Enter(App);
			auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
			Root->Visible = false;
			auto& Normal = Root->Create<TPaintOwnerProbe>();
			auto& Opaque = Root->Create<TPaintOwnerProbe>(TCustomPaintStyle::Opaque);
			for (auto* C : { &Normal, &Opaque })
			{
				C->Parent = Root.get();
				C->SetGeometry(TChildGeometry{ { 0, 0 }, 16, 16 });
			}
			Root->Realize();
			for (auto* C : { &Normal, &Opaque })
			{
				TImageBitmap Image(16, 16);
				constexpr auto Seed = RGB(71, 83, 97);
				CHECK(SetPixelV(Image.Dc, 3, 3, Seed));
				C->OnPaint = [](TPaintOwnerProbe&, HDC Dc)
				{
					SetPixelV(Dc, 2, 2, RGB(41, 43, 47));
				};
				NativeSendMessage(C->GetHandle(), WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
				CHECK(GetPixel(Image.Dc, 2, 2) == RGB(41, 43, 47));
				CHECK(GetPixel(Image.Dc, 3, 3) == (C == &Opaque ? Seed : GetSysColor(COLOR_BTNFACE)));
			}
		}

		void PaintOwnerLifetime()
		{
			for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
				for (unsigned Case = 0; Case < 3; ++Case)
				{
					const auto Before = Detail::NativeFontCounts();
					{
						TUiContext Ui;
						TApplication App(Ui);
						TNativeCallbackScope Callbacks;
						Callbacks.Enter(App);
						auto Root = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
						Root->Visible = false;
						auto& Probe = Root->Create<TPaintOwnerProbe>();
						Probe.Parent = Root.get();
						Probe.SetFont(TExplicitFont{ L"Segoe UI", 896, 400, false, false, false });
						Probe.SetGeometry(TChildGeometry{ { 0, 0 }, 120, 60 });
						Root->Realize();
						const auto Window = Probe.GetHandle();
						const auto Generation = Detail::TLayoutTestAccess::FailureState(Probe).NativeGeneration;
						const TComponentRef<TPaintOwnerProbe> Ref(Probe);
						const auto NativeFont = reinterpret_cast<HFONT>(NativeSendMessage(Window, WM_GETFONT, 0, 0));
						Probe.OnPaint = [&](TPaintOwnerProbe& C, HDC)
						{
							if (Case == 2)
								C.RecreateHandle();
							else
								Root->Erase(C);
							LOGFONTW Alive{};
							CHECK(GetObjectW(NativeFont, sizeof(Alive), &Alive) == sizeof(Alive));
							if (Case == 1)
								throw std::runtime_error("paint owner retired");
						};
						Probe.Invalidate();
						{
							Detail::TApplicationFailureScope Origin;
							Detail::TCallbackFailureScope Caller(Detail::TProjectionContext::Throwing);
							TImageBitmap Image(120, 60);
							const auto Paint = [&]
							{
								Detail::CallbackSendMessage(Window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT);
							};
							if (Case == 1)
							{
								CHECK(Throws<std::runtime_error>(Paint));
								CHECK(Detail::TApplicationFailureScope::CurrentError());
							}
							else
								Paint();
						}
						if (Case == 2)
						{
							CHECK(Ref && Probe.HandleAllocated());
							CHECK(Detail::TLayoutTestAccess::FailureState(Probe).NativeGeneration > Generation);
							CHECK(Probe.Paints >= 1 && !Probe.OnPaint);
							CHECK(reinterpret_cast<HFONT>(NativeSendMessage(Probe.GetHandle(), WM_GETFONT, 0, 0)) == NativeFont);
						}
						else
							CHECK(!Ref && !IsWindow(Window));
						std::printf("PAINT_OWNER_CASE mode=%d case=%u source_alive=%d native_recreated=%d\n",
							static_cast<int>(Mode.GetCreationMode()), Case, static_cast<bool>(Ref),
							Ref && Detail::TLayoutTestAccess::FailureState(*Ref.Get()).NativeGeneration > Generation);
						CHECK(!App.GetLastException() && !App.GetLastDeferredFailure());
					}
					const auto After = Detail::NativeFontCounts();
					CHECK(After.Created - Before.Created == After.Destroyed - Before.Destroyed);
				}
			std::printf(
				"PAINT_OWNER_LIFETIME modes=2 dispose=1 exception_after_retirement=1 recreate=1 borrowed_dc_restore=retained balanced_fonts=1\n");
		}

		void Registration()
		{
			const auto Stock = GetBuiltinFormComponents();
			const auto Extra = DclExample::MeterComponents();

			CHECK(!Stock->GetCatalog().Find("TExampleMeter") && Extra->GetCatalog().Find("TExampleMeter") == &DclExample::TMeter::StaticClass());
			const auto Entry = MakeFormComponentRegistration<DclExample::TMeter>("DclExample::TMeter", "dcl_example/meter.hpp");
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					(void)CreateFullFormComponentSet(std::array{ Entry, Entry });
				}));
			for (const auto Type : { "", "DclExample::TMeter;void injected()", "DclExample::", "a/b", "a<type>" })
			{
				auto Invalid = Entry;
				Invalid.CppType = Type;
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						(void)CreateFullFormComponentSet(std::array{ Invalid });
					}));
			}
			for (const auto Header : { "", "/absolute.hpp", "../escape.hpp", "a//b.hpp", "a\n#error error", "a>\n" })
			{
				auto Invalid = Entry;
				Invalid.Header = Header;
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						(void)CreateFullFormComponentSet(std::array{ Invalid });
					}));
			}
			TUiContext Ui;
			auto Object = MakeComponent<DclExample::TMeter>(TConstructionContext(Ui));
			CHECK(Extra->FindObject(*Object)->CppType == "DclExample::TMeter");

			class TFurther final : public DclExample::TMeter
			{
			public:
				explicit TFurther(TConstructionKey Key)
					: TMeter(Key)
				{
				}
			};

			auto Further = MakeComponent<TFurther>(TConstructionContext(Ui));
			CHECK(!Extra->FindObject(*Further));
			auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
			Root->Adopt(std::move(Further)).SetParent(Root.get());
			TFormCaptureOptions Options;
			Options.Components = Extra;
			bool Unsupported = false;
			try
			{
				CaptureForm(*Root, Options);
			}
			catch (const TFormCaptureError& Error)
			{
				Unsupported = Error.GetDiagnostic().Code == TFormCaptureCode::UnsupportedClass;
			}
			CHECK(Unsupported);
			const auto Exact = DclForm_CustomMeterOracle::MakeComponentSet();
			CHECK(Exact->GetBindings().size() == 2 && Exact->GetCatalog().Find("TForm") &&
				Exact->GetCatalog().Find("TExampleMeter") == &DclExample::TMeter::StaticClass());
			CHECK(!Exact->FindClass("TButton") && !Exact->GetRegistry().Find("TButton") &&
				Exact->GetCatalog().Classify("TComponent") == TFormClassStatus::Ineligible);
			CHECK(!Exact->GetRegistry().CanCreate("TComponent") && Exact->GetRegistry().CanCreate("TForm"));
			CHECK(&Exact->FindClass("TForm")->Type->GetIdentity() == &TForm::StaticIdentity());
			std::vector<TFormComponentRegistration> UnionRecords;
			for (const auto& Binding : Exact->GetBindings())
				UnionRecords.push_back({ Binding.Type, Binding.CppIdentity, Binding.CppType, Binding.Header,
					Exact->GetRegistry().GetFactory(*Binding.Type), Binding.DefaultFactory, Binding.FactorySymbol, Binding.FactoryHeader });
			UnionRecords.push_back(MakeFormComponentRegistration<TButton>("Dcl::TButton", "dcl/windows.hpp"));
			const TFormComponentSet Union(TExactFormComponents{}, UnionRecords);
			CHECK(Union.GetBindings().size() == 3 && Union.GetCatalog().Find("TButton") && !Exact->GetCatalog().Find("TButton"));
			UnionRecords.push_back(UnionRecords.back());
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					TFormComponentSet DuplicateExact(TExactFormComponents{}, UnionRecords);
				}));
			const auto Adapter = DclForm_CustomMeterOracle::MakeAdapter<TOracleForm>();
			TFormLoadOptions ExactLoad;
			ExactLoad.Components = Exact;
			ExactLoad.RuntimeAdapter = &Adapter;
			auto Loaded = DclForm_CustomMeterOracle::Load(Ui, { .RuntimeAdapter = &Adapter });
			const auto Saved = CaptureForm(Loaded, { {}, Exact });
			CHECK(Saved.GetDocument() == ReadForm(DclForm_CustomMeterOracle::GetSource(), Exact->GetCatalog()));
			auto Changed = Saved.GetDocument();
			Changed.GetData().Nodes[1].Class = "TButton";
			CHECK(Throws<TFormError>(
				[&]
				{
					LoadForm(Ui, Changed, ExactLoad);
				}));
			CHECK(CaptureForm(Saved).GetDocument() == Saved.GetDocument() && !Loaded.GetRoot().HandleAllocated());
			TFormLoadOptions MissingLoad;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					LoadForm(Ui, Saved.GetDocument(), MissingLoad);
				}));
			TFormCaptureOptions MissingCapture;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					CaptureForm(Loaded.GetRoot(), MissingCapture);
				}));
			CHECK(CaptureForm(Saved).GetDocument() == Saved.GetDocument());
			std::puts(
				"7T_EXACT_COMPONENTS bindings=Form,Meter ancestry_not_admitted=1 reference_metadata_not_admitted=1 capture_inherits=1 unknown_refused=1 preceding_form_retained=1 explicit_set_required=1");
		}

		void EventDescriptions()
		{
			for (const auto& Components : { GetBuiltinFormComponents(), DclExample::MeterComponents() })
			{
				const auto& Registry = Components->GetRegistry();
				for (std::size_t I = 0; I < Registry.GetClassCount(); ++I)
					for (const auto& Event : Registry.GetClass(I).GetDeclaredEvents())
					{
						CHECK(!Event.GetDescription().empty());
						CHECK(Event.GetDescription().find(L'\n') == std::wstring_view::npos);
						CHECK(Registry.GetClass(I).FindEvent(Event.GetName())->GetDescription() == Event.GetDescription());
					}
			}
		}

#include "custom_component_graph_tests.inc"
#include "custom_factory_tests.inc"
#include "custom_layout_tests.inc"
#include "custom_capture_roles_tests.inc"

		void GeneratedClass()
		{
			const auto Components = CreateFullFormComponentSet(
				std::array{ MakeFormComponentRegistration<DclExample::TMeter>("DclExample::TMeter", "dcl_example/meter.hpp"),
					MakeFormComponentRegistration<DclGeneratedExample::TGeneratedMeter>(
						"DclGeneratedExample::TGeneratedMeter", "ExternallyGeneratedMeter.hpp") });
			auto Document = Dcl::ReadForm(DclForm_CustomMeterOracle::GetSource(), DclForm_CustomMeterOracle::MakeComponentSet()->GetCatalog());
			Document.GetData().Nodes[1].Class = "TGeneratedApplicationMeter";
			for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
			{
				TUiContext Ui;
				TFormLoadOptions Options;
				Options.Components = Components;
				Options.Mode = Mode;
				const TTypedFormRuntimeAdapter<TOracleForm> Adapter(+[](TOracleForm&, THandlerTable<TOracleForm>& H)
					{
						H.Register<&TOracleForm::Handle_LevelChanged>("LevelChanged");
					});
				Options.RuntimeAdapter = &Adapter;
				auto Loaded = LoadForm(Ui, Document, Options);
				auto& Meter = *Loaded.GetReference<DclGeneratedExample::TGeneratedMeter>(MeterId).Get();
				CHECK(typeid(Meter) == typeid(DclGeneratedExample::TGeneratedMeter) && Meter.GetLevel() == 65);
				if (Mode.GetCreationMode() == TCreationMode::Runtime)
					CHECK(CaptureForm(Loaded).GetDocument().GetData().Nodes[1].Class == "TGeneratedApplicationMeter");
				else
				{
					CHECK(Loaded.GetSource().GetData().Nodes[1].Class == "TGeneratedApplicationMeter");
					CHECK(Throws<TFormCaptureError>(
						[&]
						{
							CaptureForm(Loaded);
						}));
				}
			}
		}

		void ThreeRoots()
		{
			const auto Components = DclExample::MeterComponents();
			const auto Document = Dcl::ReadForm(DclForm_CustomMeterOracle::GetSource(), DclForm_CustomMeterOracle::MakeComponentSet()->GetCatalog());
			const TTypedFormRuntimeAdapter<TOracleForm> Ordinary(+[](TOracleForm&, THandlerTable<TOracleForm>& Handlers)
				{
					Handlers.Register<&TOracleForm::Handle_LevelChanged>("LevelChanged");
				});
			const auto Generated = DclForm_CustomMeterOracle::MakeAdapter<TOracleForm>();
			for (unsigned Kind = 0; Kind < 3; ++Kind)
			{
				TUiContext Ui;
				TApplication App(Ui);
				TNativeCallbackScope Callbacks;
				Callbacks.Enter(App);
				TFormLoadOptions Options;
				Options.Components = Components;
				Options.Mode = Kind == 2 ? TConstructionMode::Design() : TConstructionMode::Runtime();
				Options.RuntimeAdapter = Kind == 1 ? &Generated : &Ordinary;
				auto Loaded = LoadForm(Ui, Document, Options);
				auto& Root = Loaded.GetRoot();
				auto& Meter = *Loaded.GetReference<DclExample::TMeter>(MeterId).Get();
				CHECK(typeid(Meter) == typeid(DclExample::TMeter) && Meter.GetMode() == Options.Mode.GetCreationMode());
				CHECK(Meter.GetLevel() == 65 && Meter.GetEmphasized() && Meter.GetCaption() == L"Compiled application meter");
				auto* Typed = dynamic_cast<TOracleForm*>(&Root);
				if (Kind == 1)
					CHECK(Typed && Typed->FormFields.Field_Meter.Get() == &Meter);
				const auto Binding = Meter.GetOnLevelChange().GetBindingKind();
				CHECK(Binding == (Kind == 2 ? TEventBindingKind::Empty : TEventBindingKind::Named));
				Meter.SetLevel(70);
				if (Kind < 2)
					CHECK(Typed && Typed->Changes == 1);
				if (Kind == 2)
				{
					CHECK(Loaded.GetSource() == Document);
					bool Refused = false;
					try
					{
						CaptureForm(Loaded);
					}
					catch (const TFormCaptureError& Error)
					{
						Refused = true;
						CHECK(Error.GetDiagnostic().Code == TFormCaptureCode::InvalidState);
					}
					CHECK(Refused);
					auto Reload = LoadForm(Ui, WriteForm(Loaded.GetSource(), Components->GetCatalog()), Options);
					CHECK(Reload.GetReference<DclExample::TMeter>(MeterId).Get()->GetLevel() == 65);
					CHECK(Reload.GetSource() == Document && !App.GetLastException() && !Root.HandleAllocated());
					continue;
				}
				auto Captured = CaptureForm(Loaded);
				auto Previous = CaptureForm(Captured);
				CHECK(Captured.GetDocument() == Previous.GetDocument());
				CHECK(Captured.GetDocument().GetData().Nodes[1].Class == "TExampleMeter");
				const auto Encoded = WriteForm(Captured.GetDocument(), Components->GetCatalog());
				auto Reload = LoadForm(Ui, Encoded, Options);
				CHECK(Reload.GetReference<DclExample::TMeter>(MeterId).Get()->GetLevel() == 70);
				CHECK(CaptureForm(Reload).GetDocument() == Captured.GetDocument());
				TFormCaptureOptions Stock;
				Stock.Components = GetBuiltinFormComponents();
				CHECK(Throws<TFormCaptureError>(
					[&]
					{
						CaptureForm(Loaded, Stock);
					}));
				CHECK(!App.GetLastException() && !Root.HandleAllocated());
			}
			TUiContext Ui;
			CHECK(Throws<TFormError>(
				[&]
				{
					LoadForm(Ui, Dcl::ReadForm(DclForm_CustomMeterOracle::GetSource(), DclForm_CustomMeterOracle::MakeComponentSet()->GetCatalog()));
				}));
			for (const auto Bad : { "UnknownProperty", "UnknownEvent", "UnknownClass" })
			{
				auto Changed = Document;
				auto& Node = Changed.GetData().Nodes[1];
				if (std::string_view(Bad) == "UnknownProperty")
					Node.Properties.push_back({ "NotPublished", false });
				else if (std::string_view(Bad) == "UnknownEvent")
					Node.Events.push_back({ "NotPublished", "LevelChanged" });
				else
					Node.Class = "TUnavailableMeter";
				CHECK(Throws<TFormError>(
					[&]
					{
						NormalizeForm(Changed, Components->GetCatalog());
					}));
			}
		}

	}

	int Foundation()
	{
		Run("Custom construction and metadata", Construction);
		Run("Immutable compiled registration", Registration);
		Run("Published event descriptions", EventDescriptions);
		Run("Capture child roles", CaptureChildRoles);
		Run("Custom factory identity refusal", FactoryRefusals);
		Run("Custom three-root load capture", ThreeRoots);
		Run("Generated application class registration", GeneratedClass);
		Run("Custom inheritance groups references and containers", CustomGraphs);
		return Failures ? 1 : 0;
	}

	int Native()
	{
		Run(
			"Bounded custom paint buffer",
			+[]
			{
				TImageBitmap Target(16, 16);
				using TBuffer = Detail::TCustomPaintBitmap;
				const std::weak_ptr<TBuffer> Wide = TBuffer::Acquire(Target.Dc, 1600, 100);
				const std::weak_ptr<TBuffer> Large = TBuffer::Acquire(Target.Dc, 1600, 900);
				CHECK(!Wide.expired() && Large.expired());
				const std::weak_ptr<TBuffer> Small = TBuffer::Acquire(Target.Dc, 100, 100);
				CHECK(Small.lock() == Wide.lock());
				const auto Tall = TBuffer::Acquire(Target.Dc, 100, 900);
				CHECK(Wide.expired() && Tall->Stride() == 100);
			});
		Run("Custom hooks in Runtime bare Design and attached Design", Hooks);
		Run("Coherent presentation callback retirement and application errors", PresentationRetirement);
		Run("Custom paint failure and lifetime", PaintFailure);
		Run("Custom native fonts and saved paint DC", Fonts);
		Run("Opaque custom control background", OpaquePainting);
		Run("Native paint owner lifetime", PaintOwnerLifetime);
		Run("Generic and published custom layout modes", CustomLayoutModes);
		return Failures ? 1 : 0;
	}

}

namespace DclTests::CustomControls
{
	int HostBootstrap()
	{
		Run(
			"Public custom designer host startup",
			+[]
			{
				TUiContext Ui;
				TApplication App(Ui);
				TNativeCallbackScope Callbacks;
				Callbacks.Enter(App);
				DclDesigner::TDesignerHostOptions Options;
				Options.Components = DclExample::MeterComponents();
				Options.GridSettings = std::make_shared<TMemoryDesignerGridSettings>();
				Options.LayoutSettings = std::make_shared<TMemoryDesignerLayoutStore>();
				Options.AdditionalPresentation = DclExample::MeterPresentation();
				Options.InitialDocument = std::filesystem::path(DCL_FIXTURES).parent_path().parent_path() / "examples/custom-meter/Meter.dclForm";
				auto Host = DclDesigner::StartDesignerHost(TConstructionContext(Ui), App, Options, SW_HIDE, false);
				CHECK(Host->HandleAllocated() && !IsWindowVisible(Host->GetHandle()));
				auto& Canvas = RequireComponent<TDesignSurface>(*Host, "Canvas");
				const auto Root = Canvas.GetAttachedForm();
				CHECK(Root && Canvas.IsViewActive());
				auto& Meter = RequireComponent<DclExample::TMeter>(*Root.Get(), "Meter");
				CHECK(typeid(Meter) == typeid(DclExample::TMeter) && Meter.GetMode() == TCreationMode::Design && Meter.GetLevel() == 65);
				CHECK(Meter.GetOnLevelChange().GetBindingKind() == TEventBindingKind::Empty && !App.GetLastException());
			});
		return Failures ? 1 : 0;
	}
}
