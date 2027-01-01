#include <dcl/form_components.hpp>
#include "../src/platform/windows/widget_test_access.hpp"
#include "image_error_expectation.hpp"
#include <dcl/geometry.hpp>
#include <dcl/windows_design.hpp>
#include <dcl/windows_graphics.hpp>
#include <dcl/windows_list_view.hpp>
#include "../src/platform/windows/geometry_planner.hpp"
#include "../src/platform/windows/window_geometry.hpp"
#include "../src/platform/windows/layout_measure.hpp"
#include "../src/platform/windows/status_geometry.hpp"
#include "../src/platform/windows/list_geometry.hpp"
#include "../src/platform/windows/grid_geometry.hpp"
#include "../src/platform/windows/design_geometry.hpp"
#include "../src/platform/windows/control_access.hpp"
#include "../src/core/geometry_grid.hpp"
#include <dcl/windows_property_grid.hpp>
#include "../src/platform/windows/list_data_dialog_access.hpp"
#include <dcl/windows_custom.hpp>
#include <dcl/windows_pages.hpp>
#include <dcl/windows_scrolling.hpp>
#include "../src/platform/windows/image_test_access.hpp"
#include "../src/platform/windows/image_revision.hpp"
#include "../src/platform/windows/bar_test_access.hpp"
#include "png_image_fixtures.hpp"
#include <dcl/windows_tree.hpp>
#include "../src/platform/windows/layout_test_access.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"
#include "../src/platform/windows/owned_forms_access.hpp"
#include "../src/platform/windows/command_test_access.hpp"
#include "accessibility_failure_observation.hpp"
#include "../src/platform/windows/native_font.hpp"
#include "../src/platform/windows/native_content_test_access.hpp"
#include "../src/platform/windows/design_test_access.hpp"
#include "../src/platform/windows/design_grid_geometry.hpp"
#include "window_image_diagnostics.hpp"
#include "test_support.hpp"
#include "scenario_failure.hpp"
#include "native_fixture.hpp"
#include "private_desktop.hpp"
#include <array>
#include <limits>
#include <functional>
#include <thread>
#include <type_traits>
#include <wrl/client.h>

namespace DclTests::Geometry
{
	namespace
	{
		using namespace Dcl;
		static_assert(!std::is_convertible_v<TLogicalPoint, TPixelPoint>);
		static_assert(!std::is_convertible_v<TPixelBounds, TLogicalBounds>);
		static_assert(!std::is_convertible_v<unsigned, TDpi>);
		static_assert(!std::is_default_constructible_v<TDpi>);
		static_assert(TDpi(144).GetValue() == 144);
		template<class Control, class Geometry>
		concept TAcceptsGeometry = requires(Control& C, const Geometry& G) { C.SetGeometry(G); };
		static_assert(TAcceptsGeometry<TForm, TFormGeometry>);
		static_assert(!TAcceptsGeometry<TForm, TChildGeometry>);
		static_assert(!TAcceptsGeometry<TForm, TManagedGeometry>);
		static_assert(!TAcceptsGeometry<TForm, TControlGeometry>);
		static_assert(TAcceptsGeometry<TControl, TControlGeometry>);
#include "design_grid_tests.inc"

		void SignedRounding()
		{
			struct TCase
			{
				int Logical;
				unsigned Dpi;
				int Pixels;
			};

			constexpr std::array Cases{ TCase{ 1, 96, 1 }, TCase{ -1, 96, -1 }, TCase{ 1, 120, 1 }, TCase{ 2, 120, 3 }, TCase{ -2, 120, -3 },
				TCase{ 1, 144, 2 }, TCase{ -1, 144, -2 }, TCase{ 3, 144, 5 }, TCase{ -3, 144, -5 }, TCase{ 1, 192, 2 }, TCase{ -3, 192, -6 },
				TCase{ 48, 1, 1 }, TCase{ -48, 1, -1 }, TCase{ 47, 1, 0 }, TCase{ -47, 1, 0 }, TCase{ 1, 9600, 100 }, TCase{ -1, 9600, -100 } };
			for (const auto& C : Cases)
				CHECK((LogicalToPixels(TLogicalPoint{ C.Logical, -C.Logical }, TDpi(C.Dpi)) == TPixelPoint{ C.Pixels, -C.Pixels }));
			CHECK((PixelsToLogical(TPixelPoint{ 1, -1 }, TDpi(192)) == TLogicalPoint{ 1, -1 }));
			CHECK((PixelsToLogical(TPixelPoint{ 1, -1 }, TDpi(144)) == TLogicalPoint{ 1, -1 }));
			CHECK((PixelsToLogical(TPixelPoint{ 5, -5 }, TDpi(120)) == TLogicalPoint{ 4, -4 }));
			CHECK((PixelsToLogical(TPixelSize{ 3, 6 }, TDpi(144)) == TLogicalSize{ 2, 4 }));
		}

		void SharedEdges()
		{
			CHECK((LogicalToPixels(TLogicalBounds{ 1, -3, 1, 2 }, TDpi(144)) == TPixelBounds{ 2, -5, 1, 3 }));
			CHECK((LogicalToPixels(TLogicalSize{ 1, 2 }, TDpi(144)) == TPixelSize{ 2, 3 }));
			CHECK((PixelsToLogical(TPixelBounds{ 1, -3, 1, 2 }, TDpi(192)) == TLogicalBounds{ 1, -2, 0, 1 }));
			CHECK((LogicalToPixels(TLogicalBounds{ -7, 9, 0, 0 }, TDpi(120)) == TPixelBounds{ -9, 11, 0, 0 }));
			for (const auto Dpi : { 96u, 120u, 144u, 192u })
			{
				for (int Edge = -101; Edge < 101; ++Edge)
				{
					const auto A = LogicalToPixels(TLogicalBounds{ Edge, -7, 1, 13 }, TDpi(Dpi));
					const auto B = LogicalToPixels(TLogicalBounds{ Edge + 1, -7, 3, 13 }, TDpi(Dpi));
					CHECK(A.Left + A.Width == B.Left);
					CHECK(A.Top == B.Top && A.Height == B.Height);
				}
			}
			constexpr TLogicalBounds Authored{ 12, -8, 100, 52 };
			constexpr std::array Expected{ TPixelBounds{ 12, -8, 100, 52 }, TPixelBounds{ 15, -10, 125, 65 }, TPixelBounds{ 18, -12, 150, 78 },
				TPixelBounds{ 24, -16, 200, 104 } };
			constexpr std::array Dpis{ 96u, 120u, 144u, 192u };
			for (std::size_t I = 0; I < Dpis.size(); ++I)
			{
				CHECK(LogicalToPixels(Authored, TDpi(Dpis[I])) == Expected[I]);
				CHECK(PixelsToLogical(Expected[I], TDpi(Dpis[I])) == Authored);
			}
		}

		void Limits()
		{
			constexpr auto Min = std::numeric_limits<int>::min(), Max = std::numeric_limits<int>::max();
			CHECK((LogicalToPixels(TLogicalPoint{ Min, Max }, TDpi(96)) == TPixelPoint{ Min, Max }));
			CHECK((LogicalToPixels(TLogicalBounds{ Min, 0, Max, 1 }, TDpi(96)) == TPixelBounds{ Min, 0, Max, 1 }));
			CHECK(Throws<std::out_of_range>(
				[]
				{
					static_cast<void>(TDpi(0));
				}));
			CHECK(Throws<std::out_of_range>(
				[]
				{
					static_cast<void>(TDpi(9601));
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					LogicalToPixels(TLogicalPoint{ Max, 0 }, TDpi(192));
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					LogicalToPixels(TLogicalPoint{ Min, 0 }, TDpi(192));
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					PixelsToLogical(TPixelPoint{ Max, 0 }, TDpi(1));
				}));
			CHECK(Throws<std::out_of_range>(
				[]
				{
					LogicalToPixels(TLogicalSize{ -1, 0 }, TDpi(96));
				}));
			CHECK(Throws<std::out_of_range>(
				[]
				{
					PixelsToLogical(TPixelBounds{ 0, 0, 1, -1 }, TDpi(96));
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					LogicalToPixels(TLogicalBounds{ Max, 0, 1, 0 }, TDpi(48));
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					PixelsToLogical(TPixelBounds{ 0, Max, 0, 1 }, TDpi(192));
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					LogicalToPixels(TLogicalBounds{ -Max / 2, 0, Max, 0 }, TDpi(192));
				}));
		}

		void FractionalLayoutEdges()
		{
			for (const auto Dpi : { 96u, 144u })
			{
				const TChildGeometry Authored{ { 0, 0 }, 420, 34 };
				const auto Before = Authored;
				const auto Width = Detail::TLayoutMeasure::Logical(*Authored.Width, TDpi(Dpi)).Max(Detail::TLayoutMeasure::Pixels(617));
				CHECK(Width.Pixels() == (Dpi == 96 ? 617 : 630) && Authored == Before);
			}
			constexpr std::array Dpis{ 96u, 120u, 144u, 192u };
			constexpr std::array Expected{ std::array{ 1, 1, 1, 1 }, std::array{ 1, 2, 1, 1 }, std::array{ 2, 1, 2, 1 }, std::array{ 2, 2, 2, 2 } };
			for (std::size_t I = 0; I < Dpis.size(); ++I)
			{
				Detail::TLayoutEdgeMeasure Edge;
				for (const auto Pixels : Expected[I])
					CHECK(Edge.Advance(Detail::TLayoutMeasure::Logical(1, TDpi(Dpis[I]))) == Pixels);
				CHECK(Edge.GetConsumed().Pixels() == LogicalToPixels(TLogicalSize{ 4, 0 }, TDpi(Dpis[I])).Width);
			}
			Detail::TLayoutEdgeMeasure Mixed;
			const auto One = Detail::TLayoutMeasure::Logical(1, TDpi(120));
			CHECK(Mixed.Advance(One) == 1);
			CHECK(Mixed.Advance(Detail::TLayoutMeasure::Pixels(7)) == 7);
			CHECK(Mixed.Advance(One) == 2);
			CHECK(Mixed.GetConsumed().Pixels() == 10);
			Detail::TLayoutEdgeMeasure Minimum;
			const auto Exact = One.Max(Detail::TLayoutMeasure::Pixels(1));
			CHECK(Minimum.Advance(Exact) == 1 && Minimum.Advance(Exact) == 2);
			CHECK(Throws<std::out_of_range>(
				[]
				{
					auto TooLarge = Detail::TLayoutMeasure::Logical((std::numeric_limits<int>::max)(), TDpi(192));
					(void)TooLarge.Pixels();
				}));
		}

		void DesktopPlacement()
		{
			const std::array Areas{ TPixelBounds{ -1600, -200, 1600, 900 }, TPixelBounds{ 0, 0, 1920, 1040 } };
			const auto Place = [&](TPixelBounds Authored, TPixelBounds Nearest)
			{
				return Detail::PlaceInitialPixelBounds(Authored, Areas, Nearest);
			};
			constexpr TPixelBounds Intersecting{ -20, 20, 100, 80 };
			CHECK(Place(Intersecting, Areas[1]) == Intersecting);
			constexpr TPixelBounds Partial{ -1700, -100, 101, 80 };
			CHECK(Place(Partial, Areas[0]) == Partial);
			CHECK((Place({ 5000, 4000, 640, 480 }, Areas[1]) == TPixelBounds{ 1280, 560, 640, 480 }));
			CHECK((Place({ -4000, -3000, 640, 480 }, Areas[0]) == TPixelBounds{ -1600, -200, 640, 480 }));
			CHECK((Place({ 1920, 0, 100, 80 }, Areas[1]) == TPixelBounds{ 1820, 0, 100, 80 }));
			CHECK((Place({ 0, 1040, 100, 80 }, Areas[1]) == TPixelBounds{ 0, 960, 100, 80 }));
			CHECK((Place({ 7000, 5000, 2500, 1800 }, Areas[1]) == TPixelBounds{ 0, 0, 2500, 1800 }));
			constexpr TPixelBounds Authored{ 5000, 4000, 640, 480 };
			auto Assigned = Place(Authored, Areas[1]);
			CHECK(Assigned != Authored);
			CHECK((Authored == TPixelBounds{ 5000, 4000, 640, 480 }));
			CHECK((Detail::PlaceInitialPixelBounds(Authored, {}, Areas[1]) == Assigned));
			CHECK(Throws<std::invalid_argument>(
				[&]
				{
					Detail::PlaceInitialPixelBounds(Authored, {}, {});
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Place({ std::numeric_limits<int>::max(), 0, 1, 1 }, Areas[1]);
				}));
		}

		struct TDpiFixtureTag
		{
		};

		struct TGeometryReceiptScope
		{
			inline static std::optional<Detail::TNativeGeometryReceipt> Last;
			inline static std::array<std::optional<Detail::TNativeGeometryReceipt>, 64> Receipts;
			inline static std::size_t Count = 0;
			inline static bool Overflow = false;

			static void Observe(const Detail::TNativeGeometryReceipt& Receipt) noexcept
			{
				Last = Receipt;
				if (Count < Receipts.size())
					Receipts[Count++] = Receipt;
				else
					Overflow = true;
			}

			TGeometryReceiptScope()
			{
				Last.reset();
				Count = 0;
				Overflow = false;
				Detail::TFormTestAccess::GeometryReceipts(Observe);
			}

			~TGeometryReceiptScope()
			{
				Detail::TFormTestAccess::GeometryReceipts(nullptr);
				Last.reset();
			}
		};

		void NativeGeometryNormalization()
		{
			struct TFixtureTag
			{
			};

			TNativeFixtureLease<TFixtureTag> Fixture;
			auto& Runtime = *Fixture.Host();
			TGeometryReceiptScope Observation;
			const auto CheckProjection = [&](TForm& Form, const TFormGeometry& Canonical, Detail::TNativeGeometrySource Source)
			{
				const auto Actual = Form.GetNativeBounds().value();
				const auto& Receipt = Observation.Last.value();
				const auto Dpi = Form.GetWindowDpi().value();
				const auto Expected =
					Detail::FormOuterPixelSize(Canonical.ClientSize, Dpi, static_cast<DWORD>(GetWindowLongPtrW(Form.GetHandle(), GWL_STYLE)),
						static_cast<DWORD>(GetWindowLongPtrW(Form.GetHandle(), GWL_EXSTYLE)), false);
				CHECK(Receipt.Source == Source && Receipt.Identity.Window == reinterpret_cast<std::uintptr_t>(Form.GetHandle()) &&
					Receipt.Identity.Dpi == Dpi && Receipt.Requested == Expected);
				CHECK((Receipt.Accepted == TPixelSize{ Actual.Width, Actual.Height }));
				CHECK(Form.GetGeometry() == TControlGeometry(Canonical));
				const auto Desired = LogicalToPixels(Canonical.ClientSize, Dpi);
				RECT Client{};
				CHECK(GetClientRect(Form.GetHandle(), &Client));
				if (Canonical.ClientSize.Width == 100000)
					CHECK(Actual.Width < Expected.Width && Client.right < Desired.Width);
				else
					CHECK(Client.right == Desired.Width);
				if (Canonical.ClientSize.Height == 100000)
					CHECK(Actual.Height < Expected.Height && Client.bottom < Desired.Height);
				else
					CHECK(Client.bottom == Desired.Height);
				std::printf("NATIVE_GEOMETRY_RECEIPT mode=%s request=%llu source=%s requested=%d,%d accepted=%d,%d dpi=%u canonical_unchanged=1\n",
					Form.GetMode() == TCreationMode::Design ? "design" : "runtime", Receipt.Identity.Request,
					Source == Detail::TNativeGeometrySource::Entry ? "entry" : "default", Expected.Width, Expected.Height, Actual.Width,
					Actual.Height, Dpi.Value);
			};
			for (const auto Size : { TLogicalSize{ 100000, 240 }, TLogicalSize{ 640, 100000 }, TLogicalSize{ 100000, 100000 } })
			{
				const TFormGeometry Canonical{ { 100, 100 }, Size };
				Observation.Last.reset();
				Runtime.SetGeometry(Canonical);
				RealizeHost(Runtime, TDesktopPolicy::Hidden);
				CheckProjection(Runtime, Canonical, Detail::TNativeGeometrySource::DefaultProcessing);
			}
			Runtime.SetGeometry(TFormGeometry{ { 100, 100 }, { 640, 480 } });
			auto& Surface = Runtime.Create<TDesignSurface>();
			Surface.Parent = &Runtime;
			Surface.SetGeometry(TChildGeometry{ { 0, 0 }, 640, 480 });
			Surface.Realize();
			auto Root = MakeComponent<TForm>(TConstructionContext(Runtime.GetContext(), TConstructionMode::Design()));
			Surface.Attach(*Root);
			for (const auto Size : { TLogicalSize{ 100000, 240 }, TLogicalSize{ 640, 100000 }, TLogicalSize{ 100000, 100000 } })
			{
				Surface.SuspendView();
				const TFormGeometry Canonical{ { 100, 100 }, Size };
				Root->SetGeometry(Canonical);
				const auto Revision = Detail::TLayoutTestAccess::GeometryRevision(*Root);
				Observation.Last.reset();
				Surface.RefreshView();
				CheckProjection(*Root, Canonical, Detail::TNativeGeometrySource::Entry);
				CHECK(Detail::TLayoutTestAccess::GeometryRevision(*Root) == Revision);
				CHECK(Surface.IsViewActive() && Surface.GetFormClientPixelSize());
			}
			Surface.Detach();
			CHECK(!Root->HandleAllocated() && !Fixture.App().GetLastException());
			CHECK(!Observation.Overflow);
		}

		struct TNestedGeometryActor
		{
			TForm& Form;
			const HWND Window;
			const TFormGeometry Replacement{ { 100, 100 }, { 500, 300 } };
			bool Armed = true, Entered = false;
			std::exception_ptr Error;

			explicit TNestedGeometryActor(TForm& Target)
				: Form(Target)
				, Window(Target.GetHandle())
			{
				CHECK(SetWindowSubclass(Window, Procedure, 0x7D8, reinterpret_cast<DWORD_PTR>(this)));
			}

			~TNestedGeometryActor()
			{
				CHECK(RemoveWindowSubclass(Window, Procedure, 0x7D8));
			}

			static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Value)
			{
				auto& Actor = *reinterpret_cast<TNestedGeometryActor*>(Value);
				if (Message == WM_WINDOWPOSCHANGING && Actor.Armed)
				{
					Actor.Armed = false;
					Actor.Entered = true;
					try
					{
						Actor.Form.SetGeometry(Actor.Replacement);
					}
					catch (...)
					{
						Actor.Error = std::current_exception();
					}
				}
				return DefSubclassProc(Window, Message, W, L);
			}
		};

		void NativeNestedGeometryRequest()
		{
			struct TFixtureTag
			{
			};

			TNativeFixtureLease<TFixtureTag> Fixture;
			auto& Form = *Fixture.Host();
			RealizeHost(Form, TDesktopPolicy::Hidden);
			TGeometryReceiptScope Observation;
			TNestedGeometryActor Actor(Form);
			const auto ObsoleteRevision = Detail::TLayoutTestAccess::GeometryRevision(Form) + 1;
			Form.SetGeometry(TFormGeometry{ { 100, 100 }, { 100000, 300 } });
			CHECK(Actor.Entered && !Actor.Error && Form.GetGeometry() == TControlGeometry(Actor.Replacement));
			RECT Client{};
			CHECK(GetClientRect(Form.GetHandle(), &Client));
			const auto Expected = LogicalToPixels(Actor.Replacement.ClientSize, Form.GetWindowDpi().value());
			CHECK(Client.right == Expected.Width && Client.bottom == Expected.Height);
			CHECK(!Observation.Overflow && Observation.Count >= 2);
			for (std::size_t I = 0; I < Observation.Count; ++I)
				CHECK(Observation.Receipts[I]->Identity.GeometryRevision != ObsoleteRevision);
			CHECK(!Fixture.App().GetLastException());
			std::puts("NATIVE_GEOMETRY_NESTED obsolete_outer_receipt_absent=1 nested_canonical_and_native_win=1");
		}

		void NativeCollectionRectangles()
		{
			TNativeFixtureLease<TDpiFixtureTag> Fixture;
			auto& Form = *Fixture.Host();
			Form.SetGeometry(TFormGeometry{ { 100, 100 }, { 641, 479 } });
			auto& Toolbar = Form.Create<TToolBar>();
			Toolbar.Parent = &Form;
			Toolbar.AddItem(TToolBarButtonStyle::Push).SetLocalCaption(L"Measured item");
			auto& Status = Form.Create<TStatusBar>();
			Status.Parent = &Form;
			auto& List = Form.Create<TListView>();
			List.Parent = &Form;
			List.SetAlign(TAlign::Client);
			List.SetItems(TListItemCollection(std::array{ TListViewItem{ "item", L"Measured row" } }));
			CHECK(!Form.GetMinimumClientPixelSize());
			CHECK(!Toolbar.GetItemRect(0) && !Status.GetPanelRect(0) && !List.GetItemRect("item"));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Toolbar.GetItemRect(1);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Status.GetPanelRect(1);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					List.GetItemRect("missing");
				}));
			CHECK(!Form.HandleAllocated() && !Toolbar.HandleAllocated() && !Status.HandleAllocated() && !List.HandleAllocated());
			RealizeHost(Form, TDesktopPolicy::Hidden);
			CHECK(Form.GetMinimumClientPixelSize().has_value());
			const auto CheckNative = [](std::optional<TPixelBounds> Bounds, RECT Native)
			{
				CHECK(Bounds.has_value());
				CHECK(Bounds == TPixelBounds(Native.left, Native.top, Native.right - Native.left, Native.bottom - Native.top));
			};
			RECT Native{};
			CHECK(SendMessageW(Toolbar.GetHandle(), TB_GETITEMRECT, 0, reinterpret_cast<LPARAM>(&Native)));
			CheckNative(Toolbar.GetItemRect(0), Native);
			CHECK(SendMessageW(Status.GetHandle(), SB_GETRECT, 0, reinterpret_cast<LPARAM>(&Native)));
			CheckNative(Status.GetPanelRect(0), Native);
			Native = { LVIR_BOUNDS };
			CHECK(SendMessageW(List.GetHandle(), LVM_GETITEMRECT, 0, reinterpret_cast<LPARAM>(&Native)));
			CheckNative(List.GetItemRect("item"), Native);
			Form.ReleaseHandle();
			CHECK(!Form.GetMinimumClientPixelSize());
			CHECK(!Toolbar.GetItemRect(0) && !Status.GetPanelRect(0) && !List.GetItemRect("item"));
			CHECK(!Form.HandleAllocated() && !Fixture.App().GetLastException());
		}

		void NativeDesignClientSize()
		{
			TNativeFixtureLease<TDpiFixtureTag> Fixture;
			auto& Form = *Fixture.Host();
			Form.SetGeometry(TFormGeometry{ { 100, 100 }, { 641, 479 } });
			auto& Surface = Form.Create<TDesignSurface>();
			Surface.Parent = &Form;
			Surface.SetGeometry(TChildGeometry{ { 0, 0 }, 641, 479 });
			CHECK(!Surface.GetFormClientPixelSize() && !Form.HandleAllocated() && !Surface.HandleAllocated());
			CHECK(!Detail::TControlAccess::MeasureViewPixels(Surface, Surface, true));
			RealizeHost(Form, TDesktopPolicy::Hidden);
			CHECK(!Surface.GetFormClientPixelSize());
			auto Root = MakeComponent<TForm>(TConstructionContext(Form.GetContext(), TConstructionMode::Design()));
			Root->SetGeometry(TFormGeometry{ { 100, 100 }, { 320, 240 } });
			Surface.Attach(*Root);
			CHECK(!Surface.GetFormClientPixelSize() && !Root->HandleAllocated());
			CHECK((Surface.GetFormClientSize() == TLogicalSize{ 320, 240 }));
			Surface.RefreshView();
			CHECK(Surface.GetFormClientPixelSize() == LogicalToPixels(TLogicalSize{ 320, 240 }, *Root->GetWindowDpi()));
			const auto Measured = Detail::TControlAccess::MeasureViewPixels(*Root, Surface, true);
			CHECK(Measured && Measured->Width == Surface.GetFormClientPixelSize()->Width &&
				Measured->Height == Surface.GetFormClientPixelSize()->Height);
			Surface.SuspendView();
			CHECK(!Surface.GetFormClientPixelSize());
			CHECK(!Detail::TControlAccess::MeasureViewPixels(*Root, Surface, true));
			Surface.Detach();
			CHECK(!Surface.GetFormClientPixelSize() && !Fixture.App().GetLastException());
		}

		struct TCreationBoundsObserver
		{
			HWND Parent = nullptr, Child = nullptr;
			UINT Id;
			std::optional<TPixelBounds> First;
			unsigned Creations = 0, Transitions = 0;

			explicit TCreationBoundsObserver(TForm& Form, UINT ControlId)
				: Parent(Form.GetHandle())
				, Id(ControlId)
			{
				CHECK(SetWindowSubclass(Parent, ParentMessage, 0x7D6, reinterpret_cast<DWORD_PTR>(this)));
			}

			~TCreationBoundsObserver()
			{
				if (Child)
					RemoveWindowSubclass(Child, ChildMessage, 0x7D7);
				if (Parent)
					RemoveWindowSubclass(Parent, ParentMessage, 0x7D6);
			}

			TPixelBounds Read(HWND Window) const
			{
				RECT R{};
				CHECK(GetWindowRect(Window, &R));
				SetLastError(0);
				CHECK(MapWindowPoints(HWND_DESKTOP, Parent, reinterpret_cast<POINT*>(&R), 2) || !GetLastError());
				return { R.left, R.top, R.right - R.left, R.bottom - R.top };
			}

			static LRESULT CALLBACK ParentMessage(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Subclass, DWORD_PTR Data)
			{
				auto& Self = *reinterpret_cast<TCreationBoundsObserver*>(Data);
				if (Message == WM_PARENTNOTIFY && LOWORD(W) == WM_CREATE && HIWORD(W) == Self.Id)
				{
					Self.Child = reinterpret_cast<HWND>(L);
					Self.First = Self.Read(Self.Child);
					++Self.Creations;
					CHECK(SetWindowSubclass(Self.Child, ChildMessage, 0x7D7, Data));
				}
				const auto Result = DefSubclassProc(Window, Message, W, L);
				if (Message == WM_NCDESTROY)
				{
					RemoveWindowSubclass(Window, ParentMessage, Subclass);
					Self.Parent = nullptr;
				}
				return Result;
			}

			static LRESULT CALLBACK ChildMessage(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Subclass, DWORD_PTR Data)
			{
				auto& Self = *reinterpret_cast<TCreationBoundsObserver*>(Data);
				const auto Result = DefSubclassProc(Window, Message, W, L);
				if (Message == WM_WINDOWPOSCHANGED && Self.Read(Window) != Self.First.value())
					++Self.Transitions;
				if (Message == WM_NCDESTROY)
				{
					RemoveWindowSubclass(Window, ChildMessage, Subclass);
					Self.Child = nullptr;
				}
				return Result;
			}
		};

		void RecreatedChildStartsAtAssignedBounds()
		{
			TNativeFixtureLease<TDpiFixtureTag> Fixture;
			auto& Form = *Fixture.Host();
			Form.SetGeometry(TFormGeometry{ { 100, 100 }, { 641, 479 } });
			auto& Leading = Form.Create<TPanel>();
			Leading.Parent = &Form;
			Leading.SetAlign(TAlign::Left);
			Leading.SetGeometry(TChildGeometry{ { 7, 9 }, 37, 80 });
			auto& Child = Form.Create<TPanel>();
			Child.Parent = &Form;
			Child.SetAlign(TAlign::Left);
			Child.ControlId = 0x7D6;
			Child.SetGeometry(TChildGeometry{ { 11, 13 }, 45, 90 });
			RealizeHost(Form, TDesktopPolicy::Hidden);
			const auto Canonical = Child.GetGeometry();
			const auto BeforeGeneration = Detail::TLayoutTestAccess::FailureState(Child).NativeGeneration;
			Child.ReleaseHandle();
			TCreationBoundsObserver Observer(Form, Child.GetControlId());
			Child.Realize();
			RECT Client{};
			CHECK(GetClientRect(Form.GetHandle(), &Client));
			const auto Dpi = *Form.GetWindowDpi();
			const auto FirstEdge = LogicalToPixels(TLogicalPoint{ 37, 0 }, Dpi).X;
			const auto LastEdge = LogicalToPixels(TLogicalPoint{ 82, 0 }, Dpi).X;
			const TPixelBounds Expected{ FirstEdge, 0, LastEdge - FirstEdge, static_cast<int>(Client.bottom) };
			CHECK(Observer.Creations == 1 && Observer.First == Expected);
			CHECK(Child.GetNativeBounds() == Observer.First && Observer.Transitions == 0);
			CHECK(Child.GetGeometry() == Canonical && Detail::TLayoutTestAccess::FailureState(Child).NativeGeneration > BeforeGeneration);
			CHECK(!Fixture.App().GetLastException());
			std::printf("CHILD_CREATION_LAYOUT first_equals_assigned=1 geometry_transitions=%u canonical_preserved=1\n", Observer.Transitions);
		}

		class TDpiButton final : public TButton
		{
		public:
			explicit TDpiButton(TConstructionKey Key)
				: TButton(Key)
			{
			}

			std::function<void()> OnSize;
			std::function<void(const TPresentationChange&)> OnPresentation;

		protected:
			void Resize(TPixelSize) override
			{
				if (OnSize)
					OnSize();
			}

			void PresentationChanged(const TPresentationChange& Change) override
			{
				if (OnPresentation)
					OnPresentation(Change);
			}
		};

		void PendingDpiInput()
		{
			TNativeFixtureLease<TDpiFixtureTag> F;
			auto& Form = *F.Host();
			auto& Button = Form.Create<TDpiButton>();
			Button.Parent = &Form;
			Button.SetGeometry(TChildGeometry{ { 17, 23 }, 101, 31 });
			RealizeHost(Form, TDesktopPolicy::Hidden);
			const auto RootWindow = Form.GetHandle(), ButtonWindow = Button.GetHandle();
			const auto RootGeometry = Form.GetGeometry(), ButtonGeometry = Button.GetGeometry();
			const auto RootNative = Detail::TLayoutTestAccess::FailureState(Form).NativeGeneration;
			const auto ButtonNative = Detail::TLayoutTestAccess::FailureState(Button).NativeGeneration;
			const auto Generation = Detail::TFormTestAccess::PresentationGeneration(Form) + 1;
			unsigned Presentations = 0, Clicks = 0;
			Button.OnPresentation = [&](const TPresentationChange& Change)
			{
				++Presentations;
				CHECK(Change.Generation == Generation && Change.Dpi == Form.GetWindowDpi().value());
			};
			Button.GetOnClick().BindRuntime(Form,
				[&](TComponent&)
				{
					++Clicks;
					CHECK(Presentations == 1);
					CHECK(Form.GetGeometry() == RootGeometry && Button.GetGeometry() == ButtonGeometry);
				});
			Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(Form);
			const auto Message = Detail::TFormTestAccess::DpiCompletionMessageId();
			MSG Posted{};
			CHECK(PeekMessageW(&Posted, RootWindow, Message, Message, PM_NOREMOVE));
			CHECK(Posted.wParam == Generation && !Presentations && !Clicks);
			NativeSendMessage(ButtonWindow, BM_CLICK, 0, 0);
			std::printf("DPI_PENDING_INPUT phase=after_send posted_generation=%llu presentations=%u clicks=%u\n", Generation, Presentations, Clicks);
			CHECK(Clicks == 1);
			if (Clicks != 1)
				throw TScenarioFailure{};
			CHECK(Presentations == 1);
			CHECK(Form.GetHandle() == RootWindow && Button.GetHandle() == ButtonWindow);
			CHECK(Detail::TLayoutTestAccess::FailureState(Form).NativeGeneration == RootNative);
			CHECK(Detail::TLayoutTestAccess::FailureState(Button).NativeGeneration == ButtonNative);
			CHECK(Form.GetGeometry() == RootGeometry && Button.GetGeometry() == ButtonGeometry);
			MSG Stale{};
			CHECK(PeekMessageW(&Stale, RootWindow, Message, Message, PM_REMOVE));
			CHECK(Stale.wParam == Posted.wParam && Stale.lParam == Posted.lParam);
			DispatchMessageW(&Stale);
			CHECK(Presentations == 1 && Clicks == 1 && !F.App().GetLastException() && !F.App().GetLastDeferredFailure());
			Button.OnPresentation = {};
			std::puts("DPI_PENDING_INPUT completed_before_input=1 old_packet_inert=1 input_once=1 stable_native_identity=1 canonical_preserved=1");
		}

		struct TDpiCompletionObserver
		{
			std::uint64_t Current = 0;
			unsigned Messages = 0;

			static LRESULT CALLBACK Message(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
			{
				auto& Self = *reinterpret_cast<TDpiCompletionObserver*>(Data);
				if (Message == Detail::TFormTestAccess::DpiCompletionMessageId())
				{
					const auto Previous = std::exchange(Self.Current, static_cast<std::uint64_t>(W));
					++Self.Messages;
					const auto Result = DefSubclassProc(Window, Message, W, L);
					Self.Current = Previous;
					return Result;
				}
				if (Message == WM_NCDESTROY)
					CHECK(RemoveWindowSubclass(Window, TDpiCompletionObserver::Message, Id));
				return DefSubclassProc(Window, Message, W, L);
			}

			void Install(TForm& Form)
			{
				CHECK(SetWindowSubclass(Form.GetHandle(), Message, 0x7D5, reinterpret_cast<DWORD_PTR>(this)));
			}
		};

		void PumpDpiCompletion(TForm& Form, unsigned& Calls, unsigned Expected)
		{
			struct TExpected
			{
				unsigned& Calls;
				unsigned Expected;
			} State{ Calls, Expected };

			Detail::TFormTestAccess::WithPump(
				Form,
				+[](TForm& F, Detail::TPumpFrame& Pump, void* Data)
				{
					auto& S = *static_cast<TExpected*>(Data);
					int Quit = 0;
					while (S.Calls < S.Expected)
						CHECK(Detail::TFormTestAccess::PumpStep(F, Pump, Quit));
				},
				&State);
		}

#include "dpi_input_tests.inc"
#include "dpi_publication_tests.inc"

		void NativeDpiReadback()
		{
			TNativeFixtureLease<TDpiFixtureTag> F;
			auto& Form = *F.Host();
			CHECK(!Form.GetWindowDpi());
			CHECK(!Form.GetNativeBounds());
			CHECK(!Form.HandleAllocated());
			auto& Child = Form.Create<TDpiButton>();
			Child.Parent = &Form;
			Child.SetGeometry(Dcl::TChildGeometry{ { 7, 11 }, 81, 29 });
			CHECK(!Child.GetWindowDpi());
			CHECK(!Child.GetNativeBounds() && !Child.HandleAllocated());
			CHECK(AreDpiAwarenessContextsEqual(GetThreadDpiAwarenessContext(), DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2));
			const TFormGeometry OffDesktop{ { 100000, 100000 }, { 640, 480 } };
			Form.SetGeometry(OffDesktop);
			RealizeHost(Form, TDesktopPolicy::Hidden);
			CHECK(Form.GetGeometry() == TControlGeometry(OffDesktop));
			const auto Placed = *Form.GetNativeBounds();
			RECT AuthoredRect{ 100000, 100000, 100000 + Placed.Width, 100000 + Placed.Height };
			MONITORINFO Monitor{ sizeof(Monitor) };
			CHECK(GetMonitorInfoW(MonitorFromRect(&AuthoredRect, MONITOR_DEFAULTTONEAREST), &Monitor));
			CHECK(Placed.Left >= Monitor.rcWork.left && Placed.Top >= Monitor.rcWork.top);
			CHECK(Placed.Left + Placed.Width <= Monitor.rcWork.right && Placed.Top + Placed.Height <= Monitor.rcWork.bottom);
			CHECK((TPixelPoint{ Placed.Left, Placed.Top } != OffDesktop.DesktopPosition));
			std::printf("INITIAL_PLACEMENT authored=100000,100000 assigned=%d,%d canonical_preserved=1\n", Placed.Left, Placed.Top);

			// The nearest display to the off-desktop rectangle may have a different DPI.
			// Start the fixed-position frame checks on their destination display.
			Form.ReleaseHandle();
			Form.SetGeometry(TFormGeometry{ { 100, 100 }, OffDesktop.ClientSize });
			RealizeHost(Form, TDesktopPolicy::Hidden);
			CHECK(AreDpiAwarenessContextsEqual(GetWindowDpiAwarenessContext(Form.GetHandle()), DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2));
			const auto RootDpi = Form.GetWindowDpi(), ChildDpi = Child.GetWindowDpi();
			CHECK(RootDpi && ChildDpi);
			CHECK(RootDpi->Value == GetDpiForWindow(Form.GetHandle()));
			CHECK(ChildDpi->Value == GetDpiForWindow(Child.GetHandle()));
			CHECK(RootDpi == ChildDpi);
			const auto ChildPixels = LogicalToPixels(TLogicalBounds{ 7, 11, 81, 29 }, *RootDpi);
			CHECK(Child.GetNativeBounds() == ChildPixels);
			std::printf("NATIVE_DPI root=%u child=%u awareness=PerMonitorV2\n", RootDpi->Value, ChildDpi->Value);
			const TLogicalSize AuthoredClient{ 641, 479 };
			constexpr std::array Dpis{ 96u, 120u, 144u, 192u };
			constexpr std::array ClientPixels{ TPixelSize{ 641, 479 }, TPixelSize{ 801, 599 }, TPixelSize{ 962, 719 }, TPixelSize{ 1282, 958 } };
			for (const bool HasMenu : { false, true })
			{
				if (HasMenu)
				{
					auto& Menu = Form.Create<TMainMenu>();
					Menu.AddItem(TMenuItemKind::Command).Caption = L"File";
					Form.SetMainMenu(TComponentRef<TMainMenu>(Menu));
				}
				const auto Style = static_cast<DWORD>(GetWindowLongPtrW(Form.GetHandle(), GWL_STYLE));
				const auto Extended = static_cast<DWORD>(GetWindowLongPtrW(Form.GetHandle(), GWL_EXSTYLE));
				CHECK((Style & WS_CAPTION) == WS_CAPTION && (Style & WS_THICKFRAME));
				CHECK((GetMenu(Form.GetHandle()) != nullptr) == HasMenu);
				for (std::size_t I = 0; I < Dpis.size(); ++I)
				{
					const auto Outer = Detail::FormOuterPixelSize(AuthoredClient, TDpi(Dpis[I]), Style, Extended, HasMenu);
					const auto Frame = Detail::FormOuterPixelSize({ 0, 0 }, TDpi(Dpis[I]), Style, Extended, HasMenu);
					CHECK(Outer.Width - Frame.Width == ClientPixels[I].Width);
					CHECK(Outer.Height - Frame.Height == ClientPixels[I].Height);
					std::printf("CLIENT_FRAME_PLAN dpi=%u menu=%d client=%dx%d outer=%dx%d\n", Dpis[I], HasMenu, ClientPixels[I].Width,
						ClientPixels[I].Height, Outer.Width, Outer.Height);
				}
				const auto ActualPlan = Detail::FormOuterPixelSize(AuthoredClient, *RootDpi, Style, Extended, HasMenu);
				Form.SetGeometry(TFormGeometry{ { 100, 100 }, AuthoredClient });
				CHECK((Form.GetGeometry() == TControlGeometry(TFormGeometry{ { 100, 100 }, AuthoredClient })));
				CHECK((Form.GetNativeBounds() == TPixelBounds{ 100, 100, ActualPlan.Width, ActualPlan.Height }));
				CHECK(Child.GetNativeBounds() == ChildPixels);
				RECT Client{};
				CHECK(GetClientRect(Form.GetHandle(), &Client));
				CHECK((TPixelSize{ Client.right - Client.left, Client.bottom - Client.top } == LogicalToPixels(AuthoredClient, *RootDpi)));
				std::printf("CLIENT_FRAME_NATIVE dpi=%u menu=%d client=%ldx%ld\n", RootDpi->Value, HasMenu, Client.right - Client.left,
					Client.bottom - Client.top);
				for (const auto Dpi : Dpis)
				{
					SIZE Native{};
					CHECK(NativeSendMessage(Form.GetHandle(), WM_GETDPISCALEDSIZE, Dpi, reinterpret_cast<LPARAM>(&Native)));
					const auto Expected = Detail::FormOuterPixelSize(AuthoredClient, TDpi(Dpi), Style, Extended, HasMenu);
					CHECK(Native.cx == Expected.Width && Native.cy == Expected.Height);
				}
			}
			auto& Menu = *Form.GetMainMenu().Get();
			Menu.GetItem(0).SetCaption(L"File actions");
			Menu.AddItem(TMenuItemKind::Command).Caption = L"Edit actions";
			Menu.AddItem(TMenuItemKind::Command).Caption = L"View actions";
			const TFormGeometry Narrow{ { 100, 100 }, { 130, 479 } };
			Form.SetGeometry(Narrow);
			RECT First{}, Last{}, Client{};
			CHECK(GetMenuItemRect(Form.GetHandle(), GetMenu(Form.GetHandle()), 0, &First));
			CHECK(GetMenuItemRect(Form.GetHandle(), GetMenu(Form.GetHandle()), 2, &Last));
			CHECK(Last.top > First.top);
			CHECK(GetClientRect(Form.GetHandle(), &Client));
			const auto ExpectedNarrow = LogicalToPixels(Narrow.ClientSize, *RootDpi);
			CHECK(Client.right == ExpectedNarrow.Width && Client.bottom == ExpectedNarrow.Height);
			CHECK(Form.GetGeometry() == TControlGeometry(Narrow));
			SIZE WrappedSize{};
			CHECK(NativeSendMessage(Form.GetHandle(), WM_GETDPISCALEDSIZE, RootDpi->Value, reinterpret_cast<LPARAM>(&WrappedSize)));
			const auto WrappedBounds = *Form.GetNativeBounds();
			CHECK(WrappedSize.cx == WrappedBounds.Width && WrappedSize.cy == WrappedBounds.Height);
			std::printf("CLIENT_FRAME_WRAPPED dpi=%u client=%ldx%ld row_delta=%ld outer=%dx%d\n", RootDpi->Value, Client.right, Client.bottom,
				Last.top - First.top, WrappedBounds.Width, WrappedBounds.Height);

			// Exercise completion publication in the existing hidden HWND. These are
			// message-boundary checks, not evidence of physical desktop interaction.
			const auto NativePosition = TPixelPoint{ WrappedBounds.Left + 7, WrappedBounds.Top + 9 };
			const auto BeforeMoveRevision = Detail::TLayoutTestAccess::GeometryRevision(Form);
			CHECK(SetWindowPos(Form.GetHandle(), nullptr, NativePosition.X, NativePosition.Y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE));
			auto Moved = Narrow;
			Moved.DesktopPosition = NativePosition;
			CHECK(Form.GetGeometry() == TControlGeometry(Moved));
			CHECK(Detail::TLayoutTestAccess::GeometryRevision(Form) == BeforeMoveRevision + 1);
			NativeSendMessage(Form.GetHandle(), WM_ENTERSIZEMOVE, 0, 0);
			RECT Moving{};
			CHECK(GetWindowRect(Form.GetHandle(), &Moving));
			NativeSendMessage(Form.GetHandle(), WM_MOVING, 0, reinterpret_cast<LPARAM>(&Moving));
			CHECK(Form.GetGeometry() == TControlGeometry(Moved));
			NativeSendMessage(Form.GetHandle(), WM_EXITSIZEMOVE, 0, 0);
			CHECK(Form.GetGeometry() == TControlGeometry(Moved));
			CHECK(Detail::TLayoutTestAccess::GeometryRevision(Form) == BeforeMoveRevision + 1);
			NativeSendMessage(Form.GetHandle(), WM_ENTERSIZEMOVE, 0, 0);
			RECT Sizing{};
			CHECK(GetWindowRect(Form.GetHandle(), &Sizing));
			NativeSendMessage(Form.GetHandle(), WM_SIZING, WMSZ_BOTTOMRIGHT, reinterpret_cast<LPARAM>(&Sizing));
			CHECK(SetWindowPos(
				Form.GetHandle(), nullptr, 0, 0, WrappedBounds.Width + 3, WrappedBounds.Height + 5, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
			CHECK(GetClientRect(Form.GetHandle(), &Client));
			CHECK(Form.GetGeometry() == TControlGeometry(Moved));
			NativeSendMessage(Form.GetHandle(), WM_EXITSIZEMOVE, 0, 0);
			auto Resized = Moved;
			Resized.ClientSize = PixelsToLogical(TPixelSize{ Client.right, Client.bottom }, *RootDpi);
			CHECK(Form.GetGeometry() == TControlGeometry(Resized));
			CHECK(Detail::TLayoutTestAccess::GeometryRevision(Form) == BeforeMoveRevision + 2);
			const auto CompletedBounds = Form.GetNativeBounds();
			NativeSendMessage(Form.GetHandle(), WM_EXITSIZEMOVE, 0, 0);
			CHECK(Form.GetGeometry() == TControlGeometry(Resized) && Form.GetNativeBounds() == CompletedBounds);
			CHECK(Detail::TLayoutTestAccess::GeometryRevision(Form) == BeforeMoveRevision + 2);
			const auto RootWindow = Form.GetHandle(), ChildWindow = Child.GetHandle();
			const auto ChildCanonical = Child.GetGeometry();
			unsigned Completions = 0, Presentations = 0;
			TDpiCompletionObserver Observer;
			Observer.Install(Form);
			const auto Generation = Detail::TFormTestAccess::PresentationGeneration(Form);
			Child.OnPresentation = [&](const TPresentationChange& Change)
			{
				++Presentations;
				CHECK(Change.Flags == TPresentationChangeFlags::Dpi && Change.Dpi == *RootDpi);
				CHECK(Change.Generation == Generation + Presentations && Change.Generation == Observer.Current);
				CHECK(Child.GetNativeBounds() == ChildPixels && Child.GetGeometry() == ChildCanonical);
				CHECK(Form.GetGeometry() == TControlGeometry(Resized) && !Child.GetLayoutPending());
			};
			Child.OnSize = [&]
			{
				++Completions;
				CHECK(Presentations == Completions);
				CHECK(Form.GetGeometry() == TControlGeometry(Resized) && Child.GetGeometry() == ChildCanonical);
				CHECK(Form.GetHandle() == RootWindow && Child.GetHandle() == ChildWindow);
				CHECK(Form.GetWindowDpi() == RootDpi && Child.GetWindowDpi() == RootDpi);
				CHECK(Child.GetNativeBounds() == ChildPixels);
				CHECK(Detail::TFormTestAccess::PresentationGeneration(Form) == Generation + Completions);
				CHECK(Observer.Current == Generation + Completions);
			};
			for (unsigned I = 0; I < 8; ++I)
			{
				Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(Form);
				CHECK(Completions == I);
				PumpDpiCompletion(Form, Completions, I + 1);
			}
			Child.OnSize = {};
			Child.OnPresentation = {};
			CHECK(Completions == 8 && Presentations == 8);
			CHECK(Form.GetGeometry() == TControlGeometry(Resized) && Child.GetGeometry() == ChildCanonical);
			std::printf("CURRENT_DPI_SUBTREE dpi=%u completed_generations=%u stable_hwnds=1 canonical_preserved=1\n", RootDpi->Value, Completions);
			Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(Form);
			const auto StaleGeneration = Detail::TFormTestAccess::PresentationGeneration(Form);
			Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(Form);
			const auto CurrentGeneration = Detail::TFormTestAccess::PresentationGeneration(Form);
			CHECK(CurrentGeneration == StaleGeneration + 1);
			unsigned CurrentCalls = 0, CurrentPresentations = 0;
			Child.OnPresentation = [&](const TPresentationChange& Change)
			{
				++CurrentPresentations;
				CHECK(Change.Generation == CurrentGeneration && Observer.Current == CurrentGeneration);
			};
			Child.OnSize = [&]
			{
				++CurrentCalls;
				CHECK(Observer.Current == CurrentGeneration);
				CHECK(Detail::TFormTestAccess::PresentationGeneration(Form) == CurrentGeneration);
			};
			const auto PreviousMessages = Observer.Messages;
			PumpDpiCompletion(Form, CurrentCalls, 1);
			Child.OnSize = {};
			Child.OnPresentation = {};
			CHECK(CurrentCalls == 1 && CurrentPresentations == 1 && Observer.Messages == PreviousMessages + 2);
			Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(Form);
			const auto DestroyedGeneration = Detail::TFormTestAccess::PresentationGeneration(Form);
			Form.ReleaseHandle();
			CHECK(!Form.HandleAllocated() && !Child.HandleAllocated());
			RealizeHost(Form, TDesktopPolicy::Hidden);
			Observer.Install(Form);
			Detail::TFormTestAccess::QueueProjectionAtCurrentDpi(Form);
			const auto RecreatedGeneration = Detail::TFormTestAccess::PresentationGeneration(Form);
			CHECK(RecreatedGeneration == DestroyedGeneration + 1);
			unsigned RecreatedCalls = 0;
			Child.OnSize = [&]
			{
				++RecreatedCalls;
				CHECK(Observer.Current == RecreatedGeneration);
				CHECK(Form.GetGeometry() == TControlGeometry(Resized) && Child.GetGeometry() == ChildCanonical);
			};
			PumpDpiCompletion(Form, RecreatedCalls, 1);
			Child.OnSize = {};
			CHECK(RecreatedCalls == 1);
			std::printf("QUEUED_DPI_COMPLETION stale_generation_ignored=1 destroy_before_completion=1 native_message_loop=1\n");
			auto& Sibling = Form.Create<TButton>();
			Sibling.Parent = &Form;
			Sibling.Align = TAlign::Top;
			Sibling.SetMinHeight(100);
			Child.Align = TAlign::Top;
			const auto BeforeMinimum = Child.GetMinHeight();
			const auto BeforeMinimumBounds = Child.GetNativeBounds();
			const auto RefuseMinimum = [&](auto&& Attempt)
			{
				bool Refused = false;
				try
				{
					Attempt();
				}
				catch (const std::overflow_error&)
				{
					Refused = true;
				}
				catch (const std::out_of_range&)
				{
					Refused = true;
				}
				CHECK(Refused);
				CHECK(Child.GetMinHeight() == BeforeMinimum && Child.GetNativeBounds() == BeforeMinimumBounds);
			};
			constexpr auto TooLarge = (std::numeric_limits<int>::max)() - 50;
			RefuseMinimum(
				[&]
				{
					Child.SetMinHeight(TooLarge);
				});
			const std::array MinimumPatch{ TPropertyAssignment{ "MinHeight", static_cast<std::int64_t>(TooLarge) } };
			RefuseMinimum(
				[&]
				{
					(void)Child.StaticClass().PrepareEdit(Child, MinimumPatch);
				});
			std::printf("MINIMUM_PREFLIGHT direct_and_prepared_refused=1 canonical_and_native_preserved=1\n");
			Form.ReleaseHandle();
			CHECK(!Form.GetWindowDpi() && !Child.GetWindowDpi());
			CHECK(!Form.GetNativeBounds() && !Child.GetNativeBounds());
		}

		thread_local unsigned* CreationCount = nullptr;

		LRESULT CALLBACK ObserveCreation(int Code, WPARAM W, LPARAM L)
		{
			if (Code == HCBT_CREATEWND)
				++*CreationCount;
			return CallNextHookEx(nullptr, Code, W, L);
		}

		void RefuseUnsupportedHosting()
		{
			std::exception_ptr Failure;
			std::thread Worker(
				[&]
				{
					try
					{
						TUiContext Ui;
						TApplication App(Ui);
						const auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
						for (const auto Context :
							{ DPI_AWARENESS_CONTEXT_UNAWARE, DPI_AWARENESS_CONTEXT_SYSTEM_AWARE, DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE })
						{
							unsigned Created = 0;
							CreationCount = &Created;
							const auto Hook = SetWindowsHookExW(WH_CBT, ObserveCreation, nullptr, GetCurrentThreadId());
							if (!Hook)
								throw std::system_error(GetLastError(), std::system_category(), "Observe refused native creation");
							struct THook
							{
								HHOOK Hook;
								~THook()
								{
									CHECK(UnhookWindowsHookEx(Hook));
									CreationCount = nullptr;
								}
							} HookScope{ Hook };
							const auto Previous = SetThreadDpiAwarenessContext(Context);
							if (!Previous)
								throw std::system_error(GetLastError(), std::system_category(), "Set negative-test DPI context");
							struct TContext
							{
								DPI_AWARENESS_CONTEXT Previous;
								~TContext()
								{
									CHECK(SetThreadDpiAwarenessContext(Previous) != nullptr);
								}
							} ContextScope{ Previous };
							bool Refused = false;
							try
							{
								Form->Realize();
							}
							catch (const TWindowHostingError& Error)
							{
								Refused = true;
								CHECK(Error.GetCode() == TWindowHostingErrorCode::DpiAwareness);
								CHECK(AreDpiAwarenessContextsEqual(Error.GetActualContext(), Context));
								CHECK(std::string_view(Error.what()).find("PerMonitorV2") != std::string_view::npos);
							}
							CHECK(Refused);
							CHECK(!Form->HandleAllocated());
							CHECK(Created == 0);
						}
						CHECK(AreDpiAwarenessContextsEqual(GetThreadDpiAwarenessContext(), DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2));
					}
					catch (...)
					{
						Failure = std::current_exception();
					}
				});
			Worker.join();
			if (Failure)
				std::rethrow_exception(Failure);
		}
	}

	int Units()
	{
		Run("form geometry is typed while base calls validate the component shape",
			[]
			{
				TUiContext Ui;
				TApplication App(Ui);
				auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
				const auto Before = Form->GetGeometry();
				TControl& Base = *Form;
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Base.SetGeometry(TChildGeometry{ { 0, 0 }, 80, 24 });
					}));
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Base.SetGeometry(TManagedGeometry{});
					}));
				CHECK(Form->GetGeometry() == Before && !Form->HandleAllocated());
				Form->SetGeometry(TFormGeometry{ { 12, 14 }, { 320, 240 } });
				CHECK((Form->GetGeometry() == TControlGeometry(TFormGeometry{ { 12, 14 }, { 320, 240 } })) && !Form->HandleAllocated());
			});
		Run("scenario aborts always produce a counted failure",
			[]
			{
				unsigned Count = 0;
				CHECK(CountScenarioAbort(
						  []
						  {
							  throw TScenarioFailure{};
						  },
						  Count) &&
					Count == 1);
				CHECK(CountScenarioAbort(
						  [&]
						  {
							  ++Count;
							  throw TScenarioFailure{};
						  },
						  Count) &&
					Count == 2);
				CHECK(!CountScenarioAbort([] {}, Count) && Count == 2);
				CHECK(Throws<std::runtime_error>(
						  [&]
						  {
							  CountScenarioAbort(
								  []
								  {
									  throw std::runtime_error("unexpected");
								  },
								  Count);
						  }) &&
					Count == 2);
			});
		Run("adornment paint and half-open hits share measured anchors and exact clips",
			[]
			{
				using namespace Detail;
				constexpr COLORREF Color = RGB(10, 30, 60);
				constexpr std::array Expected{ TPixelBounds{ -2, 1, 7, 3 }, TPixelBounds{ -3, 1, 9, 4 }, TPixelBounds{ -4, 1, 11, 5 },
					TPixelBounds{ -5, 1, 14, 6 } };
				std::size_t Index = 0;
				for (const auto Dpi : { 96u, 120u, 144u, 192u })
				{
					const TAdornmentView View{ { -100, -100, 200, 200 }, TDpi(Dpi), 7 };
					const TDesignAdornmentCell Cell{ { -3, 0, 7, 3 }, { 1, 1 }, Color, {} };
					const auto P = ProjectAdornment(Cell, View, 7);
					CHECK(P && P->Bounds == Expected[Index++] && P->Color == Color);
					const auto R = P->Bounds;
					CHECK(PixelContains(R, { R.Left, R.Top }));
					CHECK(PixelContains(R, { R.Left + R.Width - 1, R.Top + R.Height - 1 }));
					CHECK(!PixelContains(R, { R.Left + R.Width, R.Top }));
					CHECK(!PixelContains(R, { R.Left, R.Top + R.Height }));
					CHECK(!ProjectAdornment(Cell, View, 8));
					CHECK(!ProjectAdornment(Cell, {}, 7));
					const TDesignAdornmentCell Clipped{ { -3, -3, 7, 7 }, { 1, 1 }, Color, TPixelBounds{ 1, 1, 1, 1 } };
					CHECK((ProjectAdornment(Clipped, View, 7)->Bounds == TPixelBounds{ 1, 1, 1, 1 }));
					const TDesignAdornmentCell Negative{ { 0, 0, 1, 1 }, { -17, -19 }, Color, {} };
					CHECK(ProjectAdornment(Negative, View, 7)->Bounds.Left == -17);
					CHECK(ProjectAdornment(Negative, View, 7)->Bounds.Top == -19);
				}
				const TAdornmentView View{ { 0, 0, 500, 400 }, TDpi(9600), 4 };
				const TDesignAdornmentCell Huge{ { INT_MIN, INT_MIN, INT_MAX, INT_MAX }, { 1000, 1000 }, Color, {} };
				CHECK((ProjectAdornment(Huge, View, 4)->Bounds == TPixelBounds{ 0, 0, 500, 400 }));
				const TDesignAdornmentCell Beyond{ { 0, 0, 2, 2 }, { INT_MAX, INT_MAX }, Color, {} };
				CHECK(!ProjectAdornment(Beyond, View, 4));
				CHECK(Throws<std::out_of_range>(
					[&]
					{
						ProjectAdornment(Beyond, TAdornmentView{ { INT_MAX, INT_MAX, 2, 2 }, TDpi(96), 4 }, 4);
					}));
				auto Invalid = Huge;
				Invalid.LogicalBounds.Width = 0;
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						ProjectAdornment(Invalid, View, 4);
					}));
				Invalid = Huge;
				Invalid.PixelClip = TPixelBounds{ 0, 0, -1, 1 };
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						ProjectAdornment(Invalid, View, 4);
					}));
				const TDesignAdornmentCell Exact{ { 0, 0, 1, 1 }, { 0, 0 }, Color, {} };
				const auto Pixels = ProjectAdornment(Exact, TAdornmentView{ { 0, 0, 20, 20 }, TDpi(144), 3 }, 3);
				CHECK(PixelContains(Pixels->Bounds, { 1, 1 }));
				CHECK((PixelsToLogical(TPixelPoint{ 1, 1 }, TDpi(144)) == TLogicalPoint{ 1, 1 }));
				CHECK(!PixelContains(Pixels->Bounds, { 2, 1 }));
			});
		Run("logical/pixel signed rounding and inverse", SignedRounding);
		Run("shared edge projection and exact representable round trips", SharedEdges);
		Run("fractional layout edges retain logical fractions and native measurements", FractionalLayoutEdges);
		Run("DPI and geometry limits refuse overflow", Limits);
		Run("drag deltas use the fixed pixel anchor without fractional DPI drift",
			[]
			{
				constexpr TPixelPoint Start{ 101, -77 };
				constexpr std::array Dpis{ 96u, 120u, 144u, 192u }, Expected{ 7u, 6u, 5u, 4u };
				for (std::size_t I = 0; I < Dpis.size(); ++I)
				{
					const auto Delta = static_cast<int>(Expected[I]);
					CHECK((Detail::DragDelta(Start, { 108, -70 }, TDpi(Dpis[I])) == TLogicalPoint{ Delta, Delta }));
					CHECK((Detail::DragDelta(Start, { 94, -84 }, TDpi(Dpis[I])) == TLogicalPoint{ -Delta, -Delta }));
				}
				const TLogicalPoint Original{ 17, 19 };
				for (int I = 0; I < 100; ++I)
				{
					const auto Delta = Detail::DragDelta(Start, { Start.X + I % 31, Start.Y - I % 23 }, TDpi(144));
					const TLogicalPoint Moved{ Original.X + Delta.X, Original.Y + Delta.Y };
					CHECK(Moved.X >= Original.X && Moved.Y <= Original.Y);
					const auto Back = Detail::DragDelta(Start, Start, TDpi(144));
					CHECK((TLogicalPoint{ Original.X + Back.X, Original.Y + Back.Y } == Original));
				}
				CHECK(Throws<std::out_of_range>(
					[]
					{
						Detail::DragDelta({ INT_MIN, 0 }, { INT_MAX, 0 }, TDpi(144));
					}));
			});
		Run("off-desktop placement preserves authored geometry", DesktopPlacement);
		Run("native form constraints require an exact current per-request receipt",
			[]
			{
				using namespace Detail;
				const TNativeGeometryIdentity Identity{ 17, 3, 5, 7, TDpi(144) };
				const TNativeGeometryReceipt Minimum{ Identity, { 17, 429 }, { 136, 429 }, TNativeGeometrySource::DefaultProcessing };
				CHECK(FormClientSizeMatches({ 1, 390 }, { 120, 390 }, { 17, 429 }, { 136, 429 }, Minimum, Identity));
				CHECK(!FormClientSizeMatches({ 1, 390 }, { 120, 390 }, { 17, 429 }, { 137, 429 }, Minimum, Identity));
				CHECK(!FormClientSizeMatches({ 1, 390 }, { 120, 389 }, { 17, 429 }, { 136, 429 }, Minimum, Identity));
				CHECK(!FormClientSizeMatches({ 1, 390 }, { 120, 390 }, { 18, 429 }, { 136, 429 }, Minimum, Identity));
				CHECK(!FormClientSizeMatches({ 1, 390 }, { 120, 390 }, { 17, 429 }, { 136, 429 }, {}, Identity));
				CHECK(FormClientSizeMatches({ 300, 390 }, { 300, 390 }, { 316, 429 }, { 316, 429 }, {}, Identity));
				for (unsigned Field = 0; Field < 5; ++Field)
				{
					auto Stale = Identity;
					if (Field == 0)
						++Stale.Window;
					if (Field == 1)
						++Stale.Generation;
					if (Field == 2)
						++Stale.Request;
					if (Field == 3)
						++Stale.GeometryRevision;
					if (Field == 4)
						Stale.Dpi = TDpi(192);
					CHECK(!FormClientSizeMatches({ 1, 390 }, { 120, 390 }, { 17, 429 }, { 136, 429 }, Minimum, Stale));
				}
				for (const auto Dpi : { 96u, 144u, 480u })
					for (const auto Source : { TNativeGeometrySource::Entry, TNativeGeometrySource::DefaultProcessing })
					{
						auto Current = Identity;
						Current.Dpi = TDpi(Dpi);
						const TNativeGeometryReceipt Maximum{ Current, { 100016, 279 }, { 65535, 279 }, Source };
						CHECK(FormClientSizeMatches({ 100000, 240 }, { 65519, 240 }, { 100016, 279 }, { 65535, 279 }, Maximum, Current));
						CHECK(!FormClientSizeMatches({ 100000, 240 }, { 65519, 239 }, { 100016, 279 }, { 65535, 279 }, Maximum, Current));
						const TNativeGeometryReceipt Both{ Current, { 17, 2039 }, { 136, 1460 }, Source };
						CHECK(FormClientSizeMatches({ 1, 2000 }, { 120, 1421 }, { 17, 2039 }, { 136, 1460 }, Both, Current));
						CHECK(!FormClientSizeMatches({ 1, 2000 }, { 120, 1421 }, { 17, 2039 }, { 136, 1459 }, Both, Current));
					}
			});
		Run("native collection rectangles follow view lifetime without realization", NativeCollectionRectangles);
		Run("native Design client size distinguishes an absent view", NativeDesignClientSize);
		Run("Runtime and Design frames retain canonical large extents with current native receipts", NativeGeometryNormalization);
		Run("a nested native geometry request cannot publish an obsolete outer receipt", NativeNestedGeometryRequest);
		Run("grid dimensions project logical state and expose only measured rows",
			[]
			{
				constexpr std::array Dpis{ 96u, 120u, 144u, 192u };
				constexpr std::array Dividers{ 121, 151, 182, 242 }, Heights{ 20, 25, 30, 40 }, Offsets{ 17, 21, 26, 34 };
				for (std::size_t I = 0; I < Dpis.size(); ++I)
				{
					const TDpi Dpi(Dpis[I]);
					CHECK(Detail::GridLengthPixels(121, Dpi) == Dividers[I]);
					CHECK(Detail::GridRowHeightPixels(16 * static_cast<int>(Dpis[I]) / 96, Dpi) == Heights[I]);
					CHECK(Detail::GridScrollPixels(17, Dpi, 1000, 100) == Offsets[I]);
					CHECK(Detail::GridScrollPixels(17, Dpi, 20, 100) == 0);
					CHECK(Detail::GridScrollPixels(170, Dpi, 200, 100) == 100);
					CHECK(Detail::GridOffset(Offsets[I], Dpi) == 17);
				}
				CHECK(Throws<std::out_of_range>(
					[]
					{
						Detail::GridLengthPixels(INT_MAX, TDpi(192));
					}));
				for (const auto [Dpi, Height] : std::array<std::pair<TDpi, int>, 2>{ { { TDpi(96), 26 }, { TDpi(144), 39 } } })
				{
					for (const auto [Offset, After] : std::array<std::pair<int, int>, 3>{ { { 17, 69 }, { 50, 102 }, { 10000, 10052 } } })
					{
						CHECK(Detail::GridRefreshScrollOffset(Offset, Dpi, 0, Height) == Offset);
						CHECK(Detail::GridRefreshScrollOffset(Offset, Dpi, 2, Height) == After);
					}
					CHECK(Detail::GridRefreshScrollOffset(100, Dpi, -1, Height) == 74);
				}
				CHECK(Detail::GridRefreshScrollOffset(17, TDpi(144), 2, 40) == 71);
				CHECK(Detail::GridRefreshScrollOffset(100, TDpi(144), -1, 40) == 73);
				CHECK(Throws<std::out_of_range>(
					[]
					{
						Detail::GridRefreshScrollOffset(0, TDpi(96), -1, 26);
					}));
				CHECK(Throws<std::out_of_range>(
					[]
					{
						Detail::GridRefreshScrollOffset(INT_MAX, TDpi(96), 1, 26);
					}));
				TUiContext Ui;
				TApplication App(Ui);
				auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
				Root->Visible = false;
				Root->SetGeometry(TFormGeometry{ { 0, 0 }, { 400, 300 } });
				auto& Grid = Root->Create<TPropertyGrid>();
				Grid.Parent = Root.get();
				Grid.SetPropertySort(TPropertySort::Unsorted);
				Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 90 });
				std::vector<TPropertyGridRow> Rows;
				TPropertyGridRow Parent;
				Parent.Key = "group";
				Parent.Name = L"Group";
				Parent.Editor = TPropertyEditorKind::Parent;
				Rows.push_back(Parent);
				for (int I = 0; I < 30; ++I)
				{
					TPropertyGridRow Row;
					Row.Key = "r" + std::to_string(I);
					Row.Name = L"Row";
					Row.Parent = "group";
					Rows.push_back(Row);
				}
				Grid.SetRows(Rows);
				CHECK(!Grid.GetRowHeightPixels() && !Grid.GetRowRect("r0") && !Grid.HandleAllocated());
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Grid.GetRowRect("missing");
					}));
				Grid.SetDivider(121);
				CHECK(Grid.SetScrollOffset(17));
				Grid.SetRows(Rows);
				CHECK(Grid.GetScrollOffset() == 17 && !Grid.HandleAllocated());
				Root->Realize();
				CHECK(Grid.GetRowHeightPixels().value() > 0);
				const auto Dpi = Grid.GetWindowDpi().value();
				SCROLLINFO Scroll{ sizeof(Scroll), SIF_ALL };
				CHECK(GetScrollInfo(Grid.GetHandle(), SB_VERT, &Scroll));
				CHECK(Scroll.nPos == Detail::GridLengthPixels(17, Dpi));
				const auto First = Grid.GetRowRect("group").value();
				CHECK(First.Top == -Scroll.nPos && First.Height == Grid.GetRowHeightPixels().value());
				Grid.SetDivider(1000);
				CHECK(Grid.GetDivider() == 1000);
				CHECK(Grid.SetScrollOffset(10000));
				CHECK(GetScrollInfo(Grid.GetHandle(), SB_VERT, &Scroll));
				RECT Client{};
				CHECK(GetClientRect(Grid.GetHandle(), &Client));
				CHECK(Scroll.nPos == static_cast<int>(Rows.size()) * Grid.GetRowHeightPixels().value() - Client.bottom);
				CHECK(Grid.GetScrollOffset() == 10000);
				CHECK(Grid.SelectRow("r10") && Grid.SetScrollOffset(10000));
				Rows[1].Value = L"External update";
				Grid.SetRows(Rows);
				CHECK(Grid.GetScrollOffset() == 10000 && Grid.GetSelectedKey() == "r10" && Grid.FindRow("group")->Expanded);
				CHECK(GetScrollInfo(Grid.GetHandle(), SB_VERT, &Scroll));
				CHECK(Scroll.nPos ==
					Detail::GridScrollPixels(10000, Dpi, static_cast<int>(Rows.size()) * Grid.GetRowHeightPixels().value(), Client.bottom));
				Grid.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 1200 });
				CHECK(Grid.SetScrollOffset(50));
				Grid.SetRows(Rows);
				CHECK(Grid.GetScrollOffset() == 50 && Grid.GetSelectedKey() == "r10" && Grid.FindRow("group")->Expanded);
				CHECK(GetScrollInfo(Grid.GetHandle(), SB_VERT, &Scroll) && Scroll.nPos == 0);
				CHECK(Grid.SetScrollOffset(10000));
				NativeSendMessage(Grid.GetHandle(), WM_DPICHANGED_AFTERPARENT, 0, 0);
				CHECK(Grid.GetScrollOffset() == 10000 && Grid.GetDivider() == 1000);
				CHECK(Grid.SetExpanded("group", false) && !Grid.GetRowRect("r0"));
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Grid.GetRowRect("missing");
					}));
				Root->ReleaseHandle();
				CHECK(!Grid.GetRowHeightPixels() && !Grid.GetRowRect("group"));
				CHECK(Grid.GetDivider() == 1000 && !Grid.HandleAllocated());
				CHECK(!App.GetLastException() && !App.GetLastDeferredFailure());
			});
		Run("recreated aligned child starts at its current assigned rectangle", RecreatedChildStartsAtAssignedBounds);
		Run("status panel widths project cumulative logical edges",
			[]
			{
				const TStatusBarPanelCollection Panels(std::array{ TStatusBarPanel{ L"A", 1 }, TStatusBarPanel{ L"B", 1 }, TStatusBarPanel{ L"C", 1 },
					TStatusBarPanel{ L"D", 1 }, TStatusBarPanel{ L"Stretch", -1 } });
				constexpr std::array Expected{ std::array{ 1, 2, 3, 4, -1 }, std::array{ 1, 3, 4, 5, -1 }, std::array{ 2, 3, 5, 6, -1 },
					std::array{ 2, 4, 6, 8, -1 } };
				std::size_t Index = 0;
				for (const auto Dpi : { 96u, 120u, 144u, 192u })
				{
					const auto Edges = Detail::ProjectStatusBarPanelEdges(Panels, TDpi(Dpi), 100);
					CHECK(std::equal(Edges.begin(), Edges.end(), Expected[Index].begin(), Expected[Index].end()));
					const auto Clipped = Detail::ProjectStatusBarPanelEdges(Panels, TDpi(Dpi), 3);
					CHECK(Clipped.back() == -1);
					for (std::size_t I = 0; I + 1 < Clipped.size(); ++I)
						CHECK(Clipped[I] == std::min(3, Expected[Index][I]));
					++Index;
				}
				CHECK(Panels.GetPanel(0).Width == 1 && Panels.GetPanel(4).Width == -1);
				const TStatusBarPanelCollection Large(std::array{ TStatusBarPanel{ L"Large", INT_MAX } });
				CHECK(Throws<std::out_of_range>(
					[&]
					{
						Detail::ProjectStatusBarPanelEdges(Large, TDpi(192), 100);
					}));
				CHECK(Large.GetPanel(0).Width == INT_MAX);
			});
		Run("logical design grid uses shared edge positions and exact bounded native paint", DesignGridProjection);
		Run("prepared design grids fence surface identity and publish without allocation", DesignGridPublication);
		Run("list columns and optional spacing project explicit logical units",
			[]
			{
				const TListColumnCollection Columns(std::array{
					TListViewColumn{ L"A", 1 }, TListViewColumn{ L"Automatic", -1 }, TListViewColumn{ L"B", 1 }, TListViewColumn{ L"C", 1 } });
				constexpr std::array Expected{ std::array{ 1, 8, 1, 1 }, std::array{ 1, 7, 2, 1 }, std::array{ 2, 6, 1, 2 },
					std::array{ 2, 5, 2, 2 } };
				constexpr std::array Spacing{ TPixelSize{ 80, 90 }, TPixelSize{ 100, 113 }, TPixelSize{ 120, 135 }, TPixelSize{ 160, 180 } };
				std::size_t Index = 0;
				for (const auto Dpi : { 96u, 120u, 144u, 192u })
				{
					Detail::TListColumnWidthProjection Widths(Columns, TDpi(Dpi), 11);
					for (std::size_t I = 0; I < Columns.GetCount(); ++I)
						CHECK(Widths.Advance(Columns.Get(I).Width) == Expected[Index][I]);
					CHECK(Detail::ProjectListIconSpacing(TLogicalSize{ 80, 90 }, TDpi(Dpi)) == Spacing[Index]);
					CHECK(!Detail::ProjectListIconSpacing({}, TDpi(Dpi)));
					++Index;
				}
				CHECK(Columns.Get(1).Width == -1);
				CHECK(Throws<std::out_of_range>(
					[]
					{
						Detail::ProjectListIconSpacing(TLogicalSize{ 32768, 32768 }, TDpi(192));
					}));
				CHECK(Throws<std::out_of_range>(
					[]
					{
						Detail::ProjectListIconSpacing(TLogicalSize{ 65535, 65535 }, TDpi(96));
					}));
				CHECK(Throws<std::out_of_range>(
					[]
					{
						Detail::ProjectListIconSpacing(TLogicalSize{ 4, 4 }, TDpi(48));
					}));
				const TListColumnCollection Large(std::array{ TListViewColumn{ L"Large", INT_MAX } });
				CHECK(Throws<std::out_of_range>(
					[&]
					{
						Detail::TListColumnWidthProjection Widths(Large, TDpi(192), 100);
					}));
				CHECK(Large.Get(0).Width == INT_MAX);
			});
		return Failures == 0 ? 0 : 1;
	}

	int DpiProjection()
	{
		Run("focus changes during pending presentation", PendingPresentationFocus);
		Run("stale DPI notifications complete at the current window scale", DpiInterruptedNotifications);
		Run("DPI events bracket layout and ignore unchanged projections", DpiControlEvents);
		Run("authored supersession preserves native roots and independent member delivery", DpiAuthoredSupersession);
		Run("pending DPI presentation completes before sent input", PendingDpiInput);
		Run("DPI completion admits reentrant input and retains an active paint lease", DpiReentrantInputAndPaint);
		Run("retrieved input completes DPI presentation with its original claims", DpiQueuedInput);
		Run("menu status grid and active page retain distinct presentation identities", DpiMenuStatusGridProjection);
		Run("PMv2 native DPI query without implicit realization", NativeDpiReadback);
		Run("unsupported host contexts refuse before native creation", RefuseUnsupportedHosting);
		return Failures == 0 ? 0 : 1;
	}
} // namespace DclTests::Geometry

#include "image_variants_tests.inc"
