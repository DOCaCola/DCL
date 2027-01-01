#include "image_asset_fixtures.hpp"
#include "native_fixture.hpp"
#include "window_image_diagnostics.hpp"
#include <dcl/windows_design.hpp>
#include <dcl/windows_bars.hpp>
#include "toolbar_action_png_fixture.hpp"
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_menus.hpp>
#include "../src/platform/windows/command_test_access.hpp"
#include <uxtheme.h>
#include <vssym32.h>
#include "../src/platform/windows/design_test_access.hpp"
#include "../src/platform/windows/layout_test_access.hpp"
#include "../src/platform/windows/accessibility_native_peers.hpp"
#include "test_support.hpp"
#include <commctrl.h>
#include <array>
#include <algorithm>
#include <climits>
#include <functional>
#include <thread>
#include <system_error>
#include <atomic>
#include <utility>

namespace DclTests::Surface
{

	using namespace Dcl;
	using namespace DclTests;

	namespace
	{
		class TSurface final : public TDesignSurface
		{
		public:
			explicit TSurface(TConstructionKey Key)
				: TDesignSurface(Key)
			{
			}

			unsigned Inputs = 0, Cancels = 0, Keys = 0, Contexts = 0, MenuSelections = 0;

			void Adorn(std::span<const Detail::TDesignAdornmentCell> Cells)
			{
				SetAdornment(Cells, TDesignAdornmentUpdate::Rebind);
			}

			bool MenuAllowed = true;
			TDesignInput Last;
			std::function<void(const TDesignInput&)> Action;

		protected:
			bool CanSelectMenu(TComponentRef<TMenuItem>) override
			{
				return MenuAllowed;
			}

			void DesignInput(const TDesignInput& Input) override
			{
				if (Input.Kind == TDesignInputKind::MenuSelect)
					++MenuSelections;
				++Inputs;
				Last = Input;
				if (Input.Kind == TDesignInputKind::ContextMenu)
					++Contexts;
				if (Input.Kind == TDesignInputKind::Cancel)
				{
					++Cancels;
				}
				if (Input.Kind == TDesignInputKind::KeyDown)
				{
					++Keys;
				}
				// Copy the test callable so replacing/disposing the surface inside it is safe.
				auto Call = Action;
				if (Call)
				{
					Call(Input);
				}
			}
		};

		struct TFixture
		{
			struct TFixtureTag
			{
			};

			TNativeFixtureLease<TFixtureTag> Lease;
			TUiContext& Ui = Lease.Ui();
			TApplication& Application = Lease.App();
			TComponentPtr<TForm>& Shell = Lease.Host();
			TSurface* Surface = &Shell->Create<TSurface>();
			TComponentPtr<TForm> Root = MakeComponent<TForm>(TConstructionContext(Ui, TConstructionMode::Design()));
			TPanel* Panel = &Root->Create<TPanel>();
			TButton* Button = &Root->Create<TButton>();
			TButton* Finish = &Shell->Create<TButton>();
			unsigned RuntimeCalls = 0, DesignCalls = 0;

			explicit TFixture(std::string_view ExpectedCallbackFailure = {}, bool Hidden = false)
				: Lease(ExpectedCallbackFailure)
			{
				Shell->SetGeometry(Dcl::TFormGeometry{ { 40, 40 }, { 1100, 740 } });
				Surface->Parent = Shell.get();
				Surface->SetGeometry(Dcl::TChildGeometry{ { 20, 20 }, 800, 650 });
				Finish->Parent = Shell.get();
				Finish->SetGeometry(Dcl::TChildGeometry{ { 850, 40 }, 160, 30 });
				Finish->GetOnClick().BindRuntime(*Shell,
					[this](TComponent&)
					{
						++RuntimeCalls;
					});
				Panel->Parent = Root.get();
				Panel->SetGeometry(Dcl::TChildGeometry{ { 80, 70 }, 300, 200 });
				Button->Parent = Panel;
				Button->SetGeometry(Dcl::TChildGeometry{ { 12, 18 }, 120, 32 });
				Button->GetOnClick().BindRuntime(*Root,
					[this](TComponent&)
					{
						++DesignCalls;
					});
				if (Hidden)
					Shell->Realize();
				else
					ShowHost(*Shell);
			}

			void Attach()
			{
				Surface->Attach(*Root);
				Surface->RefreshView();
			}

			void EndRun()
			{
				Finish->GetOnClick().BindRuntime(*Shell,
					[this](TComponent&)
					{
						Shell->Close();
					});
				CHECK(PostMessageW(Finish->GetHandle(), BM_CLICK, 0, 0));
			}
		};

		RECT Client(HWND Window)
		{
			RECT R{};
			CHECK(GetClientRect(Window, &R));
			return R;
		}

		RECT Rectangle(HWND Window)
		{
			RECT R{};
			CHECK(GetWindowRect(Window, &R));
			return R;
		}

#include "main_menu_geometry_tests.inc"

		void MenuCells(TFixture& F)
		{
			auto& Menu = F.Root->Create<TMainMenu>();
			auto& File = Menu.AddItem(TMenuItemKind::Submenu);
			File.SetLocalCaption(L"&File");
			for (unsigned I = 0; I < 50; ++I)
			{
				auto& Item = File.AddItem(TMenuItemKind::Command);
				Item.SetLocalCaption(L"Item " + std::to_wstring(I));
			}
			F.Root->SetMainMenu(TComponentRef<TMainMenu>(Menu));
			F.Surface->RefreshView();
			std::array<Detail::TDesignAdornmentCell, 8> Cells{};
			const auto Box = Rectangle(F.Button->GetHandle());
			POINT Points[2]{ { Box.left, Box.top }, { Box.right, Box.bottom } };
			CHECK(MapWindowPoints(nullptr, F.Surface->GetHandle(), Points, 2));
			for (std::size_t I = 0; I < Cells.size(); ++I)
			{
				const int X = Points[0].x + static_cast<int>(I % 4) * 24, Y = Points[0].y + static_cast<int>(I / 4) * 28;
				Cells[I] = { { 0, 0, 4, 4 }, { X, Y }, RGB(10 + I, 30, 60), {} };
			}
			F.Surface->Adorn(Cells);
			std::array<Detail::TProjectedAdornmentCell, 8> Read{};
			const auto Same = [&]
			{
				CHECK(Detail::TDesignTestAccess::AdornmentCells(*F.Surface, Read) == Cells.size());
				for (std::size_t I = 0; I < Cells.size(); ++I)
					CHECK(Detail::ProjectAdornment(Cells[I],
							  Detail::TAdornmentView{ { 0, 0, Client(F.Surface->GetHandle()).right, Client(F.Surface->GetHandle()).bottom },
								  F.Surface->GetWindowDpi().value(), F.Surface->GetViewGeneration() },
							  F.Surface->GetViewGeneration())
							  .value() == Read[I]);
			};
			Same();
			auto Click = Detail::TDesignTestAccess::MenuCell(*F.Surface, File);
			POINT P{ Click.left + 1, Click.top + 1 };
			CHECK(MapWindowPoints(F.Surface->GetHandle(), F.Root->GetHandle(), &P, 1));
			SendMessageW(F.Root->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(P.x, P.y));
			CHECK(Detail::TDesignTestAccess::MenuGeometry(*F.Surface).Panels == 1);
			Same();
			auto& First = File.GetItem(0);
			Click = Detail::TDesignTestAccess::MenuCell(*F.Surface, First);
			P = { Click.left + 1, Click.top + 1 };
			CHECK(ClientToScreen(F.Surface->GetHandle(), &P));
			const auto Before = Detail::TDesignTestAccess::MenuScroll(*F.Surface);
			const auto Row = Detail::TDesignTestAccess::MenuGeometry(*F.Surface).RowHeight;
			SendMessageW(Detail::TDesignTestAccess::Plane(*F.Surface), WM_MOUSEWHEEL, MAKEWPARAM(0, static_cast<WORD>(-WHEEL_DELTA / 4)),
				MAKELPARAM(P.x, P.y));
			CHECK(Detail::TDesignTestAccess::MenuScroll(*F.Surface) == Before + Row / 4);
			Same();
			const auto View = Client(F.Surface->GetHandle());
			const POINT Outside{ View.right - 1, View.bottom - 1 };
			const auto Panel = Detail::TDesignTestAccess::MenuPanel(*F.Surface, 0);
			CHECK(!PtInRect(&Panel.Bounds, Outside));
			SendMessageW(F.Surface->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Outside.x, Outside.y));
			CHECK(Detail::TDesignTestAccess::MenuGeometry(*F.Surface).Panels == 0);
			Same();
			CHECK(Menu.GetHandle() == nullptr && !First.GetNativeCommandId() && F.DesignCalls == 0);
			F.Surface->Adorn({});
			F.Root->SetMainMenu({});
			F.Surface->RefreshView();
			F.Root->Erase(Menu);
			CHECK(!F.Application.GetLastException());
		}

		void GeometryBase()
		{
			TFixture F;
			const Dcl::TFormGeometry Stored{ { 120, 140 }, { 640, 480 } };
			F.Root->SetGeometry(Stored);
			F.Root->Visible = false;
			F.Root->Enabled = false;
			F.Panel->Visible = false;
			F.Panel->Enabled = false;
			F.Button->Visible = false;
			F.Button->Enabled = false;
			auto Runtime = MakeComponent<TForm>(TConstructionContext(F.Ui));
			Runtime->SetGeometry(Dcl::TFormGeometry{ { 120, 140 }, { 640, 480 } });
			Runtime->Realize();
			const auto Expected = Client(Runtime->GetHandle());
			const auto RuntimeStyle = GetWindowLongPtrW(Runtime->GetHandle(), GWL_STYLE);
			F.Attach();
			CHECK(F.Surface->IsViewActive() && F.Surface->GetAttachedForm().Get() == F.Root.get());
			CHECK(F.Root->Owner == nullptr && F.Root->Parent == nullptr);
			CHECK(F.Surface->GetControlCount() == 0 && F.Button->Owner == F.Root.get() && F.Button->Parent == F.Panel);
			CHECK(F.Root->GetGeometry() == Dcl::TControlGeometry(Stored));
			const auto Actual = Client(F.Root->GetHandle());
			std::printf("Actual DPI %u, client 640x480 logical, Runtime/hosted client %ldx%ld/%ldx%ld\n", GetDpiForWindow(F.Root->GetHandle()),
				Expected.right, Expected.bottom, Actual.right, Actual.bottom);
			CHECK(EqualRect(&Expected, &Actual));
			CHECK(GetParent(F.Root->GetHandle()) == F.Surface->GetHandle());
			const auto Style = GetWindowLongPtrW(F.Root->GetHandle(), GWL_STYLE);
			CHECK((Style & WS_CHILD) && !(Style & WS_POPUP) && (Style & WS_CLIPSIBLINGS));
			CHECK((Style & WS_OVERLAPPEDWINDOW) == (RuntimeStyle & WS_OVERLAPPEDWINDOW));
			CHECK(!(GetWindowLongPtrW(F.Button->GetHandle(), GWL_STYLE) & WS_TABSTOP));
			for (auto* C : std::array<TWinControl*, 3>{ F.Root.get(), F.Panel, F.Button })
			{
				CHECK(!C->Visible && !C->Enabled && IsWindowVisible(C->GetHandle()) && IsWindowEnabled(C->GetHandle()));
				C->Visible = true;
				C->Visible = false;
				C->Enabled = true;
				C->Enabled = false;
				CHECK(!C->Visible && !C->Enabled && IsWindowVisible(C->GetHandle()) && IsWindowEnabled(C->GetHandle()));
			}
			CHECK(Throws<std::logic_error>(
				[&]
				{
					F.Root->Show();
				}));
			CHECK(!F.Root->Visible);
			F.Root->Caption = L"Hosted caption";
			wchar_t Caption[32]{};
			GetWindowTextW(F.Root->GetHandle(), Caption, 32);
			CHECK(std::wstring_view(Caption) == L"Hosted caption");
			F.Surface->SetViewOrigin({ -10, 15 });
			const auto FormOrigin = F.Surface->FormToSurface({ 0, 0 });
			const auto Round = F.Surface->SurfaceToForm(FormOrigin);
			CHECK(Round.X == 0 && Round.Y == 0 && FormOrigin.X > -10 && FormOrigin.Y > 15);
			SetFocus(F.Finish->GetHandle());
			CHECK(GetFocus() == F.Finish->GetHandle());
			SendMessageW(F.Button->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 6));
			CHECK(GetFocus() == F.Surface->GetHandle());
			POINT ExpectedFormPixels{ 5, 6 }, ExpectedSurfacePixels{ 5, 6 };
			CHECK(MapWindowPoints(F.Button->GetHandle(), F.Root->GetHandle(), &ExpectedFormPixels, 1));
			CHECK(MapWindowPoints(F.Button->GetHandle(), F.Surface->GetHandle(), &ExpectedSurfacePixels, 1));
			CHECK(F.Surface->Last.Target.Get() == F.Button);
			CHECK(F.Surface->Last.FormPosition ==
				PixelsToLogical(TPixelPoint{ ExpectedFormPixels.x, ExpectedFormPixels.y }, F.Root->GetWindowDpi().value()));
			CHECK(F.Surface->Last.SurfacePosition == F.Surface->SurfacePixelsToLogical({ ExpectedSurfacePixels.x, ExpectedSurfacePixels.y }));
			CHECK(GetCapture() != F.Surface->GetHandle());
			CHECK(F.Surface->GetFormClientPixelSize().value().Width == Actual.right && F.Surface->GetFormClientSize().Width == 640);
			MenuCells(F);
			F.Surface->SetGeometry(Dcl::TChildGeometry{ { 30, 35 }, 200, 150 });
			CHECK(F.Root->GetGeometry() == Dcl::TControlGeometry(Stored) && Client(F.Root->GetHandle()).right == Actual.right);
			RECT Clip{};
			HDC Dc = GetDC(F.Root->GetHandle());
			CHECK(Dc && GetClipBox(Dc, &Clip) != ERROR && Clip.right < Actual.right);
			ReleaseDC(F.Root->GetHandle(), Dc);
			F.Root->SetGeometry(Dcl::TFormGeometry{ { 555, 666 }, { 320, 240 } });
			CHECK(F.Root->GetGeometry() == Dcl::TControlGeometry(Dcl::TFormGeometry{ { 555, 666 }, { 320, 240 } }));
			RECT Outer = Rectangle(F.Root->GetHandle());
			POINT Local{ Outer.left, Outer.top };
			ScreenToClient(F.Surface->GetHandle(), &Local);
			const auto OriginPixels = F.Surface->SurfaceToPixels({ -10, 15 });
			CHECK(Local.x == OriginPixels.X && Local.y == OriginPixels.Y &&
				F.Surface->GetFormClientPixelSize().value() == LogicalToPixels(Dcl::TLogicalSize{ 320, 240 }, *F.Surface->GetWindowDpi()));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					F.Surface->SetViewOrigin({ INT_MAX, 0 });
				}));
			CHECK(F.Surface->GetViewOrigin().X == -10);
			F.Root->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 0, 0 } });
			CHECK(F.Surface->GetFormClientSize().Width == 0 && F.Surface->GetFormClientPixelSize().value().Width == 0);
			F.Surface->Detach();
			CHECK(!F.Root->HandleAllocated() && !F.Surface->GetAttachedForm() && !F.Surface->IsViewActive());
			CHECK(F.Root->Parent == nullptr && F.Root->Owner == nullptr);
			CHECK(!F.Application.GetLastException());
		}

		void Admission()
		{
			TFixture F;
			F.Attach();
			SetFocus(F.Finish->GetHandle());
			CHECK(GetFocus() == F.Finish->GetHandle());
			const auto Active = GetActiveWindow(), Focus = GetFocus();
			CHECK(!IsWindowVisible(F.Shell->GetHandle()));
			SendMessageW(F.Button->GetHandle(), WM_SETFOCUS, 0, 0);
			SendMessageW(F.Button->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 6));
			CHECK(GetActiveWindow() == Active && GetFocus() == Focus && F.Surface->Last.Kind == TDesignInputKind::PointerDown);
			SendMessageW(F.Button->GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(5, 6));
			F.Surface->Detach();
			CHECK(GetActiveWindow() == Active && GetFocus() == Focus);
			const auto Reject = [&](TForm& Root)
			{
				CHECK(Throws<std::exception>(
					[&]
					{
						F.Surface->Attach(Root);
					}));
				CHECK(!F.Surface->GetAttachedForm() && !F.Surface->IsViewActive());
			};
			auto Runtime = MakeComponent<TForm>(TConstructionContext(F.Ui));
			Reject(*Runtime);

			struct TConstructingForm : TForm
			{
				TConstructingForm(TConstructionKey Key, TSurface& Surface, bool& Rejected)
					: TForm(Key)
				{
					Rejected = Throws<std::logic_error>(
						[&]
						{
							Surface.Attach(*this);
						});
				}
			};

			bool ConstructorRejected = false;
			auto Constructed =
				MakeComponent<TConstructingForm>(TConstructionContext(F.Ui, TConstructionMode::Design()), *F.Surface, ConstructorRejected);
			CHECK(ConstructorRejected);
			auto& Nonvisual = F.Root->Create<TComponent>();
			CHECK(Nonvisual.Owner == F.Root.get());
			TLoadCoordinator Pending(F.Ui, TConstructionMode::Design());
			auto Uncommitted = MakeComponent<TForm>(Pending.GetConstructionContext());
			Reject(*Uncommitted);
			Pending.Abort();
			Reject(*Uncommitted);
			TLoadCoordinator PendingHost(F.Ui);
			auto PendingShell = MakeComponent<TForm>(PendingHost.GetConstructionContext());
			auto& PendingSurface = PendingShell->Create<TSurface>();
			PendingSurface.Parent = PendingShell.get();
			CHECK(Throws<std::logic_error>(
				[&]
				{
					PendingSurface.Attach(*F.Root);
				}));
			PendingHost.Abort();
			CHECK(Throws<std::logic_error>(
				[&]
				{
					PendingSurface.Attach(*F.Root);
				}));

			struct TConstructingSurface : TDesignSurface
			{
				TConstructingSurface(TConstructionKey Key, TForm& Root, bool& Rejected)
					: TDesignSurface(Key)
				{
					Rejected = Throws<std::logic_error>(
						[&]
						{
							Attach(Root);
						});
				}
			};

			bool SurfaceConstructorRejected = false;
			auto IncompleteSurface = MakeComponent<TConstructingSurface>(TConstructionContext(F.Ui), *F.Root, SurfaceConstructorRejected);
			CHECK(SurfaceConstructorRejected);
			auto Owner = MakeComponent<TComponent>(TConstructionContext(F.Ui, TConstructionMode::Design()));
			auto& OwnedForm = Owner->Create<TForm>();
			Reject(OwnedForm);
			F.Root->Visible = false;
			F.Root->Realize();
			Reject(*F.Root);
			F.Root->ReleaseHandle();
			TUiContext ForeignUi;
			auto Foreign = MakeComponent<TForm>(TConstructionContext(ForeignUi, TConstructionMode::Design()));
			Reject(*Foreign);
			auto Outside = MakeComponent<TButton>(TConstructionContext(F.Ui, TConstructionMode::Design()));
			Outside->Parent = F.Root.get();
			Reject(*F.Root);
			Outside->Parent = nullptr;
			F.Button->Parent = Runtime.get();
			Reject(*F.Root);
			F.Button->Parent = F.Panel;
			auto& RuntimeChild = F.Surface->Create<TButton>();
			RuntimeChild.Parent = F.Surface;
			Reject(*F.Root);
			CHECK(RuntimeChild.Parent == F.Surface && !RuntimeChild.HandleAllocated());
			F.Surface->Erase(RuntimeChild);
			HWND NativeChild = CreateWindowExW(0, L"EDIT", L"", WS_CHILD, 0, 0, 80, 24, F.Surface->GetHandle(), nullptr, nullptr, nullptr);
			CHECK(NativeChild);
			Reject(*F.Root);
			CHECK(IsWindow(NativeChild) && GetParent(NativeChild) == F.Surface->GetHandle());
			CHECK(DestroyWindow(NativeChild));
			auto& CanvasData = F.Surface->Create<TComponent>();
			CHECK(CanvasData.Owner == F.Surface);
			F.Surface->ReleaseHandle();
			Reject(*F.Root);
			F.Surface->Realize();
			auto Loose = MakeComponent<TSurface>(TConstructionContext(F.Ui));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Loose->Attach(*F.Root);
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					auto Invalid = MakeComponent<TSurface>(TConstructionContext(F.Ui, TConstructionMode::Design()));
				}));
			bool ThreadRejected = false;
			std::thread Other(
				[&]
				{
					ThreadRejected = Throws<std::logic_error>(
						[&]
						{
							F.Surface->Attach(*F.Root);
						});
				});
			Other.join();
			CHECK(ThreadRejected);
			F.Attach();
			const auto Generation = F.Surface->GetViewGeneration();
			CHECK(Throws<std::logic_error>(
				[&]
				{
					F.Surface->Attach(*F.Root);
				}));
			CHECK(F.Surface->IsViewActive() && F.Surface->GetViewGeneration() == Generation);
			auto& Competitor = F.Shell->Create<TSurface>();
			Competitor.Parent = F.Shell.get();
			Competitor.Realize();
			auto NewRoot = MakeComponent<TForm>(TConstructionContext(F.Ui, TConstructionMode::Design()));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					Competitor.Attach(*NewRoot);
				}));
			F.Surface->Detach();
			Competitor.Attach(*NewRoot);
			Competitor.RefreshView();
			CHECK(Competitor.IsViewActive());
			Competitor.Detach();
		}

		void Lifecycle()
		{
			TFixture F;
			F.Attach();
			const auto RootIdentity = F.Root->GetIdentity();
			F.Root->ReleaseHandle();
			CHECK(!F.Surface->IsViewActive() && F.Surface->GetAttachedForm() && !F.Button->HandleAllocated());
			F.Root->RecreateHandle();
			CHECK(F.Surface->IsViewActive() && F.Root->GetIdentity() == RootIdentity && GetParent(F.Root->GetHandle()) == F.Surface->GetHandle());
			F.Surface->BeginCapture();
			CHECK(GetCapture() == F.Surface->GetHandle());
			F.Surface->ReleaseHandle();
			CHECK(!F.Surface->IsViewActive() && !F.Root->HandleAllocated() && F.Surface->Cancels == 1);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					F.Root->Realize();
				}));
			F.Surface->RecreateHandle();
			CHECK(!F.Surface->IsViewActive() && !F.Root->HandleAllocated() && F.Surface->GetAttachedForm());
			F.Surface->RefreshView();
			F.Surface->BeginCapture();
			F.Surface->EndCapture();
			CHECK(F.Surface->Cancels == 1 && GetCapture() != F.Surface->GetHandle());
			F.Surface->BeginCapture();
			SetCapture(F.Finish->GetHandle());
			CHECK(F.Surface->Cancels == 2);
			ReleaseCapture();
			F.Surface->BeginCapture();
			SendMessageW(F.Surface->GetHandle(), WM_CANCELMODE, 0, 0);
			CHECK(F.Surface->Cancels == 3);
			F.Surface->BeginCapture();
			SetFocus(F.Finish->GetHandle());
			// BeginCapture is independent of focus; ensure an actual canvas focus-loss notification.
			SetFocus(F.Surface->GetHandle());
			SetFocus(F.Finish->GetHandle());
			CHECK(F.Surface->Cancels == 4);
			F.Surface->BeginCapture();
			SendMessageW(F.Shell->GetHandle(), WM_ACTIVATEAPP, FALSE, 0);
			CHECK(F.Surface->Cancels == 5);
			F.Surface->BeginCapture();
			F.Surface->Detach();
			CHECK(F.Surface->Cancels == 6 && !F.Surface->GetAttachedForm() && !F.Root->HandleAllocated());
			F.Attach();
			F.Surface->BeginCapture();
			TComponentRef<TSurface> SurfaceRef(*F.Surface);
			F.Shell->Erase(*F.Surface);
			CHECK(!SurfaceRef && F.Root && !F.Root->HandleAllocated() && F.Root->Parent == nullptr);
			auto& Replacement = F.Shell->Create<TSurface>();
			Replacement.Parent = F.Shell.get();
			Replacement.Realize();
			F.Surface = &Replacement;
			F.Attach();
			TComponentRef<TForm> RootRef(*F.Root);
			F.Root.reset();
			CHECK(!RootRef && !Replacement.GetAttachedForm() && !Replacement.IsViewActive() && F.Shell->HandleAllocated());
			F.Root = MakeComponent<TForm>(TConstructionContext(F.Ui, TConstructionMode::Design()));
			F.Attach();
			F.Surface->BeginCapture();
			F.Shell.reset();
			CHECK(F.Root && !F.Root->HandleAllocated() && F.Root->Owner == nullptr && F.Root->Parent == nullptr);
			CHECK(!F.Application.GetLastException());
			{
				TFixture Separate;
				auto Canvas = MakeComponent<TSurface>(TConstructionContext(Separate.Ui));
				Canvas->Parent = Separate.Shell.get();
				Canvas->Realize();
				Canvas->Attach(*Separate.Root);
				Canvas->RefreshView();
				Canvas->BeginCapture();
				Separate.Shell.reset();
				CHECK(Canvas && Canvas->Owner == nullptr && Canvas->Parent == nullptr && !Canvas->HandleAllocated());
				CHECK(!Canvas->GetAttachedForm() && Separate.Root && !Separate.Root->HandleAllocated());
				CHECK(!Separate.Application.GetLastException());
			}
		}

		struct TDefaultProbe
		{
			unsigned Calls = 0;
		};

		LRESULT CALLBACK DefaultProbe(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Probe = *reinterpret_cast<TDefaultProbe*>(Data);
			if (Message == DM_GETDEFID)
			{
				return MAKELONG(IDOK, DC_HASDEFID);
			}
			if (Message == WM_COMMAND && LOWORD(WParam) == IDOK)
			{
				++Probe.Calls;
				return 0;
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, DefaultProbe, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

#include "combo_box_surface_tests.inc"
#include "list_box_surface_tests.inc"

		void OwnerHitPart()
		{
			TFixture F;
			auto& Bar = F.Root->Create<TToolBar>();
			Bar.Parent = F.Root.get();
			Bar.SetAlign(TAlign::None);
			Bar.SetGeometry(TChildGeometry{ { 400, 40 }, 200, 34 });
			const auto Authored = std::get<TChildGeometry>(Bar.GetGeometry());
			std::printf("DESIGN_OWNER_HIT_GEOMETRY x=%d y=%d width=%d height=%d width_present=%d height_present=%d%c", Authored.Position.X,
				Authored.Position.Y, Authored.Width.value_or(0), Authored.Height.value_or(0), Authored.Width.has_value(), Authored.Height.has_value(),
				10);
			CHECK((Authored == TChildGeometry{ { 400, 40 }, 200, 34 }));
			auto& Item = Bar.AddItem(TToolBarButtonStyle::Push);
			Item.SetLocalCaption(L"Design hit");
			unsigned Calls = 0;
			Item.GetOnClick().BindRuntime(*F.Root,
				[&](TComponent&)
				{
					++Calls;
				});
			F.Attach();
			const auto Bounds = Detail::PixelBoundsToRect(Bar.GetItemRect(0).value());
			CHECK(Bounds.right > Bounds.left && Bounds.bottom > Bounds.top);
			const auto Point = MAKELPARAM((Bounds.left + Bounds.right) / 2, (Bounds.top + Bounds.bottom) / 2);
			SendMessageW(Bar.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, Point);
			CHECK(F.Surface->Last.Kind == TDesignInputKind::PointerDown && F.Surface->Last.Target.Get() == &Bar);
			const TComponentRef<TComponent> Held = F.Surface->Last.HitPart;
			CHECK(Held.Get() == &Item && dynamic_cast<TToolBarButton*>(Held.Get()) == &Item && Calls == 0);
			SendMessageW(Bar.GetHandle(), WM_LBUTTONUP, 0, Point);
			SendMessageW(F.Button->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 6));
			CHECK(F.Surface->Last.Target.Get() == F.Button && !F.Surface->Last.HitPart && Calls == 0 && F.DesignCalls == 0);
			SendMessageW(F.Button->GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(5, 6));
			F.Surface->Detach();
			F.Root->Erase(Bar);
			CHECK(!Held && Calls == 0);
			std::puts("DESIGN_OWNER_HIT_PART generic=1 owner_populated=1 copied_weak=1 unrelated_empty=1 disposed_expired=1 callbacks=0");
		}

		void Input()
		{
			TFixture F;
			auto& Text = F.Root->Create<TTextEdit>();
			Text.Parent = F.Root.get();
			Text.SetGeometry(Dcl::TChildGeometry{ { 420, 180 }, 180, 26 });
			Text.SetText(L"Design text");
			auto& ListCombo = F.Root->Create<TComboBox>();
			ListCombo.Parent = F.Root.get();
			ListCombo.SetGeometry(Dcl::TChildGeometry{ { 420, 230 }, 180, std::nullopt });
			auto& EditCombo = F.Root->Create<TComboBox>();
			EditCombo.Parent = F.Root.get();
			EditCombo.SetStyle(TComboBoxStyle::DropDown);
			EditCombo.SetGeometry(Dcl::TChildGeometry{ { 420, 270 }, 180, std::nullopt });
			const std::array<std::wstring_view, 2> Labels{ L"first", L"second" };
			ListCombo.SetItems(Labels, 1);
			EditCombo.SetItems(Labels, 1);
			auto& List = F.Root->Create<TListBox>();
			List.Parent = F.Root.get();
			List.SetGeometry(Dcl::TChildGeometry{ { 420, 320 }, 180, 96 });
			List.SetItems(Labels, 1);
			unsigned ListCalls = 0;
			List.GetOnSelectionChange().BindRuntime(*F.Root,
				[&](TComponent&)
				{
					++ListCalls;
				});
			unsigned ComboCalls = 0;
			for (auto* Combo : { &ListCombo, &EditCombo })
				for (auto* Event : { &Combo->GetOnSelectionChange(), &Combo->GetOnEditChange() })
					Event->BindRuntime(*F.Root,
						[&](TComponent&)
						{
							++ComboCalls;
						});
			unsigned EditCalls = 0;
			for (auto* Event : { &Text.GetOnEditChange(), &Text.GetOnAccept(), &Text.GetOnCancel() })
				Event->BindRuntime(*F.Root,
					[&](TComponent&)
					{
						++EditCalls;
					});
			SendMessageW(F.Finish->GetHandle(), BM_CLICK, 0, 0);
			CHECK(F.RuntimeCalls == 1);
			TDefaultProbe Default;
			CHECK(SetWindowSubclass(F.Shell->GetHandle(), DefaultProbe, 44, reinterpret_cast<DWORD_PTR>(&Default)));
			HWND Edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 850, 90, 180, 30, F.Shell->GetHandle(),
				nullptr, nullptr, nullptr);
			CHECK(Edit);
			HWND DefaultButton = CreateWindowExW(0, L"BUTTON", L"Default", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 850, 130, 180, 30,
				F.Shell->GetHandle(), reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)), nullptr, nullptr);
			CHECK(DefaultButton && (GetWindowLongPtrW(DefaultButton, GWL_STYLE) & BS_DEFPUSHBUTTON));
			SetFocus(Edit);
			MSG Enter{ Edit, WM_KEYDOWN, VK_RETURN, 0, 0, { 0, 0 } };
			CHECK(IsDialogMessageW(F.Shell->GetHandle(), &Enter) && Default.Calls == 1);
			F.Attach();
			ComboDesignInput(F, ListCombo);
			ComboDesignInput(F, EditCombo);
			CHECK(ComboCalls == 0);
			ListDesignInput(F, List);
			CHECK(ListCalls == 0);
			for (auto Message :
				{ WM_CHAR, WM_IME_STARTCOMPOSITION, WM_IME_COMPOSITION, WM_IME_ENDCOMPOSITION, WM_CUT, WM_COPY, WM_PASTE, WM_CLEAR, WM_UNDO })
				SendMessageW(Text.GetHandle(), Message, L'x', 0);
			SendMessageW(Text.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"forbidden"));
			for (auto Code : { EN_CHANGE, EN_MAXTEXT, EN_ERRSPACE })
				SendMessageW(
					F.Root->GetHandle(), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(Text.GetHandle()), Code), reinterpret_cast<LPARAM>(Text.GetHandle()));
			CHECK(Text.GetEditText() == L"Design text" && Text.GetEditStatus() == TTextEditStatus::Ready && EditCalls == 0);
			wchar_t EditBuffer[64]{};
			CHECK(GetWindowTextW(Text.GetHandle(), EditBuffer, 64) > 0);
			CHECK(std::wstring_view(EditBuffer) == L"Design text");
			const auto EditContexts = F.Surface->Contexts;
			SendMessageW(Text.GetHandle(), WM_CONTEXTMENU, reinterpret_cast<WPARAM>(Text.GetHandle()), MAKELPARAM(-1, -1));
			CHECK(F.Surface->Contexts == EditContexts + 1 && F.Surface->Last.Target.Get() == &Text);
			F.Surface->BeginCapture();
			CHECK(GetCapture() == F.Surface->GetHandle());
			const auto PositionGeneration = F.Surface->GetViewGeneration();
			WINDOWPOS Position{ Text.GetHandle(), nullptr, 420, 180, 180, 26, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE };
			SendMessageW(Text.GetHandle(), WM_WINDOWPOSCHANGING, 0, reinterpret_cast<LPARAM>(&Position));
			CHECK(F.Surface->GetViewGeneration() == PositionGeneration + 1 && F.Surface->IsViewActive() && GetCapture() == nullptr);
			const auto Focus = GetFocus();
			CHECK(!IsWindowVisible(F.Surface->GetHandle()));
			SendMessageW(Text.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 6));
			CHECK(F.Surface->Last.Kind == TDesignInputKind::PointerDown && F.Surface->Last.Target.Get() == &Text && GetFocus() == Focus &&
				Text.GetEditText() == L"Design text" && EditCalls == 0);
			SendMessageW(Text.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(5, 6));
			SendMessageW(F.Button->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(5, 6));
			CHECK(F.Surface->Last.Kind == TDesignInputKind::PointerDown && GetFocus() == Focus);
			CHECK(!(SendMessageW(F.Button->GetHandle(), BM_GETSTATE, 0, 0) & BST_PUSHED));
			SendMessageW(F.Button->GetHandle(), BM_CLICK, 0, 0);
			SendMessageW(F.Panel->GetHandle(), WM_COMMAND, MAKEWPARAM(0, BN_CLICKED), reinterpret_cast<LPARAM>(F.Button->GetHandle()));
			CHECK(F.DesignCalls == 0);
			const auto Contexts = F.Surface->Contexts;
			SendMessageW(F.Button->GetHandle(), WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(5, 6));
			SendMessageW(F.Button->GetHandle(), WM_RBUTTONUP, 0, MAKELPARAM(5, 6));
			POINT ContextPoint{ 5, 6 };
			CHECK(ClientToScreen(F.Button->GetHandle(), &ContextPoint));
			CHECK(F.Surface->Contexts == Contexts + 1 && F.Surface->Last.Kind == TDesignInputKind::ContextMenu &&
				F.Surface->Last.ScreenPosition.X == ContextPoint.x && F.Surface->Last.ScreenPosition.Y == ContextPoint.y);
			SetFocus(F.Button->GetHandle());
			CHECK(GetFocus() == F.Button->GetHandle());
			auto Before = Rectangle(F.Root->GetHandle());
			SendMessageW(F.Root->GetHandle(), WM_NCLBUTTONDOWN, HTCAPTION, MAKELPARAM(Before.left + 20, Before.top + 10));
			SendMessageW(F.Root->GetHandle(), WM_SYSCOMMAND, SC_CLOSE, 0);
			SendMessageW(F.Root->GetHandle(), WM_CLOSE, 0, 0);
			const auto After = Rectangle(F.Root->GetHandle());
			CHECK(EqualRect(&Before, &After));
			unsigned TabRequests = 0;
			F.Surface->Action = [&](const TDesignInput& Value)
			{
				if (Value.Kind == TDesignInputKind::KeyDown && Value.Key == VK_TAB)
				{
					++TabRequests;
					SetFocus(Edit);
				}
			};
			for (const WPARAM Key : { VK_SPACE, VK_RETURN, VK_DELETE, VK_ESCAPE, VK_TAB })
			{
				CHECK(PostMessageW(F.Surface->GetHandle(), WM_KEYDOWN, Key, 0));
				CHECK(PostMessageW(F.Surface->GetHandle(), WM_KEYUP, Key, 0));
			}
			CHECK(PostMessageW(F.Surface->GetHandle(), WM_CHAR, L'x', 0));
			CHECK(PostMessageW(F.Button->GetHandle(), WM_SYSKEYDOWN, VK_RETURN, 0));
			CHECK(PostMessageW(F.Button->GetHandle(), WM_SYSCHAR, L'x', 0));
			CHECK(PostMessageW(Edit, WM_CHAR, L'A', 0));
			CHECK(PostMessageW(Edit, WM_CHAR, L'B', 0));
			F.Finish->GetOnClick().BindRuntime(*F.Shell,
				[&](TComponent&)
				{
					wchar_t Text[16]{};
					GetWindowTextW(Edit, Text, 16);
					CHECK(std::wstring_view(Text) == L"AB");
					CHECK(TabRequests == 1 && F.Surface->Keys == 6 && Default.Calls == 1 && F.DesignCalls == 0);
					CHECK(DestroyWindow(Edit) && DestroyWindow(DefaultButton));
					F.Shell->Close();
				});
			CHECK(PostMessageW(F.Finish->GetHandle(), BM_CLICK, 0, 0));
			CHECK(F.Application.Run(*F.Shell) == 0 && !F.Application.GetLastException());
		}

		TFixture* CurrentFixture = nullptr;
		unsigned RetrievedHooks = 0;

		void QueueDetach()
		{
			CurrentFixture->Surface->Detach();
		}

		void RetrievedRefresh()
		{
			++RetrievedHooks;
			auto& Surface = *CurrentFixture->Surface;
			const auto Before = Surface.Inputs;
			CHECK(!Detail::TDesignTestAccess::StaleRetrieved(Surface));
			CHECK(Surface.Inputs == Before);
			Surface.RefreshView();
			const auto Retired = Surface.Inputs;
			CHECK(Detail::TDesignTestAccess::StaleRetrieved(Surface));
			CHECK(Surface.Inputs == Retired);
		}

		bool SentDetached = false;

		struct TSentMessageDiagnostics
		{
			struct TEntry
			{
				char Code = 0;
				DWORD Thread = 0;
				ULONGLONG Tick = 0;
			};

			std::array<TEntry, 16> Entries{};
			std::atomic<unsigned> Count{ 0 };

			void Record(char Code) noexcept
			{
				const auto Index = Count.fetch_add(1, std::memory_order_relaxed);
				if (Index < Entries.size())
				{
					Entries[Index] = { Code, GetCurrentThreadId(), GetTickCount64() };
				}
			}
		} SentDiagnostics;

		struct TQueuedSentMessage
		{
			HANDLE Queued = CreateEventW(nullptr, TRUE, FALSE, nullptr);
			std::atomic<bool> Submitted{ false };
			bool Completed = false;
			LRESULT Result = 1;

			TQueuedSentMessage()
			{
				if (!Queued)
					throw std::system_error(GetLastError(), std::system_category(), "CreateEvent sent message");
			}

			~TQueuedSentMessage()
			{
				if (!CloseHandle(Queued))
					std::terminate();
			}

			static void CALLBACK Finished(HWND, UINT, ULONG_PTR Data, LRESULT Result) noexcept
			{
				auto& Self = *reinterpret_cast<TQueuedSentMessage*>(Data);
				Self.Result = Result;
				Self.Completed = true;
				SentDiagnostics.Record('E');
			}

			bool Send(HWND Canvas, UINT Message, DWORD& Error)
			{
				MSG Pending{};
				PeekMessageW(&Pending, nullptr, 0, 0, PM_NOREMOVE);
				SetLastError(ERROR_SUCCESS);
				const bool Accepted = SendMessageCallbackW(Canvas, Message, 0, 0, Finished, reinterpret_cast<ULONG_PTR>(this)) != FALSE;
				Error = Accepted ? ERROR_SUCCESS : GetLastError();
				Submitted.store(Accepted, std::memory_order_release);
				SentDiagnostics.Record('Q');
				if (!SetEvent(Queued))
				{
					Error = GetLastError();
					return false;
				}
				if (!Accepted)
					return false;
				const auto Deadline = GetTickCount64() + 3000;
				while (!Completed)
				{
					const auto Now = GetTickCount64();
					if (Now >= Deadline)
					{
						Error = ERROR_TIMEOUT;
						return false;
					}
					const auto Wait = MsgWaitForMultipleObjectsEx(0, nullptr, static_cast<DWORD>(Deadline - Now), QS_ALLINPUT, MWMO_INPUTAVAILABLE);
					if (Wait == WAIT_TIMEOUT)
					{
						Error = ERROR_TIMEOUT;
						return false;
					}
					if (Wait == WAIT_FAILED)
					{
						Error = GetLastError();
						return false;
					}
					while (PeekMessageW(&Pending, nullptr, 0, 0, PM_REMOVE))
					{
						TranslateMessage(&Pending);
						DispatchMessageW(&Pending);
					}
				}
				return Result == 0;
			}
		};

		TQueuedSentMessage* PendingSent = nullptr;
		constexpr UINT QueueMessage = WM_APP + 89;

		LRESULT CALLBACK SentDetach(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR)
		{
			if (Message == QueueMessage)
			{
				SentDiagnostics.Record('C');
				CurrentFixture->Surface->Detach();
				SentDetached = true;
				SentDiagnostics.Record('D');
				return 0;
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, SentDetach, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		void WaitSentQueue()
		{
			SentDiagnostics.Record('W');
			CHECK(WaitForSingleObject(PendingSent->Queued, 2000) == WAIT_OBJECT_0);
			CHECK(PendingSent->Submitted.load(std::memory_order_acquire));
			CHECK(HIWORD(GetQueueStatus(QS_SENDMESSAGE)) & QS_SENDMESSAGE);
			SentDiagnostics.Record('A');
		}

		void Reentrant()
		{
			for (int Case = 0; Case < 6; ++Case)
			{
				TFixture F;
				F.Attach();
				TComponentRef<TSurface> Surface(*F.Surface);
				F.Surface->Action = [&](const TDesignInput& Value)
				{
					if (Value.Kind != TDesignInputKind::PointerDown)
					{
						return;
					}
					if (Case == 0)
					{
						F.Surface->Detach();
					}
					if (Case == 1)
					{
						F.Surface->SuspendView();
						F.Surface->RefreshView();
					}
					if (Case == 2)
					{
						F.Root.reset();
					}
					if (Case == 3)
					{
						F.Shell->Erase(*F.Surface);
					}
					if (Case == 4)
					{
						F.Shell.reset();
					}
					if (Case == 5)
					{
						const auto OldGeneration = F.Surface->GetViewGeneration();
						F.Surface->Detach();
						F.Root.reset();
						F.Root = MakeComponent<TForm>(TConstructionContext(F.Ui, TConstructionMode::Design()));
						F.Surface->Attach(*F.Root);
						F.Surface->RefreshView();
						CHECK(F.Surface->GetViewGeneration() > OldGeneration);
					}
				};
				SendMessageW(F.Button->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, 0);
				CHECK(!F.Application.GetLastException());
				CHECK(Case != 0 || !F.Surface->GetAttachedForm());
				CHECK(Case != 1 || F.Surface->IsViewActive());
				CHECK(Case != 2 || !F.Surface->GetAttachedForm());
				CHECK(Case < 3 || Case == 5 || !Surface);
				CHECK(Case != 5 || F.Surface->IsViewActive());
			}
			{
				TFixture F("Design input failure");
				F.Attach();
				F.Surface->Action = [&](const TDesignInput& Input)
				{
					if (Input.Kind == TDesignInputKind::PointerDown)
					{
						F.Surface->BeginCapture();
					}
					throw std::runtime_error("Design input failure");
				};
				CHECK(PostMessageW(F.Button->GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, 0));
				CHECK(F.Application.Run(*F.Shell) == 1 && F.Application.GetLastException());
				CHECK(!F.Root->HandleAllocated() && F.Surface->Cancels == 1 && GetCapture() == nullptr);
			}
			for (const UINT Message : { WM_KEYDOWN, LB_SETCURSEL })
			{
				TFixture F;
				auto& List = F.Root->Create<TListBox>();
				List.Parent = F.Root.get();
				List.SetItems(std::array<std::wstring_view, 2>{ L"first", L"second" }, 1);
				F.Attach();
				CurrentFixture = &F;
				RetrievedHooks = 0;
				TListSiblingTraffic Siblings;
				if (Message == LB_SETCURSEL)
				{
					CHECK(SetWindowSubclass(F.Button->GetHandle(), TListSiblingTraffic::Procedure, 0x7C, reinterpret_cast<DWORD_PTR>(&Siblings)));
					CHECK(SetWindowSubclass(F.Surface->GetHandle(), TListSiblingTraffic::Procedure, 0x7C, reinterpret_cast<DWORD_PTR>(&Siblings)));
					CHECK(PostMessageW(F.Button->GetHandle(), LB_SETCURSEL, 13, 0));
					CHECK(PostMessageW(F.Surface->GetHandle(), LB_SETCURSEL, 17, 0));
				}
				const auto Target = Message == LB_SETCURSEL ? List.GetHandle() : F.Button->GetHandle();
				CHECK(PostMessageW(Target, Message, Message == LB_SETCURSEL ? 0 : VK_SPACE, 0));
				Detail::TDesignTestAccess::AfterRetrieve(RetrievedRefresh);
				F.EndRun();
				CHECK(F.Application.Run(*F.Shell) == 0);
				CHECK(F.Surface->Keys == 0 && F.DesignCalls == 0 && !F.Application.GetLastException());
				CHECK(RetrievedHooks == 1);
				CHECK(List.GetSelectedIndex() == 1 && List.GetCurrentIndex() == 1);
				if (Message == LB_SETCURSEL)
					CHECK(Siblings.Calls == 2);
				CurrentFixture = nullptr;
			}
			{
				TFixture F;
				F.Attach();
				CurrentFixture = &F;
				SentDetached = false;
				const HWND Canvas = F.Surface->GetHandle();
				CHECK(SetWindowSubclass(Canvas, SentDetach, 57, 0));
				bool Sent = false;
				DWORD SenderError = 0, SenderThread = 0;
				ULONGLONG SenderElapsed = 0;
				SentDiagnostics.Count.store(0, std::memory_order_relaxed);
				TQueuedSentMessage Subject;
				PendingSent = &Subject;
				std::thread Sender(
					[&]
					{
						SenderThread = GetCurrentThreadId();
						SentDiagnostics.Record('B');
						const auto Start = GetTickCount64();
						SetLastError(ERROR_SUCCESS);
						Sent = Subject.Send(Canvas, QueueMessage, SenderError);
						SenderElapsed = GetTickCount64() - Start;
						SentDiagnostics.Record('S');
					});
				Detail::TDesignTestAccess::BeforeQueue(WaitSentQueue);
				SentDiagnostics.Record('R');
				F.Surface->SuspendView();
				SentDiagnostics.Record('T');
				Sender.join();
				PendingSent = nullptr;
				std::printf("Sent-message diagnostic: Sent=%d Detached=%d attached=%d root_handle=%d "
							"sender_error=%lu elapsed_ms=%llu sender_thread=%lu UI_thread=%lu\n",
					Sent, SentDetached, static_cast<bool>(F.Surface->GetAttachedForm()), F.Root->HandleAllocated(), SenderError,
					static_cast<unsigned long long>(SenderElapsed), SenderThread, GetCurrentThreadId());
				const auto Count =
					std::min<unsigned>(SentDiagnostics.Count.load(std::memory_order_relaxed), static_cast<unsigned>(SentDiagnostics.Entries.size()));
				for (unsigned Index = 0; Index < Count; ++Index)
				{
					const auto& Entry = SentDiagnostics.Entries[Index];
					std::printf("Sent-message order %u: %c thread=%lu tick=%llu\n", Index, Entry.Code, Entry.Thread,
						static_cast<unsigned long long>(Entry.Tick));
				}
				CHECK(Sent && SentDetached && !F.Surface->GetAttachedForm() && !F.Root->HandleAllocated());
				CHECK(!F.Application.GetLastException());
				RemoveWindowSubclass(Canvas, SentDetach, 57);
				CurrentFixture = nullptr;
			}
			{
				TFixture F;
				F.Attach();
				F.Surface->BeginCapture();
				F.Surface->Action = [&](const TDesignInput& Input)
				{
					if (Input.Kind == TDesignInputKind::Cancel)
					{
						F.Surface->RefreshView();
					}
				};
				CHECK(Throws<std::logic_error>(
					[&]
					{
						F.Surface->RefreshView();
					}));
				CHECK(F.Surface->IsViewActive() && !F.Application.GetLastException());
				SendMessageW(F.Button->GetHandle(), WM_KEYDOWN, VK_DELETE, 0);
				CHECK(F.Surface->Keys == 1);
			}
			{
				TFixture F;
				F.Attach();
				CurrentFixture = &F;
				F.Surface->BeginCapture();
				for (int Index = 0; Index < 5; ++Index)
				{
					CHECK(PostMessageW(F.Button->GetHandle(), WM_KEYDOWN, VK_SPACE, 0));
					CHECK(PostMessageW(F.Button->GetHandle(), BM_CLICK, 0, 0));
				}
				const HWND OldButton = F.Button->GetHandle();
				Detail::TDesignTestAccess::BeforeQueue(QueueDetach);
				F.Surface->SuspendView();
				CHECK(!F.Surface->GetAttachedForm() && !F.Root->HandleAllocated());
				MSG Queued{};
				CHECK(!PeekMessageW(&Queued, OldButton, WM_KEYDOWN, WM_KEYDOWN, PM_REMOVE));
				CHECK(!PeekMessageW(&Queued, OldButton, BM_CLICK, BM_CLICK, PM_REMOVE));
				F.Attach();
				CHECK(F.Surface->IsViewActive());
				CurrentFixture = nullptr;
			}
		}

		constexpr UINT UnrelatedTraffic = WM_APP + 91;
		constexpr UINT RetirementFinish = WM_APP + 92;

		struct TRetirementProbe
		{
			TFixture& Fixture;
			HWND Inspector = nullptr;
			unsigned ShellMessages = 0, FreshMoves = 0, StalePointers = 0, Deletes = 0;
			unsigned ExpectedKeys = 1, ExpectedCancels = 1;
			bool CheckInspector = true;
		};

		LRESULT CALLBACK RetirementShell(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Probe = *reinterpret_cast<TRetirementProbe*>(Data);
			if (Message == UnrelatedTraffic)
			{
				++Probe.ShellMessages;
				return 0;
			}
			if (Message == RetirementFinish)
			{
				auto& F = Probe.Fixture;
				CHECK(F.Surface->Keys == Probe.ExpectedKeys && Probe.FreshMoves == 1 && Probe.StalePointers == 0);
				CHECK(Probe.Deletes == Probe.ExpectedKeys);
				CHECK(F.Surface->Cancels == Probe.ExpectedCancels && GetCapture() == F.Surface->GetHandle());
				if (Probe.CheckInspector)
				{
					wchar_t Text[16]{};
					GetWindowTextW(Probe.Inspector, Text, 16);
					CHECK(std::wstring_view(Text) == L"ABC" && Probe.ShellMessages == 1);
					CHECK(DestroyWindow(Probe.Inspector));
				}
				F.Surface->EndCapture();
				F.Shell->Close();
				return 0;
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, RetirementShell, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		void Transition(TFixture& F, int Case)
		{
			if (Case == 0)
			{
				F.Surface->RefreshView();
			}
			if (Case == 1)
			{
				F.Surface->SuspendView();
				F.Surface->RefreshView();
			}
			if (Case == 2)
			{
				F.Surface->Detach();
				F.Surface->Attach(*F.Root);
				F.Surface->RefreshView();
			}
			if (Case == 3)
			{
				F.Surface->Detach();
				F.Root.reset();
				F.Root = MakeComponent<TForm>(TConstructionContext(F.Ui, TConstructionMode::Design()));
				F.Surface->Attach(*F.Root);
				F.Surface->RefreshView();
			}
		}

		void RetrievedCanvasCapture()
		{
			++RetrievedHooks;
			auto& F = *CurrentFixture;
			F.Surface->RefreshView();
			F.Surface->BeginCapture();
			CHECK(PostMessageW(F.Surface->GetHandle(), WM_MOUSEMOVE, 0, MAKELPARAM(777, 888)));
			CHECK(PostMessageW(F.Shell->GetHandle(), RetirementFinish, 0, 0));
		}

		void Retirement()
		{
			for (int Case = 0; Case < 4; ++Case)
			{
				TFixture F;
				F.Attach();
				TRetirementProbe Probe{ F };
				CHECK(SetWindowSubclass(F.Shell->GetHandle(), RetirementShell, 83, reinterpret_cast<DWORD_PTR>(&Probe)));
				Probe.Inspector =
					CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE, 850, 90, 180, 30, F.Shell->GetHandle(), nullptr, nullptr, nullptr);
				CHECK(Probe.Inspector);
				F.Surface->Action = [&](const TDesignInput& Input)
				{
					if (Input.Kind == TDesignInputKind::KeyDown && Input.Key == VK_DELETE)
					{
						++Probe.Deletes;
					}
					if (Input.Kind == TDesignInputKind::PointerDown && Input.SurfacePosition.X == F.Surface->SurfacePixelsToLogical({ 111, 222 }).X)
					{
						++Probe.StalePointers;
					}
					if (Input.Kind == TDesignInputKind::PointerMove && Input.SurfacePosition.X == F.Surface->SurfacePixelsToLogical({ 777, 0 }).X)
					{
						++Probe.FreshMoves;
					}
				};
				const HWND Canvas = F.Surface->GetHandle();
				SetFocus(Canvas);
				F.Surface->BeginCapture();
				const std::array<UINT, 16> Stale{ WM_KEYDOWN, WM_KEYUP, WM_CHAR, WM_DEADCHAR, WM_SYSKEYDOWN, WM_SYSKEYUP, WM_SYSCHAR, WM_SYSDEADCHAR,
					WM_LBUTTONDOWN, WM_LBUTTONUP, WM_MOUSEMOVE, WM_MOUSEWHEEL, WM_NCLBUTTONDOWN, WM_CAPTURECHANGED, WM_CANCELMODE, WM_KILLFOCUS };
				for (const UINT Message : Stale)
				{
					CHECK(PostMessageW(Canvas, Message, VK_DELETE, MAKELPARAM(111, 222)));
				}
				CHECK(PostMessageW(Probe.Inspector, WM_CHAR, L'A', 0));
				CHECK(PostMessageW(Probe.Inspector, WM_CHAR, L'B', 0));
				CHECK(PostMessageW(F.Shell->GetHandle(), UnrelatedTraffic, 0, 0));
				const auto OldGeneration = F.Surface->GetViewGeneration();
				Transition(F, Case);
				CHECK(F.Surface->IsViewActive() && F.Surface->GetViewGeneration() > OldGeneration);
				for (const UINT Message : Stale)
				{
					MSG Queued{};
					unsigned Removed = 0;
					bool StaleSurvived = false;
					// Inspect every matching item: the Canvas filter includes descendants.
					// Only system-generated live input is removed before the fresh-input phase.
					while (PeekMessageW(&Queued, Canvas, Message, Message, PM_REMOVE))
					{
						StaleSurvived = StaleSurvived ||
							(Queued.hwnd == Canvas && Queued.message == Message && Queued.wParam == VK_DELETE &&
								Queued.lParam == MAKELPARAM(111, 222));
						++Removed;
					}
					CHECK(!StaleSurvived);
					std::printf("Retirement case=%d message=%04x inspected=%u stale_survived=%d\n", Case, Message, Removed, StaleSurvived);
				}
				F.Surface->BeginCapture();
				CHECK(PostMessageW(Canvas, WM_KEYDOWN, VK_DELETE, 0));
				CHECK(PostMessageW(Canvas, WM_KEYUP, VK_DELETE, 0));
				CHECK(PostMessageW(Canvas, WM_CHAR, L'x', 0));
				CHECK(PostMessageW(Canvas, WM_MOUSEMOVE, 0, MAKELPARAM(777, 888)));
				CHECK(PostMessageW(Probe.Inspector, WM_CHAR, L'C', 0));
				CHECK(PostMessageW(F.Shell->GetHandle(), RetirementFinish, 0, 0));
				CHECK(F.Application.Run(*F.Shell) == 0 && !F.Application.GetLastException());
				F.Surface->Action = {};
			}
			// WM_QUIT is thread shutdown, even when retrieved by an HWND/range-filtered drain.
			for (int Case = 0; Case < 4; ++Case)
			{
				TFixture F;
				auto& List = F.Root->Create<TListBox>();
				List.Parent = F.Root.get();
				List.SetItems(std::array<std::wstring_view, 2>{ L"one", L"two" }, 1);
				for (const auto Style : { TComboBoxStyle::DropDownList, TComboBoxStyle::DropDown })
				{
					auto& Combo = F.Root->Create<TComboBox>();
					Combo.Parent = F.Root.get();
					Combo.SetStyle(Style);
					Combo.SetGeometry(Dcl::TChildGeometry{ { 420, 200 + static_cast<int>(Style) * 40 }, 180, std::nullopt });
					Combo.SetItems(std::array<std::wstring_view, 2>{ L"one", L"two" }, 1);
				}
				F.Attach();
				F.Surface->BeginCapture();
				const int Code = Case % 2 ? -31 : 73;
				if (Case % 2)
				{
					// A real queued quit must also survive an HWND/range-filtered removal.
					CHECK(PostThreadMessageW(GetCurrentThreadId(), WM_QUIT, static_cast<WPARAM>(Code), 0));
				}
				else
				{
					PostQuitMessage(Code);
				}
				Transition(F, Case);
				MSG Quit{};
				CHECK(F.Application.Run(*F.Shell) == Code && !F.Application.GetLastException());
				CHECK(!PeekMessageW(&Quit, nullptr, WM_QUIT, WM_QUIT, PM_NOREMOVE));
			}
			{
				TFixture F;
				F.Attach();
				CurrentFixture = &F;
				RetrievedHooks = 0;
				TRetirementProbe Probe{ F };
				Probe.CheckInspector = false;
				Probe.ExpectedKeys = 0;
				CHECK(SetWindowSubclass(F.Shell->GetHandle(), RetirementShell, 83, reinterpret_cast<DWORD_PTR>(&Probe)));
				F.Surface->Action = [&](const TDesignInput& Input)
				{
					if (Input.Kind == TDesignInputKind::PointerMove && Input.SurfacePosition.X == F.Surface->SurfacePixelsToLogical({ 777, 0 }).X)
					{
						++Probe.FreshMoves;
					}
				};
				SetFocus(F.Surface->GetHandle());
				F.Surface->BeginCapture();
				CHECK(PostMessageW(F.Surface->GetHandle(), WM_CAPTURECHANGED, 0, 0));
				Detail::TDesignTestAccess::AfterRetrieve(RetrievedCanvasCapture);
				CHECK(F.Application.Run(*F.Shell) == 0 && !F.Application.GetLastException());
				CHECK(RetrievedHooks == 1);
				CurrentFixture = nullptr;
				F.Surface->Action = {};
			}
			{
				TFixture F;
				F.Attach();
				F.Surface->BeginCapture();
				F.Surface->Action = [&](const TDesignInput& Input)
				{
					if (Input.Kind == TDesignInputKind::Cancel)
					{
						F.Surface->RefreshView();
						CHECK(PostMessageW(F.Surface->GetHandle(), WM_KEYDOWN, VK_SPACE, 0));
					}
				};
				CHECK(PostMessageW(F.Surface->GetHandle(), WM_KEYDOWN, VK_DELETE, 0));
				CHECK(Throws<std::logic_error>(
					[&]
					{
						F.Surface->RefreshView();
					}));
				F.EndRun();
				CHECK(F.Application.Run(*F.Shell) == 0 && F.Surface->Keys == 1 && !F.Application.GetLastException());
			}
		}

		void Failure()
		{
			TFixture F;
			Detail::TDesignTestAccess::Fail(Detail::TDesignFault::Interception);
			CHECK(Throws<std::system_error>(
				[&]
				{
					F.Surface->Attach(*F.Root);
				}));
			CHECK(!F.Surface->GetAttachedForm() && !F.Root->HandleAllocated() && !F.Application.GetLastException());
			F.Surface->Attach(*F.Root);
			for (int Index = 0; Index < 3; ++Index)
			{
				Detail::TDesignTestAccess::Fail(Detail::TDesignFault::Create, Index);
				CHECK(Throws<std::system_error>(
					[&]
					{
						F.Surface->RefreshView();
					}));
				CHECK(!F.Surface->IsViewActive() && !F.Root->HandleAllocated() && !F.Panel->HandleAllocated() && !F.Button->HandleAllocated() &&
					F.Surface->GetAttachedForm());
				CHECK(!F.Application.GetLastException() && F.Shell->HandleAllocated());
				F.Surface->RefreshView();
				CHECK(F.Surface->IsViewActive());
			}
			Detail::TDesignTestAccess::Fail(Detail::TDesignFault::Subclass);
			CHECK(Throws<std::system_error>(
				[&]
				{
					F.Surface->RefreshView();
				}));
			CHECK(!F.Root->HandleAllocated() && !F.Button->HandleAllocated() && !F.Application.GetLastException());
			F.Surface->RefreshView();
			CHECK(F.Surface->IsViewActive());
			for (int Index = 0; Index < 2; ++Index)
			{
				Detail::TDesignTestAccess::Fail(Detail::TDesignFault::Association, Index);
				CHECK(Throws<std::system_error>(
					[&]
					{
						F.Surface->RefreshView();
					}));
				CHECK(!F.Root->HandleAllocated() && !F.Button->HandleAllocated() && !F.Application.GetLastException());
				F.Surface->RefreshView();
				CHECK(F.Surface->IsViewActive());
			}
			CHECK(DestroyWindow(F.Root->GetHandle()));
			CHECK(!F.Surface->IsViewActive() && !F.Root->HandleAllocated());
			F.Surface->RefreshView();
			CHECK(F.Surface->IsViewActive());
			F.Surface->BeginCapture();
			CHECK(DestroyWindow(F.Surface->GetHandle()));
			CHECK(!F.Surface->IsViewActive() && !F.Root->HandleAllocated());
			F.Surface->Realize();
			F.Surface->RefreshView();
			CHECK(F.Surface->IsViewActive());
			Detail::TDesignTestAccess::Generation(*F.Surface, UINT64_MAX);
			CHECK(Throws<std::overflow_error>(
				[&]
				{
					F.Surface->RefreshView();
				}));
			F.Surface->SuspendView();
			CHECK(!F.Surface->IsViewActive());
			F.Surface->Detach();
			CHECK(!F.Surface->GetAttachedForm());
			CHECK(Throws<std::overflow_error>(
				[&]
				{
					F.Surface->Attach(*F.Root);
				}));
			F.Shell->Erase(*F.Surface);
			F.Surface = &F.Shell->Create<TSurface>();
			F.Surface->Parent = F.Shell.get();
			F.Surface->Realize();
			F.Attach();
			F.EndRun();
			CHECK(F.Application.Run(*F.Shell) == 0 && !F.Application.GetLastException());
		}

		void LayoutWorkspaceOwnership()
		{
			TFixture F({}, true);
			F.Panel->Align = TAlign::Client;
			F.Button->Align = TAlign::Top;
			const auto Cycle = [&]
			{
				F.Surface->Attach(*F.Root);
				F.Surface->RefreshView();
				const auto ButtonWindow = F.Button->GetHandle();
				const auto Enabled = F.Button->GetLocalEnabled();
				const auto Caption = std::wstring(F.Button->GetLocalCaption());
				F.Button->Caption = L"Attached installed Button";
				F.Button->Enabled = false;
				const auto Installed = Detail::NativeAccessibleButtonRead(*F.Button);
				CHECK(F.Surface->GetAttachedForm().Get() == F.Root.get() && F.Button->GetMode() == TCreationMode::Design);
				CHECK(!F.Button->GetEnabled() && !Installed.Enabled && IsWindowEnabled(ButtonWindow));
				CHECK(Installed.Caption == L"Attached installed Button" && F.Button->GetHandle() == ButtonWindow);
				std::printf("ACTION_PLAIN_ATTACHED mode=1 attached=1 semantic=%d bridge=%d native=%d caption=1 same_hwnd=1%c", F.Button->GetEnabled(),
					Installed.Enabled, IsWindowEnabled(ButtonWindow), 10);
				F.Button->Enabled = Enabled;
				F.Button->Caption = Caption;

				std::array Work{ Detail::TLayoutTestAccess::Workspaces(*F.Root), Detail::TLayoutTestAccess::Workspaces(*F.Panel),
					Detail::TLayoutTestAccess::Workspaces(*F.Button) };
				for (const auto& W : Work)
					CHECK(!W.first.expired() && !W.second.expired());
				const auto Generation = F.Surface->GetViewGeneration();
				F.Surface->RefreshView();
				for (const auto& W : Work)
					CHECK(W.first.expired() && W.second.expired());
				CHECK(F.Surface->GetViewGeneration() > Generation && F.Root->HandleAllocated() && F.Panel->HandleAllocated() &&
					F.Button->HandleAllocated());
				CHECK(GetParent(F.Button->GetHandle()) == F.Panel->GetHandle() &&
					F.Button->GetNativeBounds().value().Width == F.Panel->GetNativeBounds().value().Width);
				const auto Current = Detail::TLayoutTestAccess::Workspaces(*F.Root);
				F.Surface->Detach();
				CHECK(!F.Root->HandleAllocated() && !F.Panel->HandleAllocated() && !F.Button->HandleAllocated());
				CHECK(!Current.first.expired() && !Current.second.expired());
			};
			Cycle();
			const auto Gdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS), User = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
			for (unsigned I = 0; I < 4; ++I)
			{
				Cycle();
				CHECK(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) == Gdi && GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS) == User);
			}
			const auto Last = Detail::TLayoutTestAccess::Workspaces(*F.Root);
			F.Root.reset();
			F.Panel = nullptr;
			F.Button = nullptr;
			CHECK(Last.first.expired() && Last.second.expired() && !F.Application.GetLastException());
			std::printf(
				"7K_WORKSPACE_OWNERSHIP replacements_expire=1 retained_on_detach=1 expired_on_disposal=1 paired_gdi_user_cycles=4 hwnd_parent_recreate=1 hidden=1\n");
		}

		class TPreparationColorProbe final : public TLabel
		{
		public:
			explicit TPreparationColorProbe(TConstructionKey Key)
				: TLabel(Key)
			{
			}

			mutable std::function<void()> Read;

		protected:
			std::optional<TContentColorDefaults> GetContentColorDefaults() const override
			{
				if (auto Call = std::exchange(Read, {}))
					Call();
				return TLabel::GetContentColorDefaults();
			}
		};

		void PreparationCurrentness()
		{
			TFixture F;
			auto& Images = F.Root->Create<TImageList>(TPixelSize{ 16, 16 });
			auto& Toolbar = F.Root->Create<TToolBar>();
			Toolbar.Parent = F.Root.get();
			Toolbar.SetImages(TComponentRef<TImageList>(Images));
			auto& Item = Toolbar.AddItem(TToolBarButtonStyle::Push);
			Item.SetLocalCaption(L"Before");
			auto& Probe = F.Root->Create<TPreparationColorProbe>();
			Probe.Parent = F.Root.get();
			F.Attach();
			const auto Generation = F.Surface->GetViewGeneration();
			const auto RootWindow = F.Root->GetHandle(), ToolbarWindow = Toolbar.GetHandle();
			unsigned Changed = 0;
			Probe.Read = [&]
			{
				++Changed;
				Item.SetLocalCaption(L"Changed while preparing");
			};
			bool Refused = false;
			try
			{
				F.Surface->RefreshView();
			}
			catch (const std::logic_error& Error)
			{
				Refused = std::string_view(Error.what()) == "Design presentation source changed during preparation.";
			}
			CHECK(Changed == 1 && Refused);
			CHECK(F.Surface->IsViewActive() && F.Surface->GetViewGeneration() == Generation);
			CHECK(F.Root->GetHandle() == RootWindow && Toolbar.GetHandle() == ToolbarWindow);
			CHECK(Item.GetLocalCaption() == L"Changed while preparing" && !F.Application.GetLastException());
			F.Surface->RefreshView();
			CHECK(F.Surface->IsViewActive() && F.Surface->GetViewGeneration() == Generation + 1);
			std::puts("DESIGN_PREPARATION_CURRENTNESS late_source_change=refused old_view_preserved=1 app_change_preserved=1 fresh_refresh=1");
		}

	}

	int Entry(int Argc, char* Argv[])
	{
		if (Argc != 2)
		{
			return 2;
		}
		const std::string_view Scenario = Argv[1];

		Run(Argv[1],
			[&]
			{
				if (Scenario == "geometry")
				{
					GeometryBase();
					MenuGeometryCoverage();
				}
				else if (Scenario == "admission")
				{
					Admission();
				}
				else if (Scenario == "lifecycle")
				{
					Lifecycle();
				}
				else if (Scenario == "input")
				{
					Input();
					OwnerHitPart();
				}
				else if (Scenario == "reentrant")
				{
					Reentrant();
				}
				else if (Scenario == "failure")
				{
					Failure();
					LayoutWorkspaceOwnership();
					PreparationCurrentness();
				}

				else if (Scenario == "retirement")
				{
					Retirement();
				}
				else
				{
					throw std::runtime_error("unknown scenario");
				}
			});
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::Surface
