#include "native_fixture.hpp"
#include "native_geometry_units.hpp"
#include <dcl/windows_design.hpp>
#include "../src/platform/windows/design_test_access.hpp"
#include "test_support.hpp"
#include "window_image.hpp"
#include <array>
#include <climits>
#include <functional>
#include <system_error>
#include <commctrl.h>
#include <dwmapi.h>

namespace DclTests::Adornment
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

			using TDesignSurface::SetAdornment;
			unsigned Pointers = 0, Cancels = 0, Keys = 0;
			TDesignInput Last;
			std::function<void(const TDesignInput&)> Action;

		protected:
			void DesignInput(const TDesignInput& Input) override
			{
				Last = Input;
				if (Input.Kind == TDesignInputKind::Cancel)
				{
					++Cancels;
				}
				else if (Input.Kind == TDesignInputKind::KeyDown)
				{
					++Keys;
				}
				else
				{
					++Pointers;
				}
				auto Call = Action;
				if (Call)
				{
					Call(Input);
				}
			}
		};

		constexpr COLORREF Pink = RGB(255, 0, 255), Blue = RGB(0, 70, 255);
		const std::array<Detail::TDesignAdornmentCell, 4> Outline{ { { { 40, 40, 100, 5 }, { 0, 0 }, Pink, {} },
			{ { 40, 45, 5, 65 }, { 0, 0 }, Pink, {} }, { { 135, 45, 5, 65 }, { 0, 0 }, Pink, {} }, { { 40, 110, 100, 5 }, { 0, 0 }, Pink, {} } } };
		const std::array<Detail::TDesignAdornmentCell, 1> Other{ { { { 200, 140, 20, 20 }, { 0, 0 }, Blue, {} } } };

		struct TFixture
		{
			struct TFixtureTag
			{
			};

			TNativeFixtureLease<TFixtureTag, true> Lease;
			TUiContext& Ui = Lease.Ui();
			TApplication& Application = Lease.App();
			TComponentPtr<TForm>& Shell = Lease.Host();
			TSurface* Surface = &Shell->Create<TSurface>();
			TPanel* Ordinary = &Shell->Create<TPanel>();
			TButton* Sibling = &Shell->Create<TButton>();
			TComponentPtr<TForm> Root = MakeComponent<TForm>(TConstructionContext(Ui, TConstructionMode::Design()));
			TButton* Button = &Root->Create<TButton>();
			unsigned Calls = 0;

			TFixture()
			{
				Shell->SetGeometry(Dcl::TFormGeometry{ { 80, 80 }, { 900, 640 } });
				Surface->Parent = Shell.get();
				Surface->SetGeometry(Dcl::TChildGeometry{ { 20, 20 }, 500, 400 });
				Ordinary->Parent = Shell.get();
				Ordinary->SetGeometry(Dcl::TChildGeometry{ { 550, 100 }, 250, 200 });
				Sibling->Parent = Shell.get();
				Sibling->SetGeometry(Dcl::TChildGeometry{ { 550, 20 }, 130, 30 });
				Sibling->GetOnClick().BindRuntime(*Shell,
					[this](TComponent&)
					{
						++Calls;
					});
				Button->Parent = Root.get();
				Button->SetGeometry(Dcl::TChildGeometry{ { 25, 30 }, 90, 30 });
				ShowHost(*Shell);
				Surface->Attach(*Root);
				Surface->RefreshView();
			}

			HWND Plane()
			{
				return Detail::TDesignTestAccess::Plane(*Surface);
			}

			void Bind()
			{
				Surface->SetAdornment(Outline, TDesignAdornmentUpdate::Rebind);
			}

			void Finish()
			{
				CHECK(PostThreadMessageW(GetCurrentThreadId(), WM_QUIT, 0, 0));
			}
		};

		std::function<void()> HookAction;

		void Hook()
		{
			auto Call = HookAction;
			if (Call)
			{
				Call();
			}
		}

		TFixture* DialogFixture = nullptr;
		bool DialogRetired = false;

		LRESULT CALLBACK DialogRebind(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR)
		{
			if (Message == WM_GETDLGCODE && WParam == VK_RETURN && !DialogRetired)
			{
				DialogRetired = true;
				DialogFixture->Bind();
				SendMessageW(Window, WM_KEYDOWN, VK_SPACE, 0);
				SendMessageW(Window, WM_MOUSEMOVE, 0, MAKELPARAM(3, 4));
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, DialogRebind, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		void TranslateRetrieved()
		{
			MSG Message{};
			Message.hwnd = DialogFixture->Surface->GetHandle();
			Message.message = WM_KEYDOWN;
			Message.wParam = VK_RETURN;
			CHECK(IsDialogMessageW(DialogFixture->Shell->GetHandle(), &Message));
		}

		bool Contains(HWND Window, int X, int Y)
		{
			const HRGN Region = CreateRectRgn(0, 0, 0, 0);
			CHECK(Region && GetWindowRgn(Window, Region) != ERROR);
			const auto P = LogicalToPixels(TLogicalPoint{ X, Y }, TDpi(GetDpiForWindow(Window)));
			const bool Result = PtInRegion(Region, P.X, P.Y) != FALSE;
			std::printf("ADORN_REGION_POINT dpi=%u logical=%d,%d native=%d,%d contains=%d\n", GetDpiForWindow(Window), X, Y, P.X, P.Y, Result);
			CHECK(DeleteObject(Region));
			return Result;
		}

		POINT Screen(TFixture& F, POINT P)
		{
			CHECK(ClientToScreen(F.Surface->GetHandle(), &P));
			return P;
		}

		HWND CoveredWindow(TFixture& F, POINT P)
		{
			P = Screen(F, NativePoint(*F.Surface, { P.x, P.y }));
			return RootScopedHit(F.Shell->GetHandle(), P);
		}

		COLORREF Pixel(TFixture& F, POINT P, std::optional<COLORREF> Expected = {}, bool Equal = true)
		{
			P = Screen(F, NativePoint(*F.Surface, { P.x, P.y }));
			const std::array Subjects{ F.Plane(), F.Surface->GetHandle(), F.Root->GetHandle(), F.Button->GetHandle() };
			const TWindowImage Image(F.Shell->GetHandle(), Subjects);
			const auto Color = Expected ? Image.CheckedPixel(P, F.Plane() ? F.Plane() : F.Surface->GetHandle(), *Expected, "adornment", Equal)
										: Image.PixelAtScreen(P);
			std::printf("PIXEL x=%ld y=%ld color=%08lx shell=%p method=window_image\n", P.x, P.y, Color, F.Shell->GetHandle());
			return Color;
		}

		BOOL CALLBACK CountRole(HWND Window, LPARAM Data)
		{
			wchar_t Class[128]{};
			GetClassNameW(Window, Class, 128);
			if (std::wstring_view(Class) == L"Dcl.Native.DesignAdornment")
			{
				++*reinterpret_cast<unsigned*>(Data);
			}
			return TRUE;
		}

		BOOL CALLBACK CountThreadRoles(HWND Window, LPARAM Data)
		{
			CountRole(Window, Data);
			EnumChildWindows(Window, CountRole, Data);
			return TRUE;
		}

		unsigned RoleWindows()
		{
			unsigned Count = 0;
			CHECK(EnumThreadWindows(GetCurrentThreadId(), CountThreadRoles, reinterpret_cast<LPARAM>(&Count)));
			return Count;
		}

		void Geometry()
		{
			TFixture F;
			const auto Root = F.Root->GetHandle(), Button = F.Button->GetHandle();
			F.Bind();
			const HWND Plane = F.Plane();
			CHECK(Plane);
			const auto Style = GetWindowLongPtrW(Plane, GWL_STYLE);
			CHECK((Style & (WS_CHILD | WS_CLIPSIBLINGS)) == (WS_CHILD | WS_CLIPSIBLINGS));
			CHECK(!(Style & (WS_POPUP | WS_CAPTION | WS_BORDER | WS_TABSTOP)));
			CHECK(GetParent(Plane) == GetParent(F.Surface->GetHandle()));
			HWND Below = GetWindow(Plane, GW_HWNDNEXT);
			while (Below && Below != F.Surface->GetHandle())
			{
				Below = GetWindow(Below, GW_HWNDNEXT);
			}
			CHECK(Below == F.Surface->GetHandle());
			CHECK(GetWindowLongPtrW(F.Surface->GetHandle(), GWL_STYLE) & WS_CLIPSIBLINGS);
			CHECK(GetWindowLongPtrW(F.Ordinary->GetHandle(), GWL_STYLE) & WS_CLIPSIBLINGS);
			CHECK(F.Surface->GetControlCount() == 0 && GetParent(Root) == F.Surface->GetHandle());
			CHECK(F.Root->Owner == nullptr && F.Root->Parent == nullptr && F.Button->Parent == F.Root.get());
			CHECK(Contains(Plane, 42, 42) && !Contains(Plane, 60, 80));
			CHECK(CoveredWindow(F, { 42, 42 }) == Plane);
			CHECK(CoveredWindow(F, { 60, 80 }) != Plane);
			CHECK(CoveredWindow(F, { 560, 40 }) != Plane);
			CHECK(RedrawWindow(Plane, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW));
			CHECK(Pixel(F, { 42, 42 }, Pink) == Pink);
			CHECK(RedrawWindow(F.Surface->GetHandle(), nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW));
			CHECK(Pixel(F, { 42, 42 }, Pink) == Pink);
			auto Cells = Other;
			F.Surface->SetAdornment(Cells, TDesignAdornmentUpdate::Rebind);
			Cells[0] = { { 0, 0, 1, 1 }, Pink };
			CHECK(RedrawWindow(F.Plane(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW));
			CHECK(Pixel(F, { 205, 145 }, Blue) == Blue);
			CHECK(F.Root->GetHandle() == Root && F.Button->GetHandle() == Button);
			const std::array<Detail::TDesignAdornmentCell, 2> Extreme{ { { { 0, 0, INT_MAX, INT_MAX }, { 10 - INT_MAX, 10 - INT_MAX }, Pink, {} },
				{ { 0, 0, INT_MAX, INT_MAX }, { 490, 390 }, Blue, {} } } };
			F.Surface->SetAdornment(Extreme, TDesignAdornmentUpdate::Rebind);
			CHECK(Contains(F.Plane(), 0, 0) && Contains(F.Plane(), 499, 399));
			CHECK(!Contains(F.Plane(), 500, 399) && !Contains(F.Plane(), 499, 400));
			CHECK(!F.Application.GetLastException());
		}

		void Updates()
		{
			TFixture F;
			F.Bind();
			const auto Plane = F.Plane();
			SetFocus(F.Sibling->GetHandle());
			CHECK(GetFocus() == F.Sibling->GetHandle());
			ShowWindow(F.Surface->GetHandle(), SW_HIDE);
			const auto Active = GetActiveWindow(), Focus = GetFocus();
			CHECK(!IsWindowVisible(F.Surface->GetHandle()));
			SendMessageW(Plane, WM_SETFOCUS, 0, 0);
			CHECK(GetActiveWindow() == Active && GetFocus() == Focus);
			ShowWindow(F.Surface->GetHandle(), SW_SHOWNOACTIVATE);
			CHECK(IsWindowVisible(F.Surface->GetHandle()));
			const auto Generation = F.Surface->GetViewGeneration();
			const auto Root = F.Root->GetHandle();
			auto Bad = Other;
			Bad[0].LogicalBounds.Width = 0;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.Surface->SetAdornment(Bad, TDesignAdornmentUpdate::Rebind);
				}));
			Bad = Other;
			Bad[0].Color |= 0x01000000;
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.Surface->SetAdornment(Bad, TDesignAdornmentUpdate::Rebind);
				}));
			CHECK(Throws<std::logic_error>(
				[&]
				{
					F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Feedback);
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::RebindEmpty);
				}));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					F.Surface->SetAdornment(Other, static_cast<TDesignAdornmentUpdate>(4));
				}));
			CHECK(F.Plane() == Plane && F.Surface->GetViewGeneration() == Generation);
			F.Surface->BeginCapture();
			F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Feedback);
			CHECK(GetCapture() == F.Surface->GetHandle() && F.Surface->GetViewGeneration() == Generation);
			CHECK(F.Plane() == Plane && Contains(Plane, 205, 145) && !Contains(Plane, 42, 42));
			std::array<Detail::TDesignAdornmentCell, 129> Many{};
			Many.fill(Other[0]);
			F.Surface->SetAdornment(Many, TDesignAdornmentUpdate::Feedback);
			std::array<Detail::TProjectedAdornmentCell, 129> Readback{};
			CHECK(Detail::TDesignTestAccess::AdornmentCells(*F.Surface, Readback) == Many.size());
			CHECK(F.Plane() == Plane && GetCapture() == F.Surface->GetHandle() && F.Surface->GetViewGeneration() == Generation);
			for (const auto& Cell : Readback)
				CHECK((Cell.Bounds == LogicalToPixels(Other[0].LogicalBounds, F.Surface->GetWindowDpi().value())) && Cell.Color == Blue);
			F.Surface->SetAdornment({}, TDesignAdornmentUpdate::Feedback);
			CHECK(GetCapture() == F.Surface->GetHandle() && F.Plane() == Plane && !Contains(Plane, 205, 145));
			F.Surface->SetAdornment(Outline, TDesignAdornmentUpdate::Feedback);
			F.Surface->SetAdornment({}, TDesignAdornmentUpdate::Rebind);
			CHECK(!F.Plane() && GetCapture() != F.Surface->GetHandle() && F.Surface->Cancels == 1);
			CHECK(F.Surface->GetViewGeneration() == Generation + 1 && F.Root->GetHandle() == Root);
			F.Surface->BeginCapture();
			CHECK(Throws<std::logic_error>(
				[&]
				{
					F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Feedback);
				}));
			F.Surface->EndCapture();
			CHECK(F.Surface->Cancels == 1);
			F.Surface->SetGeometry(Dcl::TChildGeometry{ { 20, 20 }, 0, 0 });
			F.Surface->SetAdornment({}, TDesignAdornmentUpdate::RebindEmpty);
			CHECK(F.Plane() && !Contains(F.Plane(), 42, 42));
			CHECK(Detail::TDesignTestAccess::AdornmentCells(*F.Surface, {}) == 0);
			F.Surface->SuspendView();
			CHECK(!F.Plane() && !F.Root->HandleAllocated());
		}

		void Input()
		{
			TFixture F;
			F.Bind();
			const auto Plane = F.Plane();
			SendMessageW(Plane, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(42, 42));
			CHECK(F.Surface->Pointers == 1 && !F.Surface->Last.Target);
			CHECK(F.Surface->Last.SurfacePosition == F.Surface->SurfacePixelsToLogical({ 42, 42 }));
			POINT FormPixels{ 42, 42 };
			CHECK(MapWindowPoints(F.Surface->GetHandle(), F.Root->GetHandle(), &FormPixels, 1));
			CHECK(F.Surface->Last.FormPosition == PixelsToLogical(TPixelPoint{ FormPixels.x, FormPixels.y }, F.Root->GetWindowDpi().value()));
			CHECK(GetFocus() == F.Surface->GetHandle() && GetCapture() != Plane);
			SendMessageW(Plane, WM_KEYDOWN, VK_SPACE, 0);
			SendMessageW(Plane, WM_KEYUP, VK_SPACE, 0);
			SendMessageW(Plane, BM_CLICK, 0, 0);
			CHECK(F.Surface->Keys == 1 && F.Calls == 0);
			POINT Wheel = Screen(F, { -20, 500 });
			SendMessageW(Plane, WM_MOUSEWHEEL, MAKEWPARAM(0, 120), MAKELPARAM(Wheel.x, Wheel.y));
			CHECK(F.Surface->Last.WheelDelta == 120 && F.Surface->Last.SurfacePosition == F.Surface->SurfacePixelsToLogical({ -20, 500 }));
			F.Surface->BeginCapture();
			SendMessageW(F.Surface->GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(-40, 450));
			CHECK(F.Surface->Last.SurfacePosition == F.Surface->SurfacePixelsToLogical({ -40, 450 }));
			SetCapture(F.Sibling->GetHandle());
			CHECK(F.Surface->Cancels == 1 && GetCapture() == F.Sibling->GetHandle());
			CHECK(ReleaseCapture());
			F.Surface->BeginCapture();
			F.Bind();
			CHECK(F.Surface->Cancels == 2 && GetCapture() != F.Surface->GetHandle());
			F.Surface->BeginCapture();
			SetFocus(F.Sibling->GetHandle());
			CHECK(F.Surface->Cancels == 3);
			CHECK(!F.Application.GetLastException());
		}

		void Retirement()
		{
			for (int Kind = 0; Kind != 2; ++Kind)
			{
				TFixture F;
				F.Bind();
				const auto Plane = F.Plane(), Canvas = F.Surface->GetHandle();
				CHECK(PostMessageW(Plane, WM_LBUTTONDOWN, 0, MAKELPARAM(42, 42)));
				CHECK(PostMessageW(Canvas, WM_MOUSEMOVE, 0, MAKELPARAM(1, 2)));
				CHECK(PostMessageW(F.Button->GetHandle(), WM_LBUTTONDOWN, 0, MAKELPARAM(1, 2)));
				CHECK(PostMessageW(F.Sibling->GetHandle(), BM_CLICK, 0, 0));
				if (Kind == 0)
				{
					F.Bind();
				}
				if (Kind == 1)
				{
					F.Surface->SetAdornment({}, TDesignAdornmentUpdate::Rebind);
				}
				CHECK(PostMessageW(Canvas, WM_MOUSEMOVE, 0, MAKELPARAM(7, 8)));
				F.Finish();
				CHECK(F.Application.Run(*F.Shell) == 0);
				CHECK(F.Surface->Pointers == 1 && F.Calls == 1 && !F.Application.GetLastException());
			}
			for (bool FromPlane : { false, true })
			{
				TFixture F;
				F.Bind();
				const auto Canvas = F.Surface->GetHandle();
				HookAction = [&]
				{
					F.Bind();
					const HWND FreshCanvas = F.Surface->GetHandle();
					SendMessageW(FreshCanvas, WM_MOUSEMOVE, 0, MAKELPARAM(3, 4));
					SendMessageW(F.Plane(), WM_MOUSEMOVE, 0, MAKELPARAM(5, 6));
					CHECK(PostMessageW(FreshCanvas, WM_MOUSEMOVE, 0, MAKELPARAM(7, 8)));
					F.Finish();
				};
				Detail::TDesignTestAccess::AfterRetrieve(Hook);
				CHECK(PostMessageW(FromPlane ? F.Plane() : Canvas, WM_MOUSEMOVE, 0, MAKELPARAM(1, 2)));
				CHECK(PostMessageW(F.Sibling->GetHandle(), BM_CLICK, 0, 0));
				CHECK(F.Application.Run(*F.Shell) == 0);
				CHECK(F.Surface->Pointers == 3 && F.Calls == 1 && !F.Application.GetLastException());
				HookAction = {};
			}
			{
				TFixture F;
				F.Bind();
				DialogFixture = &F;
				DialogRetired = false;
				CHECK(SetWindowSubclass(F.Surface->GetHandle(), DialogRebind, 81, 0));
				Detail::TDesignTestAccess::AfterRetrieve(TranslateRetrieved);
				CHECK(PostMessageW(F.Surface->GetHandle(), WM_KEYDOWN, VK_RETURN, 0));
				F.Finish();
				CHECK(F.Application.Run(*F.Shell) == 0);
				CHECK(DialogRetired && F.Surface->Keys == 1 && F.Surface->Pointers == 1);
				CHECK(!F.Application.GetLastException());
				DialogFixture = nullptr;
			}
			TFixture F;
			F.Bind();
			PostQuitMessage(37);
			F.Bind();
			CHECK(F.Application.Run(*F.Shell) == 37 && !F.Application.GetLastException());
		}

		void Reentrant()
		{
			for (bool WholeRoot : { false, true })
			{
				TFixture F;
				F.Bind();
				HookAction = [&]
				{
					CHECK(DestroyWindow(WholeRoot ? F.Root->GetHandle() : F.Button->GetHandle()));
				};
				Detail::TDesignTestAccess::BeforeQueue(Hook);
				CHECK(Throws<std::logic_error>(
					[&]
					{
						F.Bind();
					}));
				CHECK(!F.Plane() && !F.Surface->IsViewActive() && !F.Application.GetLastException());
				F.Surface->RefreshView();
				F.Bind();
				CHECK(F.Plane() && F.Surface->IsViewActive() && F.Button->HandleAllocated());
				HookAction = {};
			}
			{
				TFixture F;
				F.Bind();
				HookAction = [&]
				{
					F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Rebind);
				};
				Detail::TDesignTestAccess::AfterRegion(Hook);
				CHECK(Throws<std::logic_error>(
					[&]
					{
						F.Bind();
					}));
				CHECK(F.Plane() && Contains(F.Plane(), 205, 145) && !Contains(F.Plane(), 42, 42));
				HookAction = {};
				F.Surface->BeginCapture();
				HookAction = [&]
				{
					F.Surface->EndCapture();
				};
				Detail::TDesignTestAccess::AfterRegion(Hook);
				CHECK(Throws<std::logic_error>(
					[&]
					{
						F.Surface->SetAdornment(Outline, TDesignAdornmentUpdate::Feedback);
					}));
				CHECK(!F.Plane() && F.Surface->IsViewActive() && GetCapture() == nullptr);
				HookAction = {};
			}
			{
				TFixture F;
				F.Bind();
				HookAction = [&]
				{
					F.Surface->SetGeometry(Dcl::TChildGeometry{ { 30, 35 }, 350, 200 });
				};
				Detail::TDesignTestAccess::AfterRegion(Hook);
				CHECK(Throws<std::logic_error>(
					[&]
					{
						F.Bind();
					}));
				CHECK(!F.Plane() && F.Surface->IsViewActive() && F.Surface->GetNativeBounds().value().Width == NativeLength(*F.Surface, 350));
				F.Bind();
				CHECK(F.Plane() && !Contains(F.Plane(), 400, 300));
				HookAction = {};
			}
			{
				TFixture F;
				F.Bind();
				F.Surface->BeginCapture();
				const auto Generation = F.Surface->GetViewGeneration();
				HookAction = [&]
				{
					F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Feedback);
				};
				Detail::TDesignTestAccess::AfterRegion(Hook);
				CHECK(Throws<std::logic_error>(
					[&]
					{
						F.Surface->SetAdornment(Outline, TDesignAdornmentUpdate::Feedback);
					}));
				CHECK(Contains(F.Plane(), 205, 145) && !Contains(F.Plane(), 42, 42));
				CHECK(F.Surface->GetViewGeneration() == Generation && GetCapture() == F.Surface->GetHandle());
				HookAction = [&]
				{
					F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Rebind);
				};
				Detail::TDesignTestAccess::AfterRegion(Hook);
				CHECK(Throws<std::logic_error>(
					[&]
					{
						F.Surface->SetAdornment(Outline, TDesignAdornmentUpdate::Feedback);
					}));
				CHECK(F.Plane() && Contains(F.Plane(), 205, 145) && F.Surface->Cancels == 1);
				HookAction = {};
			}
			{
				TFixture F;
				F.Bind();
				F.Surface->BeginCapture();
				F.Surface->Action = [&](const TDesignInput& Input)
				{
					if (Input.Kind == TDesignInputKind::Cancel)
					{
						F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Rebind);
					}
				};
				CHECK(Throws<std::logic_error>(
					[&]
					{
						F.Bind();
					}));
				CHECK(F.Surface->Cancels == 1 && Contains(F.Plane(), 205, 145));
				F.Surface->Action = {};
				HookAction = [&]
				{
					CHECK(Throws<std::logic_error>(
						[&]
						{
							F.Bind();
						}));
				};
				Detail::TDesignTestAccess::BeforeQueue(Hook);
				F.Bind();
				HookAction = {};
				CHECK(F.Plane() && Contains(F.Plane(), 42, 42));
			}
			for (int Kind = 0; Kind < 3; ++Kind)
			{
				TFixture F;
				F.Bind();
				F.Surface->BeginCapture();
				HookAction = [&]
				{
					if (Kind == 0)
					{
						F.Root.reset();
					}
					if (Kind == 1)
					{
						F.Shell->Erase(*F.Surface);
					}
					if (Kind == 2)
					{
						F.Shell.reset();
					}
				};
				Detail::TDesignTestAccess::AfterRegion(Hook);
				CHECK(Throws<std::logic_error>(
					[&]
					{
						F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Feedback);
					}));
				CHECK(GetCapture() == nullptr && !F.Application.GetLastException());
				HookAction = {};
			}
			{
				TFixture F;
				F.Bind();
				F.Surface->Action = [&](const TDesignInput&)
				{
					F.Shell->Erase(*F.Surface);
				};
				const auto Surface = TComponentRef<TSurface>(*F.Surface);
				SendMessageW(F.Plane(), WM_LBUTTONDOWN, 0, MAKELPARAM(42, 42));
				CHECK(!Surface && !F.Root->HandleAllocated() && !F.Application.GetLastException());
			}
		}

		void Basis()
		{
			for (int Kind = 0; Kind < 7; ++Kind)
			{
				TFixture F;
				F.Bind();
				F.Surface->BeginCapture();
				const auto Generation = F.Surface->GetViewGeneration();
				if (Kind == 0)
				{
					F.Surface->SetGeometry(Dcl::TChildGeometry{ { 30, 35 }, 400, 300 });
				}
				if (Kind == 1)
				{
					F.Surface->SetViewOrigin({ -15, 25 });
				}
				if (Kind == 2)
				{
					F.Button->SetGeometry(Dcl::TChildGeometry{ { -10, 5 }, 40, 20 });
				}
				if (Kind == 3)
				{
					F.Surface->RecreateHandle();
					F.Surface->RefreshView();
				}
				if (Kind == 4)
				{
					F.Surface->Parent = F.Ordinary;
					F.Surface->RefreshView();
				}
				if (Kind == 5)
				{
					CHECK(SetWindowPos(F.Surface->GetHandle(), nullptr, 40, 45, 250, 200, SWP_NOZORDER | SWP_NOACTIVATE));
				}
				if (Kind == 6)
				{
					F.Root->RecreateHandle();
				}
				CHECK(!F.Plane() && F.Surface->Cancels == 1 && GetCapture() != F.Surface->GetHandle());
				CHECK(F.Surface->GetViewGeneration() > Generation && F.Surface->IsViewActive());
				F.Bind();
				CHECK(F.Plane() && GetParent(F.Plane()) == GetParent(F.Surface->GetHandle()));
				RECT Plane{}, Canvas{};
				CHECK(GetWindowRect(F.Plane(), &Plane));
				CHECK(GetWindowRect(F.Surface->GetHandle(), &Canvas));
				CHECK(EqualRect(&Plane, &Canvas));
				CHECK(!F.Application.GetLastException());
			}
			TFixture F;
			F.Bind();
			const auto Plane = F.Plane();
			const auto Generation = F.Surface->GetViewGeneration();
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					F.Surface->SetViewOrigin({ INT_MAX, 0 });
				}));
			CHECK(F.Plane() == Plane && F.Surface->GetViewGeneration() == Generation);
			F.Surface->BeginCapture();
			const auto Cancels = F.Surface->Cancels;
			CHECK(DestroyWindow(Plane));
			CHECK(!F.Plane() && F.Surface->IsViewActive());
			CHECK(F.Surface->Cancels == Cancels + 1 && GetCapture() == nullptr);
			F.Bind();
			F.Surface->SuspendView();
			CHECK(!F.Plane());
			F.Surface->RefreshView();
			F.Bind();
			F.Surface->Detach();
			CHECK(!F.Plane() && !F.Root->HandleAllocated());
			F.Surface->Attach(*F.Root);
			F.Surface->RefreshView();
			F.Bind();
			F.Surface->BeginCapture();
			F.Surface->Visible = false;
			CHECK(!F.Plane() && GetCapture() != F.Surface->GetHandle());
			CHECK(Throws<std::logic_error>(
				[&]
				{
					F.Bind();
				}));
			F.Surface->Visible = true;
			F.Bind();
			F.Surface->Enabled = false;
			CHECK(!F.Plane());
			CHECK(Throws<std::logic_error>(
				[&]
				{
					F.Bind();
				}));
			F.Surface->Enabled = true;
			F.Bind();
			CHECK(F.Plane());
			F.Surface->Detach();
			auto Loose = MakeComponent<TSurface>(TConstructionContext(F.Ui));
			Loose->Parent = F.Shell.get();
			Loose->SetGeometry(Dcl::TChildGeometry{ { 20, 20 }, 500, 400 });
			Loose->Realize();
			Loose->Attach(*F.Root);
			Loose->RefreshView();
			Loose->SetAdornment(Outline, TDesignAdornmentUpdate::Rebind);
			const HWND Role = Detail::TDesignTestAccess::Plane(*Loose);
			F.Shell.reset();
			CHECK(!IsWindow(Role) && !Loose->GetAttachedForm() && !F.Root->HandleAllocated());
		}

		void Failure()
		{
			for (auto Fault : { Detail::TDesignFault::RegionCreate, Detail::TDesignFault::RegionUnion, Detail::TDesignFault::PlaneCreate,
					 Detail::TDesignFault::PlaneAssociation, Detail::TDesignFault::RegionTransfer, Detail::TDesignFault::PlanePosition })
			{
				TFixture F;
				F.Bind();
				F.Surface->BeginCapture();
				const auto Plane = F.Plane();
				const auto Generation = F.Surface->GetViewGeneration();
				const auto Root = F.Root->GetHandle();
				const DWORD Gdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
				const DWORD User = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
				Detail::TDesignTestAccess::Fail(Fault);
				CHECK(Throws<std::system_error>(
					[&]
					{
						F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Rebind);
					}));
				const bool Preparation = Fault != Detail::TDesignFault::RegionTransfer && Fault != Detail::TDesignFault::PlanePosition;
				CHECK(F.Surface->IsViewActive() && F.Root->GetHandle() == Root && !F.Application.GetLastException());
				if (Preparation)
				{
					CHECK(F.Plane() == Plane && F.Surface->GetViewGeneration() == Generation);
					CHECK(GetCapture() == F.Surface->GetHandle() && F.Surface->Cancels == 0);
					CHECK(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) == Gdi);
					CHECK(GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS) == User);
				}
				else
				{
					CHECK(!F.Plane() && F.Surface->GetViewGeneration() == Generation + 1);
					CHECK(GetCapture() != F.Surface->GetHandle() && F.Surface->Cancels == 1);
					CHECK(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) <= Gdi);
					CHECK(GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS) < User);
				}
				F.Bind();
				CHECK(F.Plane() && Contains(F.Plane(), 42, 42));
			}
			for (auto Fault : { Detail::TDesignFault::RegionTransfer, Detail::TDesignFault::PlanePosition })
			{
				TFixture F;
				F.Bind();
				F.Surface->BeginCapture();
				Detail::TDesignTestAccess::Fail(Fault);
				CHECK(Throws<std::system_error>(
					[&]
					{
						F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Feedback);
					}));
				CHECK(!F.Plane() && F.Surface->IsViewActive() && GetCapture() == nullptr && F.Surface->Cancels == 1);
				F.Surface->EndCapture();
				F.Bind();
				CHECK(F.Plane());
			}
			TFixture F;
			F.Bind();
			const auto Plane = F.Plane();
			Detail::TDesignTestAccess::Generation(*F.Surface, UINT64_MAX - 1);
			CHECK(Throws<std::overflow_error>(
				[&]
				{
					F.Bind();
				}));
			CHECK(F.Plane() == Plane);
			F.Surface->BeginCapture();
			F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Feedback);
			CHECK(F.Surface->GetViewGeneration() == UINT64_MAX - 1 && F.Plane() == Plane);
			F.Surface->Detach();
			CHECK(!F.Plane() && F.Surface->GetViewGeneration() == UINT64_MAX);
		}

		void PumpPaint()
		{
			MSG Message{};
			while (PeekMessageW(&Message, nullptr, 0, 0, PM_REMOVE))
			{
				CHECK(Message.message != WM_QUIT);
				TranslateMessage(&Message);
				DispatchMessageW(&Message);
			}
		}

		void Repaint()
		{
			TFixture F;
			CHECK(RedrawWindow(F.Shell->GetHandle(), nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW));
			const auto Button = F.Surface->FormToSurface({ 30, 35 });
			const auto Origin = F.Surface->GetViewOrigin();
			const std::array<POINT, 3> Points{ { { 15, 15 }, { Button.X, Button.Y }, { Origin.X + 40, Origin.Y + 10 } } };
			std::array<Detail::TDesignAdornmentCell, 3> First{};
			std::array<COLORREF, 3> Before{};
			for (std::size_t I = 0; I < Points.size(); ++I)
			{
				const auto P = Points[I];
				Before[I] = Pixel(F, P);
				First[I] = { { -3, -3, 7, 7 }, { P.x, P.y }, Pink, {} };
			}
			const auto Removed = Pixel(F, { 215, 155 });
			const auto Root = F.Root->GetHandle(), NativeButton = F.Button->GetHandle();
			const auto Restored = [&]
			{
				for (std::size_t I = 0; I < Points.size(); ++I)
				{
					CHECK(Pixel(F, Points[I], Before[I]) == Before[I]);
				}
				CHECK(F.Root->GetHandle() == Root && F.Button->GetHandle() == NativeButton);
			};
			const auto BindFirst = [&]
			{
				F.Surface->SetAdornment(First, TDesignAdornmentUpdate::Rebind);
				PumpPaint();
				for (const auto P : Points)
				{
					CHECK(Pixel(F, P, Pink) == Pink);
				}
			};
			BindFirst();
			F.Surface->BeginCapture();
			F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Feedback);
			PumpPaint();
			Restored();
			CHECK(Pixel(F, { 215, 155 }, Blue) == Blue);
			const std::array<Detail::TDesignAdornmentCell, 1> Small{ { { { 200, 140, 5, 5 }, { 0, 0 }, Pink, {} } } };
			F.Surface->SetAdornment(Small, TDesignAdornmentUpdate::Feedback);
			PumpPaint();
			CHECK(Pixel(F, { 215, 155 }, Removed) == Removed && Pixel(F, { 202, 142 }, Pink) == Pink);
			F.Surface->SetAdornment({}, TDesignAdornmentUpdate::Feedback);
			PumpPaint();
			CHECK(Pixel(F, { 202, 142 }, Pink, false) != Pink && Pixel(F, { 215, 155 }, Removed) == Removed);
			Restored();
			F.Surface->EndCapture();
			BindFirst();
			F.Surface->SetAdornment({}, TDesignAdornmentUpdate::Rebind);
			PumpPaint();
			Restored();
			CHECK(!F.Plane());
			for (int Kind = 0; Kind < 3; ++Kind)
			{
				BindFirst();
				F.Surface->BeginCapture();
				Detail::TDesignTestAccess::Fail(Kind == 0 ? Detail::TDesignFault::RegionTransfer : Detail::TDesignFault::PlanePosition);
				CHECK(Throws<std::system_error>(
					[&]
					{
						F.Surface->SetAdornment(Other, Kind == 2 ? TDesignAdornmentUpdate::Rebind : TDesignAdornmentUpdate::Feedback);
					}));
				PumpPaint();
				Restored();
				CHECK(!F.Plane() && GetCapture() == nullptr);
			}
			BindFirst();
			F.Surface->BeginCapture();
			Detail::TDesignTestAccess::Fail(Detail::TDesignFault::RegionCreate);
			CHECK(Throws<std::system_error>(
				[&]
				{
					F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Feedback);
				}));
			PumpPaint();
			for (const auto P : Points)
			{
				CHECK(Pixel(F, P, Pink) == Pink);
			}
			CHECK(GetCapture() == F.Surface->GetHandle());
			HookAction = [&]
			{
				F.Surface->SetAdornment(Other, TDesignAdornmentUpdate::Feedback);
				PumpPaint();
			};
			Detail::TDesignTestAccess::AfterRegion(Hook);
			CHECK(Throws<std::logic_error>(
				[&]
				{
					F.Surface->SetAdornment(First, TDesignAdornmentUpdate::Feedback);
				}));
			HookAction = {};
			PumpPaint();
			Restored();
			CHECK(Pixel(F, { 215, 155 }, Blue) == Blue);
			F.Surface->EndCapture();
			BindFirst();
			CHECK(DestroyWindow(F.Plane()));
			PumpPaint();
			Restored();
			CHECK(!F.Plane());
			CHECK(!F.Application.GetLastException());
		}

		LRESULT CALLBACK OrderingChange(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR)
		{
			if (Message == WM_WINDOWPOSCHANGING && HookAction)
			{
				auto Call = std::move(HookAction);
				Call();
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, OrderingChange, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		void Ordering()
		{
			{
				TFixture F;
				F.Bind();
				const auto Plane = F.Plane(), Root = F.Root->GetHandle();
				const auto Generation = F.Surface->GetViewGeneration();
				const std::array<TComponentRef<TControl>, 3> Order{ TComponentRef<TControl>(*F.Sibling), TComponentRef<TControl>(*F.Ordinary),
					TComponentRef<TControl>(*F.Surface) };
				SetFocus(F.Surface->GetHandle());
				F.Surface->BeginCapture();
				F.Shell->ReorderControls(Order);
				F.Shell->ReorderControls(Order);
				CHECK(GetWindow(F.Shell->GetHandle(), GW_CHILD) == Plane);
				CHECK(GetWindow(Plane, GW_HWNDNEXT) == F.Surface->GetHandle());
				CHECK(GetWindow(F.Surface->GetHandle(), GW_HWNDNEXT) == F.Ordinary->GetHandle());
				CHECK(GetWindow(F.Ordinary->GetHandle(), GW_HWNDNEXT) == F.Sibling->GetHandle());
				for (std::size_t I = 0; I < Order.size(); ++I)
				{
					CHECK(&F.Shell->GetControl(I) == Order[I].Get());
				}
				CHECK(F.Shell->GetComponentCount() == 3 && F.Surface->Owner == F.Shell.get());
				CHECK(CoveredWindow(F, { 42, 42 }) == Plane);
				RECT R{};
				CHECK(GetWindowRect(F.Sibling->GetHandle(), &R));
				CHECK(RootScopedHit(F.Shell->GetHandle(), { R.left + 10, R.top + 10 }) == F.Sibling->GetHandle());
				CHECK(GetCapture() == F.Surface->GetHandle() && GetFocus() == F.Surface->GetHandle());
				CHECK(F.Surface->GetViewGeneration() == Generation && F.Surface->Cancels == 0 && F.Root->GetHandle() == Root);
				F.Surface->EndCapture();
				auto& NewSibling = F.Shell->Create<TPanel>();
				NewSibling.Parent = F.Shell.get();
				NewSibling.Realize();
				CHECK(GetWindow(F.Shell->GetHandle(), GW_CHILD) == Plane);
				NewSibling.Parent = nullptr;
				F.Ordinary->Parent = nullptr;
				F.Sibling->Parent = nullptr;
				const std::array<TComponentRef<TControl>, 1> Sole{ TComponentRef<TControl>(*F.Surface) };
				F.Shell->ReorderControls(Sole);
				CHECK(GetWindow(F.Shell->GetHandle(), GW_CHILD) == Plane && CoveredWindow(F, { 42, 42 }) == Plane);
			}
			{
				TFixture F;
				F.Bind();
				const std::array<TComponentRef<TControl>, 3> Order{ TComponentRef<TControl>(*F.Sibling), TComponentRef<TControl>(*F.Ordinary),
					TComponentRef<TControl>(*F.Surface) };
				Detail::TDesignTestAccess::Fail(Detail::TDesignFault::PlaneRestack);
				CHECK(Throws<std::system_error>(
					[&]
					{
						F.Shell->ReorderControls(Order);
					}));
				for (std::size_t I = 0; I < Order.size(); ++I)
				{
					CHECK(&F.Shell->GetControl(I) == Order[I].Get());
				}
				CHECK(!F.Shell->HandleAllocated() && !F.Surface->HandleAllocated() && !F.Root->HandleAllocated());
				CHECK(!F.Plane() && !F.Application.GetLastException());
				ShowHost(*F.Shell);
				F.Surface->RefreshView();
				F.Bind();
				CHECK(GetWindow(F.Shell->GetHandle(), GW_CHILD) == F.Plane());
			}
			for (bool DisposeParent : { false, true })
			{
				TFixture F;
				F.Bind();
				const std::array<TComponentRef<TControl>, 3> Order{ TComponentRef<TControl>(*F.Sibling), TComponentRef<TControl>(*F.Ordinary),
					TComponentRef<TControl>(*F.Surface) };
				CHECK(SetWindowSubclass(F.Plane(), OrderingChange, 92, 0));
				HookAction = [&]
				{
					if (DisposeParent)
					{
						F.Shell.reset();
					}
					else
					{
						F.Root.reset();
					}
				};
				CHECK(Throws<std::exception>(
					[&]
					{
						F.Shell->ReorderControls(Order);
					}));
				HookAction = {};
				CHECK(RoleWindows() == 0 && !F.Application.GetLastException());
				CHECK(DisposeParent ? !F.Shell : !F.Shell->HandleAllocated());
			}
		}

	}

	int Entry(int Argc, char** Argv)
	{
		if (Argc != 2)
		{
			return 2;
		}
		const std::string_view Name = Argv[1];
		if (Name == "behavior")
		{
			Run("adornment geometry, input, retirement and repaint",
				[]
				{
					Geometry();
					Updates();
					Input();
					Retirement();
					Reentrant();
					Basis();
					Repaint();
					Ordering();
				});
		}

		else
		{
			return 2;
		}
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::Adornment
