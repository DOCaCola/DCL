#include "../designer/app/appearance_settings.hpp"
#include "designer_fixture.hpp"
#include "scoped_keyboard_state.hpp"
#include "native_geometry_units.hpp"
#include <dcl_example/provider.hpp>
#include <dcl_example/meter.hpp>
#include "designer_command_input.hpp"
#include "designer_toolbox_input.hpp"
#include "designer_context_input.hpp"
#include "designer_test_access.hpp"
#include "../designer/app/shell.hpp"
#include "../src/platform/windows/design_test_access.hpp"
#include "../src/platform/windows/design_grid_geometry.hpp"
#include "../src/form_files/file_bytes.hpp"
#include "test_support.hpp"
#include "native_failure_diagnostics.hpp"
#include "window_image.hpp"
#include "window_capture.hpp"
#include <commctrl.h>
#include <dwmapi.h>
#include <fstream>
#include <functional>
#include <map>

namespace DclTests::Gestures
{
	using namespace Dcl;
	using namespace DclDesigner;
	using namespace DclTests;

	namespace
	{
		using K = TDesignerCommandKey;
		using Access = TDesignerTestAccess;
		LRESULT CALLBACK CaptureHook(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
		LRESULT CALLBACK CommandHook(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

		struct TFixture
		{
			struct TFixtureTag
			{
				static TDesignerHostOptions HostOptions()
				{
					TDesignerHostOptions O;
					O.Components = DclExample::MeterComponents();
					O.AdditionalPresentation = DclExample::MeterPresentation();
					O.ResourceModule = GetModuleHandleW(nullptr);
					return O;
				}
			};

			TDesignerFixtureLease<TFixtureTag> Lease{ true };
			TUiContext& Ui = Lease.Ui();
			TApplication& App = Lease.App();
			TComponentPtr<TDesignerShell>& Shell = Lease.Shell();

			struct THook
			{
				TComponentRef<TWinControl> Control;
				HWND Window;
				SUBCLASSPROC Procedure;
				UINT_PTR Id;

				THook(TWinControl& C, SUBCLASSPROC P, UINT_PTR Key)
					: Control(C)
					, Window(C.GetHandle())
					, Procedure(P)
					, Id(Key)
				{
					if (!SetWindowSubclass(Window, Procedure, Id, 0))
						throw std::runtime_error("Gesture fixture hook installation failed.");
				}

				~THook()
				{
					if (Control && Control.Get()->GetHandle() == Window)
						RemoveWindowSubclass(Window, Procedure, Id);
				}
			};

			std::vector<std::unique_ptr<THook>> Hooks = std::vector<std::unique_ptr<THook>>(0);

			template<class T>
			T& Control(std::string_view Name)
			{
				return RequireComponent<T>(*Shell, Name);
			}

			TTextEdit* CapturePeer_ = nullptr;

			TTextEdit& CapturePeer()
			{
				if (!CapturePeer_)
				{
					CapturePeer_ = &Shell->Create<TTextEdit>();
					CapturePeer_->Visible = false;
					CapturePeer_->Parent = Shell.get();
					CapturePeer_->Realize();
				}
				return *CapturePeer_;
			}

			TTextEdit& Edit(std::string_view Name)
			{
				auto& Grid = Control<TPropertyGrid>("PropertiesGrid");
				Access::InspectorPage(*Shell, false);
				CHECK(Grid.SelectRow("property:" + std::string(Name)) && Grid.BeginEdit());
				return dynamic_cast<TTextEdit&>(*Grid.GetEditControl());
			}

			void Install(TWinControl& Control, SUBCLASSPROC Procedure, UINT_PTR Id)
			{
				Hooks.push_back(std::make_unique<THook>(Control, Procedure, Id));
			}

			void Click(K Key)
			{
				DesignerCommandInput(*Shell, Key);
			}

			TEditingSession& Session()
			{
				return Access::Session(*Shell);
			}

			TDocumentSnapshot Snapshot()
			{
				return Session().GetSnapshot();
			}

			std::string Root()
			{
				return Snapshot().GetDocument().GetData().Root;
			}

			TCanvas& Canvas()
			{
				return Access::Canvas(*Shell);
			}

			TWinControl& Visual(std::string_view Id)
			{
				auto Ref = Access::Preview(*Shell).GetReference<TWinControl>(Id);
				if (!Ref)
					throw std::logic_error("Missing test preview component: " + std::string(Id));
				return *Ref.Get();
			}

			std::string Place(std::string_view Class = "TButton")
			{
				DesignerToolboxInput(*Shell, Class);
				NativeSendMessage(Visual(Root()).GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, NativePointMessage(Visual(Root()), { 25, 35 }));
				return Access::Scene(*Shell).Id;
			}

			void Pointer(UINT Message, POINT P, HWND Window = nullptr)
			{
				NativeSendMessage(Window ? Window : Canvas().GetHandle(), Message, Message == WM_LBUTTONUP ? 0 : MK_LBUTTON, MAKELPARAM(P.x, P.y));
			}

			POINT Body()
			{
				const auto R = Access::Scene(*Shell).Rectangle;
				return { static_cast<LONG>((R.Left + R.Right) / 2), static_cast<LONG>((R.Top + R.Bottom) / 2) };
			}

			POINT Grip(TGrip Role)
			{
				const auto& Current = Access::Scene(*Shell);
				CHECK(Current.AdornmentView && Current.AdornmentView->Generation == Current.NativeGeneration);
				const auto& Shape = Access::Scene(*Shell).Shape;
				for (std::size_t I = 0; I < Shape.GripCount; ++I)
					if (Shape.Grips[I].second == Role)
					{
						auto R = Shape.Grips[I].first;
						return { static_cast<LONG>((R.Left + R.Right) / 2), static_cast<LONG>((R.Top + R.Bottom) / 2) };
					}
				const auto& Scene = Access::Scene(*Shell);
				std::printf("MISSING_GRIP role=%u id=%s selected=%s eligible=%u align=%u rect=%lld,%lld,%lld,%lld viewport=%lld,%lld count=%zu\n",
					static_cast<unsigned>(Role), Scene.Id.c_str(), std::string(Access::Selected(*Shell)).c_str(), Scene.Eligible,
					static_cast<unsigned>(Scene.Align), Scene.Rectangle.Left, Scene.Rectangle.Top, Scene.Rectangle.Right, Scene.Rectangle.Bottom,
					Scene.Viewport.Right, Scene.Viewport.Bottom, Scene.Shape.GripCount);
				throw std::logic_error("Missing requested grip.");
			}

			HWND Plane()
			{
				return FindWindowExW(GetParent(Canvas().GetHandle()), nullptr, L"Dcl.Native.DesignAdornment", nullptr);
			}

			void Down(POINT P, bool Role = false)
			{
				Pointer(WM_LBUTTONDOWN, P, Role ? Plane() : nullptr);
			}

			void Move(POINT P)
			{
				Pointer(WM_MOUSEMOVE, P);
			}

			void Up(POINT P)
			{
				Pointer(WM_LBUTTONUP, P);
			}

			void Patch(std::string_view Id, std::span<const TFormProperty> P)
			{
				auto E = Session().BeginEdit("test fixture");
				E.SetProperties(Id, P);
				Session().Commit(std::move(E));
				Access::Refresh(*Shell);
				Access::Settle(*Shell);
			}
		};

		TGestureBounds Bounds(TFixture& F, std::string_view Id)
		{
			return AuthoredGestureBounds(F.Visual(Id).GetGeometry());
		}

		POINT Offset(TFixture& F, POINT P, int X, int Y)
		{
			const auto Delta = NativePoint(F.Canvas(), { X, Y });
			return { P.x + Delta.x, P.y + Delta.y };
		}

		TPixelBounds ProjectedAuthored(
			TFixture& F, std::string_view Id, const TControlGeometry& Geometry, int DX = 0, int DY = 0, int DW = 0, int DH = 0)
		{
			const auto B = AuthoredGestureBounds(Geometry);
			return NativeBounds(F.Visual(Id),
				{ static_cast<int>(B.Left + DX), static_cast<int>(B.Top + DY), static_cast<int>(B.Width + DW), static_cast<int>(B.Height + DH) });
		}

		std::function<void()> HookAction;

		void Hook()
		{
			auto Call = std::move(HookAction);
			if (Call)
			{
				Call();
			}
		}

		void Arithmetic()
		{
			for (const auto Dpi : { 96u, 120u, 144u, 192u })
			{
				const Detail::TAdornmentView View{ { -100, -100, 400, 400 }, TDpi(Dpi), 5 };
				const auto Shape = Adornment({ 1, 1, 102, 82 }, View, false, RGB(20, 40, 80));
				CHECK(Shape.GripCount == 8 && Shape.Count == 12);
				CHECK(Shape.Projected[0].Bounds.Left == 1 && Shape.Projected[0].Bounds.Top == 1 && Shape.Projected[0].Bounds.Width == 101 &&
					Shape.Projected[0].Bounds.Height == LogicalToPixels(TLogicalSize{ 1, 1 }, TDpi(Dpi)).Height);
				for (std::size_t I = 0; I < Shape.Count; ++I)
					CHECK(Detail::ProjectAdornment(Shape.Cells[I], View, 5).value() == Shape.Projected[I]);
				for (std::size_t I = 0; I < Shape.GripCount; ++I)
				{
					const auto& [R, Role] = Shape.Grips[I];
					CHECK(Shape.Hit({ static_cast<LONG>(R.Left), static_cast<LONG>(R.Top) }) == Role);
					CHECK(Shape.Hit({ static_cast<LONG>(R.Right), static_cast<LONG>(R.Top) }) != Role);
					CHECK(Shape.Hit({ static_cast<LONG>(R.Left), static_cast<LONG>(R.Bottom) }) != Role);
				}
				const auto Clipped = Adornment({ 1, 1, 102, 82 }, Detail::TAdornmentView{ { 1, 1, 1, 1 }, TDpi(Dpi), 5 }, false, 0, TGrip::NW);
				CHECK(Clipped.Hit({ 1, 1 }) == TGrip::NW && Clipped.Hit({ 2, 1 }) == TGrip::None && Clipped.Hit({ 1, 2 }) == TGrip::None);
			}
			for (unsigned A = 0; A < 6; ++A)
				for (auto H : { Detail::TMeasuredHeightKind::None, Detail::TMeasuredHeightKind::LowerBound, Detail::TMeasuredHeightKind::Exact })
				{
					const auto Align = static_cast<TAlign>(A);
					const auto Shape =
						Adornment({ 30, 40, 150, 120 }, Detail::TAdornmentView{ { 0, 0, 500, 500 }, TDpi(96), 1 }, false, 0, TGrip::None, Align, H);
					for (std::size_t I = 0; I < Shape.GripCount; ++I)
					{
						const auto [R, G] = Shape.Grips[I];
						CHECK(AllowsGrip(G, false, Align, H));
						CHECK(Shape.Hit({ static_cast<LONG>((R.Left + R.Right) / 2), static_cast<LONG>((R.Top + R.Bottom) / 2) }) == G);
					}
					CHECK(Shape.Movable == (A == 0));
					const bool Fixed = A == 5 || ((Align == TAlign::Top || Align == TAlign::Bottom) && H == Detail::TMeasuredHeightKind::Exact);
					if (Fixed)
						CHECK(Shape.GripCount == 0);
					if (A != 0 && !Fixed)
						CHECK(Shape.GripCount == 1);
					CHECK(Adornment(
							  { 30, 40, 150, 120 }, Detail::TAdornmentView{ { 0, 0, 500, 500 }, TDpi(96), 1 }, false, 0, TGrip::None, Align, H, false)
							  .GripCount == 0);
				}
			CHECK(AllowsGrip(TGrip::E, false, TAlign::None, Detail::TMeasuredHeightKind::Exact));
			CHECK(!AllowsGrip(TGrip::SE, false, TAlign::None, Detail::TMeasuredHeightKind::Exact));
			CHECK(!AllowsGrip(TGrip::E, false, TAlign::None, Detail::TMeasuredHeightKind::None, true, { true, false, true }));
			CHECK(AllowsGrip(TGrip::S, false, TAlign::None, Detail::TMeasuredHeightKind::None, true, { false, false, true }));
			const TGestureBounds B{ -20, -30, 100, 70 };
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					CalculateBounds(B, TGrip::Move, INT64_MAX, INT64_MIN, false);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					CalculateBounds(B, TGrip::W, INT64_MAX, 0, false);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					CalculateBounds(B, TGrip::N, 0, INT64_MAX, false);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					CalculateBounds(B, TGrip::E, INT64_MIN, 0, false);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					CalculateBounds(B, TGrip::SE, INT64_MAX, INT64_MAX, false);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					CalculateBounds({ INT_MIN, INT_MIN, INT_MAX, INT_MAX }, TGrip::NW, INT64_MIN, INT64_MIN, false);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					CalculateBounds({ INT_MAX, INT_MAX, 0, 0 }, TGrip::SE, INT64_MAX, INT64_MAX, false);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					CalculateBounds(B, TGrip::SE, INT64_MAX, INT64_MAX, true);
				}));
			const auto Root = CalculateBounds(B, TGrip::SE, 20, 10, true);
			CHECK(Root == (TGestureBounds{ B.Left, B.Top, 120, 80 }));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					TControl::ValidateGeometry(Dcl::TChildGeometry{ { 32, 48 }, INT_MAX, INT_MAX });
				}));
			for (int Step = 1; Step <= 256; ++Step)
			{
				const TGeometryGrid Grid(true, Step);
				for (std::int64_t X = -512; X <= 512; ++X)
				{
					const auto Nearest = SnapCoordinate(X, Grid), Distance = Nearest > X ? Nearest - X : X - Nearest;
					CHECK(Nearest % Step == 0 && Distance * 2 <= Step);
					if (Distance * 2 == Step)
						CHECK((X > 0 && Nearest > X) || (X < 0 && Nearest < X));
					const auto Next = NextGridCoordinate(X, 1, Grid), Previous = NextGridCoordinate(X, -1, Grid);
					CHECK(Next % Step == 0 && Next > X && Next - X <= Step);
					CHECK(Previous % Step == 0 && Previous < X && X - Previous <= Step);
				}
			}
			CHECK(Throws<std::out_of_range>(
					  []
					  {
						  TGeometryGrid(true, 0);
					  }) &&
				Throws<std::out_of_range>(
					[]
					{
						TGeometryGrid(true, 257);
					}));
			const TGeometryGrid Snap(true, 8), Free;
			CHECK(SnapCoordinate(4, Snap) == 8 && SnapCoordinate(-4, Snap) == -8 && SnapCoordinate(3, Snap) == 0 && SnapCoordinate(-3, Snap) == 0);
			CHECK(SnapCoordinate(INT64_MIN, Snap) == INT64_MIN && SnapCoordinate(INT64_MAX, Free) == INT64_MAX);
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					SnapCoordinate(INT64_MAX, Snap);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					NextGridCoordinate(INT64_MAX, 1, Snap);
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					NextGridCoordinate(INT64_MIN, -1, Snap);
				}));
			CHECK(NextGridCoordinate(-9, 1, Snap) == -8 && NextGridCoordinate(-8, 1, Snap) == 0 && NextGridCoordinate(1, -1, Snap) == 0);
			const TGestureBounds Edges{ 16, 24, 80, 64 };
			for (const auto Role : { TGrip::NW, TGrip::N, TGrip::NE, TGrip::E, TGrip::SE, TGrip::S, TGrip::SW, TGrip::W })
			{
				const auto Next = CalculateBounds(Edges, Role, 5, -5, false, Snap);
				const bool West = Role == TGrip::NW || Role == TGrip::W || Role == TGrip::SW;
				const bool East = Role == TGrip::NE || Role == TGrip::E || Role == TGrip::SE;
				const bool North = Role == TGrip::NW || Role == TGrip::N || Role == TGrip::NE;
				const bool South = Role == TGrip::SW || Role == TGrip::S || Role == TGrip::SE;
				CHECK(West ? Next.Left == 24 && Next.Left + Next.Width == 96 : Next.Left == 16);
				CHECK(East ? Next.Left + Next.Width == 104 : Next.Left + Next.Width == 96);
				CHECK(North ? Next.Top == 16 && Next.Top + Next.Height == 88 : Next.Top == 24);
				CHECK(South ? Next.Top + Next.Height == 80 : Next.Top + Next.Height == 88);
			}
			CHECK(CalculateBounds({ 3, -5, 37, 29 }, TGrip::Move, 0, 0, false, Snap) == (TGestureBounds{ 0, -8, 37, 29 }));
			CHECK(CalculateBounds({ 3, -5, 37, 29 }, TGrip::SE, 5, 0, true, Snap) == (TGestureBounds{ 3, -5, 40, 32 }));
			std::puts(
				"7T_GRID_ARITHMETIC spacing_1_256=1 signed_nearest_ties_away=1 next_line_each_direction=1 stationary_edges_all_grips=1 overflow_refused=1 root_position_retained=1");
			const auto Appearance = std::filesystem::absolute(std::filesystem::path(DCL_TEST_WORK_ROOT) / "designer-appearance.json");
			std::filesystem::remove(Appearance);
			CHECK(LoadDesignerColorMode(Appearance) == TColorMode::Light);
			for (auto Mode : { TColorMode::Dark, TColorMode::System, TColorMode::Light })
			{
				SaveDesignerColorMode(Mode, Appearance);
				CHECK(LoadDesignerColorMode(Appearance) == Mode);
			}
			std::filesystem::remove(Appearance);
			const auto File = std::filesystem::absolute(std::filesystem::path(DCL_TEST_WORK_ROOT) / "designer-grid-settings.json");
			std::filesystem::remove(File);
			const auto Store = CreateDesignerGridSettingsStore(File);
			CHECK(Store->Load() == TDesignerGridSettings{});
			for (const auto Spacing : { 1, 8, 256 })
			{
				const TDesignerGridSettings Settings{ false, true, Spacing };
				Store->Save(Settings);
				CHECK(CreateDesignerGridSettingsStore(File)->Load() == Settings);
			}
			const auto ValidSettings = Detail::ReadFileBytes(File, 4096);
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Store->Save({ true, false, 0 });
				}));
			CHECK(Detail::ReadFileBytes(File, 4096) == ValidSettings);
			for (const auto Invalid : { R"({"format":"DCL.DesignerGrid","version":2,"snapToGrid":true,"showGrid":false,"spacing":8,"spacing":16})",
					 R"({"format":"DCL.DesignerGrid","version":3,"snapToGrid":true,"showGrid":false,"spacing":8})",
					 R"({"format":"DCL.DesignerGrid","version":2,"snapToGrid":1,"showGrid":false,"spacing":8})",
					 R"({"format":"DCL.DesignerGrid","version":2,"snapToGrid":true,"showGrid":false,"spacing":257})",
					 R"({"format":"DCL.DesignerGrid","version":2,"snapToGrid":true,"showGrid":false,"spacing":1.5})",
					 R"({"format":"DCL.DesignerGrid","version":2,"snapToGrid":true,"showGrid":false,"spacing":8,"other":false})",
					 R"({"format":"DCL.DesignerGrid","version":2,"snapToGrid":true,"showGrid":false,"spacing":{"value":8}})" })
			{
				Detail::WriteFileBytes(File, Invalid);
				CHECK(Throws<std::exception>(
					[&]
					{
						(void)Store->Load();
					}));
			}
			std::filesystem::remove(File);
			std::puts("7T_GRID_SETTINGS new_install_snap_on=1 spacing_1_256=1 reopen=1 invalid_save_unchanged=1 strict_schema=1 duplicate_refused=1");

			const auto Zero = Adornment({ 50, 50, 50, 50 }, Detail::TAdornmentView{ { 0, 0, 500, 500 }, TDpi(96), 1 }, false, RGB(0, 0, 255));
			CHECK(Zero.GripCount == 2 && Zero.Grips[0].second == TGrip::Move && Zero.Grips[1].second == TGrip::SE);
			CHECK(Zero.Grips[0].first.Right <= Zero.Grips[1].first.Left);
			CHECK(Adornment({ 50, 50, 50, 50 }, Detail::TAdornmentView{ { 0, 0, 500, 500 }, TDpi(96), 1 }, true, 0).GripCount == 1);
			const auto Full = Adornment({ 50, 50, 150, 100 }, Detail::TAdornmentView{ { 0, 0, 500, 500 }, TDpi(96), 1 }, false, 0);
			CHECK(Full.GripCount == 8 && Full.Count == 12);
			CHECK(Throws<std::out_of_range>(
				[]
				{
					Adornment(
						{ INT64_C(-2147483648), 0, INT64_C(4294967294), 100 }, Detail::TAdornmentView{ { 0, 0, 500, 500 }, TDpi(96), 1 }, false, 0);
				}));
		}

		void LayoutInteractions()
		{
			TFixture F;
			const auto Id = F.Place();
			// Give the design canvas room for the entire form and its resize grips.
			F.Click(K::ToggleToolbox);
			F.Click(K::ToggleComponents);
			F.Patch(F.Root(),
				std::array{ TFormProperty("Geometry",
					[&]
					{
						auto G = std::get<TFormGeometry>(F.Visual(F.Root()).GetGeometry());
						G.ClientSize = TLogicalSize{ 600, 400 };
						return TControlGeometry{ G };
					}()) });
			for (const auto Align : { TAlign::Top, TAlign::Bottom, TAlign::Left, TAlign::Right, TAlign::Client })
			{
				F.Patch(Id,
					std::array{ TFormProperty("Align", static_cast<std::int64_t>(Align)),
						TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 17, 19 }, 140, 50 } }),
						TFormProperty("MinWidth", std::int64_t{ 20 }), TFormProperty("MinHeight", std::int64_t{ 20 }) });
				const auto Configured = F.Visual(Id).GetGeometry();
				const auto Assigned = F.Visual(Id).GetNativeBounds().value();
				const auto Before = F.Snapshot();
				const auto Count = F.Session().GetUndoCount();
				F.Down(F.Body());
				CHECK(!Access::Active(*F.Shell));
				F.Up(Offset(F, F.Body(), 12, 8));
				CHECK(F.Session().GetUndoCount() == Count && &F.Snapshot().GetDocument() == &Before.GetDocument());
				if (Align == TAlign::Client)
				{
					CHECK(Access::Scene(*F.Shell).Shape.GripCount == 0);
					continue;
				}
				const auto Role = Align == TAlign::Top ? TGrip::S : Align == TAlign::Bottom ? TGrip::N : Align == TAlign::Left ? TGrip::E : TGrip::W;
				CHECK(Access::Scene(*F.Shell).Shape.GripCount == 1);
				const auto P = F.Grip(Role);
				F.Down(P, true);
				CHECK(Access::Active(*F.Shell));
				F.Move(Offset(F, P, 12, 8));
				CHECK(F.Visual(Id).GetNativeBounds().value() == Assigned && F.Visual(Id).GetGeometry() == Configured);
				F.Up(Offset(F, P, 12, 8));
				CHECK(F.Session().GetUndoCount() == Count + 1);
				const auto After = F.Visual(Id).GetGeometry();
				CHECK(std::get<Dcl::TChildGeometry>(After).Position.X == 17 && std::get<Dcl::TChildGeometry>(After).Position.Y == 19);
				if (Align == TAlign::Top || Align == TAlign::Bottom)
					CHECK(std::get<Dcl::TChildGeometry>(After).Width.value() == 140 &&
						std::get<Dcl::TChildGeometry>(After).Height.value() == 50 + (Align == TAlign::Top ? 8 : -8));
				else
					CHECK(std::get<Dcl::TChildGeometry>(After).Height.value() == 50 &&
						std::get<Dcl::TChildGeometry>(After).Width.value() == 140 + (Align == TAlign::Left ? 12 : -12));
				F.Click(K::Undo);
				CHECK(F.Visual(Id).GetGeometry() == Configured && F.Visual(Id).GetNativeBounds().value() == Assigned);
				const auto Cancel = F.Grip(Role);
				F.Down(Cancel, true);
				F.Move(Offset(F, Cancel, 16, 12));
				TDesignInput Escape;
				Escape.Kind = TDesignInputKind::KeyDown;
				Escape.Key = VK_ESCAPE;
				Escape.Generation = F.Canvas().GetViewGeneration();
				Access::Typed(*F.Shell, Escape);
				CHECK(!Access::Active(*F.Shell) && F.Visual(Id).GetNativeBounds().value() == Assigned && F.Session().GetUndoCount() == Count);
			}
			F.Patch(Id, std::array{ TFormProperty("Align", std::int64_t{ 0 }) });
			CHECK(SetFocus(F.Canvas().GetHandle()) || GetFocus() == F.Canvas().GetHandle());
			const auto Configured = F.Visual(Id).GetGeometry();
			const auto Count = F.Session().GetUndoCount();
			TDesignInput Key;
			Key.Kind = TDesignInputKind::KeyDown;
			Key.Key = VK_RIGHT;
			Key.Control = true;
			Key.Generation = F.Canvas().GetViewGeneration();
			Access::Typed(*F.Shell, Key);
			Access::Settle(*F.Shell);
			CHECK(std::get<Dcl::TChildGeometry>(F.Visual(Id).GetGeometry()).Position.X == std::get<Dcl::TChildGeometry>(Configured).Position.X + 1 &&
				F.Session().GetUndoCount() == Count + 1);
			Key.Key = VK_DOWN;
			Key.Shift = true;
			Key.Generation = F.Canvas().GetViewGeneration();
			CHECK(SetFocus(F.Canvas().GetHandle()) || GetFocus() == F.Canvas().GetHandle());
			Access::Typed(*F.Shell, Key);
			Access::Settle(*F.Shell);
			CHECK(std::get<Dcl::TChildGeometry>(F.Visual(Id).GetGeometry()).Position.Y == std::get<Dcl::TChildGeometry>(Configured).Position.Y + 10 &&
				F.Session().GetUndoCount() == Count + 2);
			F.Click(K::Undo);
			F.Click(K::Undo);
			CHECK(F.Visual(Id).GetGeometry() == Configured);
			F.Patch(Id, std::array{ TFormProperty("Align", std::int64_t{ 1 }) });
			const auto Refusal = F.Snapshot();
			const auto RefusedCount = F.Session().GetUndoCount();
			Key.Generation = F.Canvas().GetViewGeneration();
			CHECK(SetFocus(F.Canvas().GetHandle()) || GetFocus() == F.Canvas().GetHandle());
			Access::Typed(*F.Shell, Key);
			CHECK(F.Session().GetUndoCount() == RefusedCount && &F.Snapshot().GetDocument() == &Refusal.GetDocument());
			auto Seed = F.Session().BeginEdit("Extended layout interactions");
			const auto Root = F.Root();
			const auto Second = Seed.Insert("TButton", Root, Root, "Second", false,
				std::array{ TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 50, 70 }, 80, 24 } }) });
			const auto Combo = Seed.Insert("TComboBox", Root, Root, "ExactCombo", false);
			const auto Bar = Seed.Insert("TToolBar", Root, Root, "FixedBar", false);
			const auto Data = Seed.Insert("TComponent", Root, {}, "Nonvisual", false);
			const auto Pane = Seed.Insert("TPanel", Root, Root, "NestedPane", false,
				std::array{ TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 200, 150 } }) });
			const auto Nested = Seed.Insert("TButton", Root, Pane, "Nested", false,
				std::array{
					TFormProperty("Align", std::int64_t{ 1 }), TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 80, 40 } }) });
			std::vector<std::string> MarkButtons;
			for (int I = 0; I < 9; ++I)
				MarkButtons.push_back(Seed.Insert("TButton", Root, Root, "Marked" + std::to_string(I), false,
					std::array{
						TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 250 + (I % 3) * 100, 90 + (I / 3) * 70 }, 80, 40 } }) }));
			CHECK(F.Session().Commit(std::move(Seed)));
			Access::Settle(*F.Shell);
			F.Patch(Id, std::array{ TFormProperty("Align", std::int64_t{ 0 }) });
			const auto Select = [&](std::span<const std::string_view> Ids)
			{
				F.Session().Select(Ids);
				Access::Settle(*F.Shell);
				Access::Refresh(*F.Shell);
			};
			{
				std::vector<std::string_view> Selection(MarkButtons.begin(), MarkButtons.end());
				Selection.push_back(Data);
				Select(Selection);
				const auto Whole = Access::Scene(*F.Shell);
				CHECK(Whole.Marks.size() == 10 && Whole.Cells.size() == 36 && !Whole.Eligible && Whole.Marks.back().Primary);
				std::vector<Detail::TProjectedAdornmentCell> Cells(Whole.Cells.size());
				CHECK(Detail::TDesignTestAccess::AdornmentCells(F.Canvas(), Cells) == Cells.size());
				for (std::size_t I = 0; I < Cells.size(); ++I)
					CHECK(Detail::ProjectAdornment(Whole.Cells[I], Whole.AdornmentView, Whole.AdornmentView->Generation).value() == Cells[I]);
				std::rotate(Selection.begin(), Selection.end() - 1, Selection.end());
				Select(Selection);
				const auto Reordered = Access::Scene(*F.Shell);
				CHECK(
					Reordered.Marks.back().Id == MarkButtons.back() && Reordered.Marks.back().Primary && Reordered.Marks.back().Shape.GripCount == 0);
				const auto DeleteBefore = F.Snapshot();
				auto Remove = F.Session().BeginEdit("Delete one marked member");
				Remove.Delete(std::array<std::string_view, 1>{ MarkButtons.front() });
				CHECK(F.Session().Commit(std::move(Remove)));
				Access::Settle(*F.Shell);
				CHECK(Access::Scene(*F.Shell).Marks.size() == 9 && Access::Scene(*F.Shell).Cells.size() == 32);
				F.Click(K::Undo);
				CHECK(F.Snapshot().GetDocument() == DeleteBefore.GetDocument());
				CHECK(Access::Scene(*F.Shell).Marks.size() == 10 && Access::Scene(*F.Shell).Cells.size() == 36);
				F.Session().Select({});
				Access::Settle(*F.Shell);
				CHECK(Access::Scene(*F.Shell).Marks.empty() && Access::Scene(*F.Shell).Cells.empty() && !F.Plane());
				std::puts(
					"7T_WHOLE_SELECTION_SCENE members=10 visual_outlines=9 cells=36 nonvisual_primary=1 reordered_primary=1 delete_undo=1 empty_retired=1");
			}
			const auto Nudge = [&]
			{
				CHECK(SetFocus(F.Canvas().GetHandle()) || GetFocus() == F.Canvas().GetHandle());
				Key.Key = VK_RIGHT;
				Key.Shift = false;
				Key.Generation = F.Canvas().GetViewGeneration();
				Access::Typed(*F.Shell, Key);
				Access::Settle(*F.Shell);
			};
			Select(std::array<std::string_view, 2>{ Id, Second });
			CHECK(Access::Scene(*F.Shell).Shape.GripCount == 0 && !Access::Scene(*F.Shell).Shape.Movable);
			const auto MultiCount = F.Session().GetUndoCount();
			const auto FirstBefore = F.Visual(Id).GetGeometry(), SecondBefore = F.Visual(Second).GetGeometry();
			Nudge();
			CHECK(F.Session().GetUndoCount() == MultiCount + 1 &&
				F.Visual(Id).GetNativeBounds().value().Left == ProjectedAuthored(F, Id, FirstBefore, 1).Left &&
				F.Visual(Second).GetNativeBounds().value().Left == ProjectedAuthored(F, Second, SecondBefore, 1).Left);
			F.Click(K::Undo);
			CHECK(F.Visual(Id).GetGeometry() == FirstBefore && F.Visual(Second).GetGeometry() == SecondBefore);
			F.Patch(Id, std::array{ TFormProperty("Align", std::int64_t{ 1 }) });
			Select(std::array<std::string_view, 2>{ Id, Second });
			const auto Mixed = F.Snapshot();
			const auto MixedHistory = F.Session().GetUndoCount();
			Nudge();
			CHECK(&F.Snapshot().GetDocument() == &Mixed.GetDocument() && F.Session().GetUndoCount() == MixedHistory);
			for (const auto Selection :
				{ std::vector<std::string_view>{ Pane, Nested }, std::vector<std::string_view>{ Root }, std::vector<std::string_view>{ Data } })
			{
				Select(Selection);
				const auto BeforeRefusal = F.Snapshot();
				const auto HistoryRefusal = F.Session().GetUndoCount();
				Nudge();
				CHECK(&F.Snapshot().GetDocument() == &BeforeRefusal.GetDocument() && F.Session().GetUndoCount() == HistoryRefusal);
			}
			Select(std::array<std::string_view, 1>{ Combo });
			CHECK(Access::Scene(*F.Shell).Shape.GripCount == 2);
			for (std::size_t I = 0; I < 2; ++I)
				CHECK(Access::Scene(*F.Shell).Shape.Grips[I].second == TGrip::E || Access::Scene(*F.Shell).Shape.Grips[I].second == TGrip::W);
			F.Patch(Combo, std::array{ TFormProperty("Align", std::int64_t{ 2 }) });
			CHECK(!Access::Scene(*F.Shell).Eligible && Access::Scene(*F.Shell).Shape.GripCount == 0);
			Select(std::array<std::string_view, 1>{ Bar });
			CHECK(Access::Scene(*F.Shell).Eligible && Access::Scene(*F.Shell).Shape.GripCount == 1);
			Select(std::array<std::string_view, 1>{ Nested });
			F.Patch(Nested, std::array{ TFormProperty("MinWidth", std::int64_t{ 300 }) });
			CHECK(F.Visual(Pane).GetLayoutStatus() == TLayoutStatus::Overflow && Access::Scene(*F.Shell).Shape.GripCount == 0);
			Select(std::array<std::string_view, 1>{ Pane });
			CHECK(Access::Scene(*F.Shell).Eligible && Access::Scene(*F.Shell).Shape.GripCount == 8);
			F.Patch(Nested, std::array{ TFormProperty("MinWidth", std::int64_t{ 0 }) });
			Select(std::array<std::string_view, 1>{ Nested });
			CHECK(Access::Scene(*F.Shell).Shape.GripCount == 1);
			auto P = F.Grip(TGrip::S);
			F.Down(P, true);
			F.Move(Offset(F, P, 0, 20));
			const auto CancelSnapshot = F.Snapshot();
			{
				auto Geometry = std::get<Dcl::TChildGeometry>(F.Visual(Pane).GetGeometry());
				Geometry.Width = 210;
				F.Visual(Pane).SetGeometry(Geometry);
			}
			F.Up(Offset(F, P, 0, 25));
			CHECK(!Access::Active(*F.Shell) && &F.Snapshot().GetDocument() == &CancelSnapshot.GetDocument());
			Access::Refresh(*F.Shell);
			Access::Settle(*F.Shell);
			P = F.Grip(TGrip::S);
			F.Down(P, true);
			F.Move(Offset(F, P, 0, 20));
			Access::Origin(*F.Shell, { 45, 55 });
			F.Up(Offset(F, P, 0, 25));
			CHECK(!Access::Active(*F.Shell) && &F.Snapshot().GetDocument() == &CancelSnapshot.GetDocument());
			F.Patch(Id,
				std::array{ TFormProperty("Align", std::int64_t{ 1 }),
					TFormProperty("Geometry",
						[&]
						{
							auto G = std::get<TChildGeometry>(F.Visual(Id).GetGeometry());
							G.Height = 50;
							return TControlGeometry{ G };
						}()),
					TFormProperty("MinHeight", std::int64_t{ 20 }) });
			Select(std::array<std::string_view, 1>{ Id });
			P = F.Grip(TGrip::S);
			F.Down(P, true);
			F.Up(Offset(F, P, 0, -1000));
			CHECK(std::get<Dcl::TChildGeometry>(F.Visual(Id).GetGeometry()).Height.value() == 50);
			const auto ResizeKey = [&](UINT Code)
			{
				CHECK(SetFocus(F.Canvas().GetHandle()) || GetFocus() == F.Canvas().GetHandle());
				TDesignInput Input;
				Input.Kind = TDesignInputKind::KeyDown;
				Input.Key = Code;
				Input.Shift = true;
				Input.Generation = F.Canvas().GetViewGeneration();
				Access::Typed(*F.Shell, Input);
				Access::Settle(*F.Shell);
			};
			F.Patch(Id,
				std::array{
					TFormProperty("Align", std::int64_t{ 0 }), TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 17, 19 }, 37, 29 } }) });
			Select(std::array<std::string_view, 2>{ Id, Second });
			const auto Pair = F.Snapshot();
			const auto PairHistory = F.Session().GetUndoCount();
			ResizeKey(VK_RIGHT);
			CHECK(F.Visual(Id).GetNativeBounds().value().Width == NativeBounds(F.Visual(Id), { 17, 19, 38, 29 }).Width &&
				F.Visual(Second).GetNativeBounds().value().Width == ProjectedAuthored(F, Second, SecondBefore, 0, 0, 1).Width &&
				F.Session().GetUndoCount() == PairHistory + 1);
			F.Click(K::Undo);
			CHECK(F.Snapshot().GetDocument() == Pair.GetDocument());

			auto& Pending = F.Edit(Access::Scene(*F.Shell).Root ? "Geometry.clientWidth" : "Geometry.width");
			Pending.Text = L"44";
			F.Click(K::SnapToGrid);
			CHECK(Access::GridSettings(*F.Shell).SnapToGrid && F.Session().GetUndoCount() == PairHistory);
			CHECK(F.Control<TPropertyGrid>("PropertiesGrid").HasPendingEdit() &&
				F.Visual(Id).GetNativeBounds().value().Width == NativeBounds(F.Visual(Id), { 17, 19, 37, 29 }).Width &&
				F.Visual(Second).GetNativeBounds().value().Width == ProjectedAuthored(F, Second, SecondBefore).Width);
			F.Control<TPropertyGrid>("PropertiesGrid").CancelEdit();
			CHECK(F.Snapshot().GetDocument() == Pair.GetDocument());
			ResizeKey(VK_RIGHT);
			CHECK(F.Visual(Id).GetNativeBounds().value().Width == NativeBounds(F.Visual(Id), { 17, 19, 39, 29 }).Width &&
				F.Visual(Id).GetNativeBounds().value().Left == NativeLength(F.Visual(Id), 17) &&
				F.Visual(Id).GetNativeBounds().value().Top == NativeLength(F.Visual(Id), 19));
			CHECK((Bounds(F, Second).Left + Bounds(F, Second).Width) % 8 == 0 &&
				F.Visual(Second).GetNativeBounds().value().Width == ProjectedAuthored(F, Second, F.Visual(Second).GetGeometry()).Width &&
				F.Session().GetUndoCount() == PairHistory + 1);
			F.Click(K::SnapToGrid);
			F.Click(K::Undo);
			CHECK(F.Snapshot().GetDocument() == Pair.GetDocument());
			F.Patch(Combo, std::array{ TFormProperty("Align", std::int64_t{ 0 }) });
			Select(std::array<std::string_view, 1>{ Combo });
			const auto ComboBounds = F.Visual(Combo).GetNativeBounds().value();
			const auto ComboRequested = F.Visual(Combo).GetGeometry();
			ResizeKey(VK_RIGHT);
			CHECK(F.Visual(Combo).GetNativeBounds().value().Width == ProjectedAuthored(F, Combo, ComboRequested, 0, 0, 1).Width &&
				F.Visual(Combo).GetNativeBounds().value().Height == ComboBounds.Height);
			F.Click(K::Undo);
			Select(std::array<std::string_view, 2>{ Id, Combo });
			const auto ExactBefore = F.Snapshot();
			const auto ExactHistory = F.Session().GetUndoCount();
			ResizeKey(VK_DOWN);
			CHECK(&F.Snapshot().GetDocument() == &ExactBefore.GetDocument() && F.Session().GetUndoCount() == ExactHistory);
			const auto Intrinsic = Detail::MeasuredBounds(F.Visual(Bar), { 0, 0, 140, 0 }).Height;
			F.Patch(Bar,
				std::array{ TFormProperty("Geometry",
					[&]
					{
						auto G = std::get<TChildGeometry>(F.Visual(Bar).GetGeometry());
						G.Height = PixelsToLogical(TPixelSize{ 0, Intrinsic }, F.Visual(Bar).GetWindowDpi().value()).Height;
						return TControlGeometry{ G };
					}()) });
			Select(std::array<std::string_view, 1>{ Bar });
			const auto BarHeight = F.Visual(Bar).GetNativeBounds().value().Height;
			const auto BarRequested = F.Visual(Bar).GetGeometry();
			ResizeKey(VK_DOWN);
			CHECK(F.Visual(Bar).GetNativeBounds().value().Height == ProjectedAuthored(F, Bar, BarRequested, 0, 0, 0, 1).Height);
			F.Click(K::Undo);
			ResizeKey(VK_UP);
			CHECK(F.Visual(Bar).GetNativeBounds().value().Height == BarHeight);
			Select(std::array<std::string_view, 2>{ Pane, Nested });
			const auto NestedBounds = F.Visual(Nested).GetGeometry(), PaneBounds = F.Visual(Pane).GetGeometry();
			const auto ParentHistory = F.Session().GetUndoCount();
			ResizeKey(VK_RIGHT);
			CHECK(F.Visual(Pane).GetNativeBounds().value().Width == ProjectedAuthored(F, Pane, PaneBounds, 0, 0, 1).Width &&
				F.Visual(Nested).GetGeometry() == NestedBounds && F.Session().GetUndoCount() == ParentHistory + 1);
			F.Click(K::Undo);
			for (const auto Selection :
				{ std::vector<std::string_view>{ Id, Data }, std::vector<std::string_view>{ Root }, std::vector<std::string_view>{ Id, Combo } })
			{
				Select(Selection);
				const auto BeforeRefusal = F.Snapshot();
				const auto HistoryRefusal = F.Session().GetUndoCount();
				ResizeKey(VK_UP);
				CHECK(&F.Snapshot().GetDocument() == &BeforeRefusal.GetDocument() && F.Session().GetUndoCount() == HistoryRefusal);
			}
			F.Patch(Id,
				std::array{ TFormProperty("Geometry",
					[&]
					{
						auto G = std::get<TChildGeometry>(F.Visual(Id).GetGeometry());
						G.Width = 20;
						return TControlGeometry{ G };
					}()) });
			Select(std::array<std::string_view, 1>{ Id });
			const auto Minimum = F.Snapshot();
			const auto MinimumHistory = F.Session().GetUndoCount();
			ResizeKey(VK_LEFT);
			CHECK(&F.Snapshot().GetDocument() == &Minimum.GetDocument() && F.Session().GetUndoCount() == MinimumHistory);
			RECT Client{};
			CHECK(GetClientRect(F.Visual(Pane).GetHandle(), &Client));
			const auto Half = Client.right / 2;
			auto Siblings = F.Session().BeginEdit("Joint layout resize fixture");
			const auto A = Siblings.Insert("TPanel", Root, Pane, "LeftA", false,
				std::array{ TFormProperty("Align", std::int64_t{ 3 }),
					TFormProperty("Geometry",
						TControlGeometry{ TChildGeometry{
							{ 0, 0 }, PixelsToLogical(TPixelSize{ Half, 0 }, F.Visual(Pane).GetWindowDpi().value()).Width, 100 } }) });
			const auto B = Siblings.Insert("TPanel", Root, Pane, "LeftB", false,
				std::array{ TFormProperty("Align", std::int64_t{ 3 }),
					TFormProperty("Geometry",
						TControlGeometry{ TChildGeometry{
							{ 0, 0 }, PixelsToLogical(TPixelSize{ Client.right - Half, 0 }, F.Visual(Pane).GetWindowDpi().value()).Width, 100 } }) });
			CHECK(F.Session().Commit(std::move(Siblings)));
			Access::Settle(*F.Shell);
			Select(std::array<std::string_view, 2>{ A, B });
			const auto Joint = F.Snapshot();
			const auto JointHistory = F.Session().GetUndoCount();
			ResizeKey(VK_RIGHT);
			CHECK(&F.Snapshot().GetDocument() == &Joint.GetDocument() && F.Session().GetUndoCount() == JointHistory);
			const auto GridBefore = F.Snapshot();
			const auto GridHistory = F.Session().GetUndoCount();
			Select(std::array<std::string_view, 1>{ A });
			const auto GridWindow = F.Visual(A).GetHandle();
			TImageBitmap Off(72, 72), On(72, 72);
			const auto Print = [&](TImageBitmap& Image)
			{
				CHECK(SetViewportOrgEx(Image.Dc, 5, 7, nullptr));
				CHECK(SetWindowOrgEx(Image.Dc, 3, 4, nullptr));
				CHECK(SetBrushOrgEx(Image.Dc, 11, 13, nullptr));
				const auto Brush = GetCurrentObject(Image.Dc, OBJ_BRUSH);
				NativeSendMessage(GridWindow, WM_PRINT, reinterpret_cast<WPARAM>(Image.Dc), PRF_CLIENT | PRF_ERASEBKGND);
				CHECK(GdiFlush());
				POINT Origin{};
				CHECK(GetBrushOrgEx(Image.Dc, &Origin));
				CHECK(Origin.x == 11 && Origin.y == 13 && GetCurrentObject(Image.Dc, OBJ_BRUSH) == Brush);
			};
			for (const auto Spacing : { 1, 8, 17, 256 })
			{
				Access::GridSettings(*F.Shell, { false, false, Spacing });
				Print(Off);
				F.Click(K::ShowGrid);
				CHECK(Access::GridSettings(*F.Shell).ShowGrid);
				Print(On);
				const auto Pixels = Detail::ProjectDesignGrid(Spacing, *F.Visual(A).GetWindowDpi());
				bool Exact = true;
				for (int Y = 0; Y < 60; ++Y)
					for (int X = 0; X < 60; ++X)
					{
						const auto Color = Off.Pixel(X + 2, Y + 3);
						const bool Dot = std::binary_search(Pixels.Dots.begin(), Pixels.Dots.begin() + Pixels.Count, X % Pixels.PeriodPixels) &&
							std::binary_search(Pixels.Dots.begin(), Pixels.Dots.begin() + Pixels.Count, Y % Pixels.PeriodPixels);
						const auto Expected = Color ^ (Dot ? 0x00808080 : 0);
						if (On.Pixel(X + 2, Y + 3) != Expected)
						{
							if (Exact)
								std::printf("GRID_PIXEL_MISMATCH spacing=%d x=%d y=%d off=%06lx on=%06lx expected=%06lx\n", Spacing, X, Y, Color,
									On.Pixel(X + 2, Y + 3), Expected);
							Exact = false;
						}
					}
				CHECK(Exact);
				if (!Exact)
					throw TScenarioFailure{};
				F.Click(K::ShowGrid);
			}
			const auto Store = std::dynamic_pointer_cast<TMemoryDesignerGridSettings>(Access::GridStore(*F.Shell));
			CHECK(Store);
			const auto SavedGrid = Access::GridSettings(*F.Shell);
			Store->RefuseSave = true;
			F.Click(K::ShowGrid);
			Store->RefuseSave = false;
			CHECK(Access::GridSettings(*F.Shell) == SavedGrid && Store->Value == SavedGrid && !F.App.GetLastException());
			Print(On);
			CHECK(On.Pixel(2, 3) == Off.Pixel(2, 3));
			PaintPendingScene(F.Shell->GetHandle());
			F.Canvas().Grid(TDesignGrid(true, 17));
			RECT Update{};
			const auto GridPending = GetUpdateRect(F.Visual(Nested).GetHandle(), &Update, FALSE);
			if (!GridPending)
				std::printf("GRID_UPDATE_MISMATCH nested=%p pending=%d rect=%ld,%ld,%ld,%ld\n", F.Visual(Nested).GetHandle(), GridPending,
					Update.left, Update.top, Update.right, Update.bottom);
			CHECK(GridPending);
			F.Canvas().Grid(TDesignGrid(false, 17));
			CHECK(F.Snapshot().GetDocument() == GridBefore.GetDocument() && F.Session().GetUndoCount() == GridHistory);
			Access::GridSettings(*F.Shell, { false, false, 17 });
			POINT Dot = NativePoint(F.Visual(A), { 34, 85 });
			CHECK(ClientToScreen(GridWindow, &Dot));
			const TWindowImage WholeOff(F.Shell->GetHandle());
			F.Click(K::ShowGrid);
			const TWindowImage WholeOn(F.Shell->GetHandle());
			if (WholeOn.PixelAtScreen(Dot) != (WholeOff.PixelAtScreen(Dot) ^ 0x00808080))
				std::printf("GRID_WHOLE_PIXEL_MISMATCH host=%p x=%ld y=%ld off=%06lx on=%06lx expected=%06lx\n", GridWindow, Dot.x, Dot.y,
					WholeOff.PixelAtScreen(Dot), WholeOn.PixelAtScreen(Dot), WholeOff.PixelAtScreen(Dot) ^ 0x00808080);
			CHECK(WholeOn.PixelAtScreen(Dot) == (WholeOff.PixelAtScreen(Dot) ^ 0x00808080));
			CHECK(WholeOn.PixelAtScreen({ Dot.x + 1, Dot.y }) == WholeOff.PixelAtScreen({ Dot.x + 1, Dot.y }));
			CHECK(F.Snapshot().GetDocument() == GridBefore.GetDocument() && F.Session().GetUndoCount() == GridHistory);
			Access::GridSettings(*F.Shell, { false, false, 8 });
			std::puts(
				"7T_GRID_RENDER native_parent_client=1 spacing_1_8_17_256=1 translated_dc_origin=1 exact_background_preserved=1 dc_restored=1 whole_shell_owned_render=1 view_only=1");
			F.Patch(Nested, std::array{ TFormProperty("Align", std::int64_t{ 0 }) });
			const auto Docked = [&](TAlign Side, int First, int Last, int ParentExtent = 300, int MinimumWidth = 0)
			{
				auto Edit = F.Session().BeginEdit("Docked grid fixture");
				Edit.SetProperties(Pane,
					std::array{ TFormProperty("Geometry",
						[&]
						{
							auto G = std::get<TChildGeometry>(F.Visual(Pane).GetGeometry());
							G.Width = ParentExtent;
							G.Height = ParentExtent;
							return TControlGeometry{ G };
						}()) });
				for (const auto& [Target, Extent] : std::array{ std::pair{ A, First }, std::pair{ B, Last } })
					Edit.SetProperties(Target,
						std::array{ TFormProperty("Align", static_cast<std::int64_t>(Side)),
							TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 17, 19 }, Extent, Extent } }),
							TFormProperty("MinWidth", std::int64_t{ Target == A ? MinimumWidth : 0 }),
							TFormProperty("MinHeight", std::int64_t{ 0 }) });
				F.Session().Commit(std::move(Edit));
				Access::Settle(*F.Shell);
				CHECK(F.Visual(Pane).GetNativeBounds().value().Width == NativeLength(F.Visual(Pane), ParentExtent) &&
					F.Visual(Pane).GetNativeBounds().value().Height == NativeLength(F.Visual(Pane), ParentExtent));
				for (const auto& [Target, Extent] : std::array{ std::pair{ A, First }, std::pair{ B, Last } })
				{
					const auto RequestedBounds = F.Visual(Target).GetGeometry();
					CHECK(F.Visual(Target).GetAlign() == Side &&
						RequestedBounds == Dcl::TControlGeometry(Dcl::TChildGeometry{ { 17, 19 }, Extent, Extent }));
				}
			};
			for (const auto Side : { TAlign::Left, TAlign::Right, TAlign::Top, TAlign::Bottom })
				for (const auto Sizes : { std::pair{ 37, 45 }, std::pair{ 1, 14 } })
					for (const bool Snap : { false, true })
						for (const bool Reverse : { false, true })
							for (const bool Grow : { false, true })
							{
								if (!Grow && Sizes.first == 1)
									continue;
								Docked(Side, Sizes.first, Sizes.second);
								Access::GridSettings(*F.Shell, { Snap, false, 8 });
								Select(Reverse ? std::array<std::string_view, 2>{ B, A } : std::array<std::string_view, 2>{ A, B });
								const auto Before = F.Snapshot();
								const auto History = F.Session().GetUndoCount();
								const auto OldA = F.Visual(A).GetNativeBounds().value(), OldB = F.Visual(B).GetNativeBounds().value();
								const bool Horizontal = Side == TAlign::Left || Side == TAlign::Right,
										   Near = Side == TAlign::Right || Side == TAlign::Bottom;
								const auto ResizeDirection = Horizontal ? (Grow ? VK_RIGHT : VK_LEFT) : (Grow ? VK_DOWN : VK_UP);
								const auto Plan = Access::ResizePlan(*F.Shell, ResizeDirection);
								CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Visual(A).GetNativeBounds().value() == OldA &&
									F.Visual(B).GetNativeBounds().value() == OldB);
								ResizeKey(ResizeDirection);
								CHECK(F.Session().GetUndoCount() == History + 1);
								const auto Step = Grow ? 1 : -1;
								const std::array Expected{ Snap ? (Grow ? (Sizes.first == 37 ? (Near ? 44 : 40) : (Near ? 4 : 8)) : (Near ? 36 : 32))
																: Sizes.first + Step,
									Snap ? (Grow ? (Sizes.second == 45 ? 48 : 16) : 40) : Sizes.second + Step };
								for (std::size_t I = 0; I < 2; ++I)
								{
									const auto Target = I == 0 ? A : B;
									const auto Actual = F.Visual(Target).GetNativeBounds().value();
									const auto RequestedBounds = F.Visual(Target).GetGeometry();
									const auto OriginalExtent = I == 0 ? Sizes.first : Sizes.second;
									const auto Projected = NativeBounds(F.Visual(Target),
										{ 17, 19, Horizontal ? Expected[I] : OriginalExtent, Horizontal ? OriginalExtent : Expected[I] });
									CHECK((Horizontal ? Actual.Width : Actual.Height) == (Horizontal ? Projected.Width : Projected.Height));
									CHECK(std::get<Dcl::TChildGeometry>(RequestedBounds).Position.X == 17 &&
										std::get<Dcl::TChildGeometry>(RequestedBounds).Position.Y == 19 &&
										(Horizontal ? std::get<Dcl::TChildGeometry>(RequestedBounds).Height.value()
													: std::get<Dcl::TChildGeometry>(RequestedBounds).Width.value()) ==
											(I == 0 ? Sizes.first : Sizes.second));
									const auto Edge = Horizontal ? (Near ? Actual.Left : Actual.Left + Actual.Width)
																 : (Near ? Actual.Top : Actual.Top + Actual.Height);
									if (Snap)
									{
										const auto LogicalEdge = PixelsToLogical(TPixelPoint{ Edge, 0 }, F.Visual(Target).GetWindowDpi().value()).X;
										CHECK(LogicalEdge % 8 == 0 && Edge == NativeLength(F.Visual(Target), LogicalEdge));
									}
									for (std::size_t ProposalIndex = 0; ProposalIndex < Plan.Proposals.size(); ++ProposalIndex)
										if (Plan.Proposals[ProposalIndex].Scene.Id == Target)
											CHECK(Actual == Plan.Geometry.Assigned[ProposalIndex]);
								}
								F.Click(K::Undo);
								CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Visual(A).GetNativeBounds().value() == OldA &&
									F.Visual(B).GetNativeBounds().value() == OldB);
							}
			for (const auto Test : { 0, 1, 2 })
			{
				if (Test == 0)
					Docked(TAlign::Left, 40, 45, 300, 32);
				if (Test == 1)
					Docked(TAlign::Left, 37, 45, 300, 34);
				if (Test == 2)
					Docked(TAlign::Left, 37, 37, 75);
				Access::GridSettings(*F.Shell, { true, false, 8 });
				Select(std::array<std::string_view, 2>{ A, B });
				const auto Before = F.Snapshot();
				const auto History = F.Session().GetUndoCount();
				const auto OldA = F.Visual(A).GetNativeBounds().value(), OldB = F.Visual(B).GetNativeBounds().value();
				ResizeKey(Test == 2 ? VK_RIGHT : VK_LEFT);
				CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == History &&
					F.Visual(A).GetNativeBounds().value() == OldA && F.Visual(B).GetNativeBounds().value() == OldB);
			}
			Docked(TAlign::Left, 37, 45);
			Access::GridSettings(*F.Shell, { true, false, 8 });
			Select(std::array<std::string_view, 2>{ A, B });

			std::puts(
				"7T_DOCKED_GRID sides=4 cases=48 grow_shrink=1 final_edges_absolute=1 native_order=1 reverse_selection=1 snap_off=1 at_and_below_minimum_refused=1 joint_fit_refused=1 preview_commit_exact=1 undo_exact=1");
			std::puts(
				"7T_GEOMETRY_RESIZE whole_set_atomic=1 topmost=1 combo_width=1 combo_height_refused=1 bar_free_axis=1 intrinsic_minimum_refused=1 joint_sibling_layout=1 snap_next_line=1 settings_no_rewrite=1 undo_across_settings=1 nudge1_10_preserved=1");
			std::printf(
				"7K_SHELL_GESTURES thickness4=1 assigned_feedback=1 latent_preserved=1 client_fixed=1 body_no_move=1 undo_cancel=1 nudge1_10=1 multi_atomic=1 mixed_root_nonvisual_ancestor_refusal=1 combo_axis_capability=1 bar_minimum=1 assigning_parent_overflow=1 none_own_overflow_editable=1 revision_origin_cancel=1 minimum_refusal=1\n");
		}

		void PropertyGridPointer(TFixture& F, bool Resize)
		{
			const auto Host = F.Shell->GetHandle();
			F.Place("TPropertyGrid");
			Access::Settle(*F.Shell);
			const auto Id = std::string(Access::Selected(*F.Shell));
			const auto B = Bounds(F, Id);
			const auto Before = F.Snapshot();
			const auto Scene = Access::Scene(*F.Shell);
			const auto History = F.Session().GetUndoCount();
			auto& Grid = dynamic_cast<TPropertyGrid&>(F.Visual(Id));
			const auto Native = Grid.GetHandle();
			CHECK(Grid.GetMode() == TCreationMode::Design && Grid.GetRowCount() == 0 && Grid.GetControlCount() == 0 && !Grid.HasPendingEdit());
			CHECK(Scene.Eligible && !Scene.Fixed && Scene.Shape.GripCount == 8);
			const auto Role = Resize ? TGrip::SE : TGrip::Move;
			const auto P = Resize ? F.Grip(Role) : F.Body();
			F.Down(P, Resize);
			CHECK(Access::Active(*F.Shell));
			CHECK(GetCapture() == F.Canvas().GetHandle());
			F.Move(Offset(F, P, 17, 13));
			CHECK(Access::Active(*F.Shell));
			CHECK(GetCapture() == F.Canvas().GetHandle());
			CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
			CHECK(Bounds(F, Id) == B && Grid.GetHandle() == Native &&
				Grid.GetGeometry() ==
					Dcl::TControlGeometry(Dcl::TChildGeometry{
						{ static_cast<int>(B.Left), static_cast<int>(B.Top) }, static_cast<int>(B.Width), static_cast<int>(B.Height) }));
			const auto Expected = CalculateBounds(B, Role, 17, 13, false);
			const auto Projected = NativeBounds(F.Visual(Id),
				{ static_cast<int>(Expected.Left), static_cast<int>(Expected.Top), static_cast<int>(Expected.Width),
					static_cast<int>(Expected.Height) });
			const auto L = Scene.Basis.x + Projected.Left, T = Scene.Basis.y + Projected.Top;
			const auto Feedback = Adornment({ L, T, L + Projected.Width, T + Projected.Height }, *Scene.AdornmentView, false,
				GetSysColor(COLOR_HIGHLIGHT), TGrip::None, Scene.Align, Scene.HeightKind);
			std::array<Detail::TProjectedAdornmentCell, 64> Cells;
			const auto Count = Detail::TDesignTestAccess::AdornmentCells(F.Canvas(), Cells);
			CHECK(Count == Feedback.Count);
			for (std::size_t I = 0; I < std::min(Count, Feedback.Count); ++I)
			{
				CHECK(Cells[I].Bounds == Feedback.Projected[I].Bounds);
				CHECK(Cells[I].Color == Feedback.Cells[I].Color);
			}
			F.Up(Offset(F, P, 17, 13));
			CHECK(!Access::Active(*F.Shell));
			CHECK(!GetCapture());
			CHECK(Bounds(F, Id) == Expected && F.Session().GetUndoCount() == History + 1);
			const auto NativeBounds = [&]
			{
				const auto B = F.Visual(Id).GetNativeBounds().value();
				RECT R{};
				CHECK(GetWindowRect(F.Visual(Id).GetHandle(), &R));
				MapWindowPoints(nullptr, F.Visual(Id).GetParent()->GetHandle(), reinterpret_cast<POINT*>(&R), 2);
				CHECK(R.left == B.Left && R.top == B.Top && R.right - R.left == B.Width && R.bottom - R.top == B.Height);
			};
			NativeBounds();
			F.Click(K::Undo);
			CHECK(Bounds(F, Id) == B && F.Snapshot().GetDocument() == Before.GetDocument());
			NativeBounds();
			F.Click(K::Redo);
			CHECK(Bounds(F, Id) == Expected);
			NativeBounds();
			auto& Current = dynamic_cast<TPropertyGrid&>(F.Visual(Id));
			CHECK(Current.GetRowCount() == 0 && Current.GetControlCount() == 0 && !Current.HasPendingEdit());
			CHECK(F.Shell->GetHandle() == Host);
			CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
			std::printf(
				"7Q_GRID_POINTER kind=%s same_host=%p show_delta=0 host_delta=0 capture=1 feedback_exact=1 commit=1 undo_redo=1 empty_design=1\n",
				Resize ? "southeast" : "body", Host);
		}

		void CustomControlPointer(TFixture& F, bool Resize)
		{
			const auto Host = F.Shell->GetHandle();
			F.Place("TExampleMeter");
			Access::Settle(*F.Shell);
			const auto Id = std::string(Access::Selected(*F.Shell));
			const auto B = Bounds(F, Id);
			const auto Before = F.Snapshot();
			const auto Scene = Access::Scene(*F.Shell);
			const auto History = F.Session().GetUndoCount();
			auto& Grid = dynamic_cast<DclExample::TMeter&>(F.Visual(Id));
			const auto Native = Grid.GetHandle();
			CHECK(Grid.GetMode() == TCreationMode::Design && Grid.GetLevel() == 40 &&
				Grid.GetOnLevelChange().GetBindingKind() == TEventBindingKind::Empty);
			CHECK(Scene.Eligible && !Scene.Fixed && Scene.Shape.GripCount == 8);
			const auto Role = Resize ? TGrip::SE : TGrip::Move;
			const auto P = Resize ? F.Grip(Role) : F.Body();
			F.Down(P, Resize);
			CHECK(Access::Active(*F.Shell));
			CHECK(GetCapture() == F.Canvas().GetHandle());
			F.Move(Offset(F, P, 17, 13));
			CHECK(Access::Active(*F.Shell));
			CHECK(GetCapture() == F.Canvas().GetHandle());
			CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
			CHECK(Bounds(F, Id) == B && Grid.GetHandle() == Native &&
				Grid.GetGeometry() ==
					Dcl::TControlGeometry(Dcl::TChildGeometry{
						{ static_cast<int>(B.Left), static_cast<int>(B.Top) }, static_cast<int>(B.Width), static_cast<int>(B.Height) }));
			const auto Expected = CalculateBounds(B, Role, 17, 13, false);
			const auto Projected = NativeBounds(F.Visual(Id),
				{ static_cast<int>(Expected.Left), static_cast<int>(Expected.Top), static_cast<int>(Expected.Width),
					static_cast<int>(Expected.Height) });
			const auto L = Scene.Basis.x + Projected.Left, T = Scene.Basis.y + Projected.Top;
			const auto Feedback = Adornment({ L, T, L + Projected.Width, T + Projected.Height }, *Scene.AdornmentView, false,
				GetSysColor(COLOR_HIGHLIGHT), TGrip::None, Scene.Align, Scene.HeightKind);
			std::array<Detail::TProjectedAdornmentCell, 64> Cells;
			const auto Count = Detail::TDesignTestAccess::AdornmentCells(F.Canvas(), Cells);
			CHECK(Count == Feedback.Count);
			for (std::size_t I = 0; I < std::min(Count, Feedback.Count); ++I)
			{
				CHECK(Cells[I].Bounds == Feedback.Projected[I].Bounds);
				CHECK(Cells[I].Color == Feedback.Cells[I].Color);
			}
			F.Up(Offset(F, P, 17, 13));
			CHECK(!Access::Active(*F.Shell));
			CHECK(!GetCapture());
			CHECK(Bounds(F, Id) == Expected && F.Session().GetUndoCount() == History + 1);
			const auto NativeBounds = [&]
			{
				const auto B = F.Visual(Id).GetNativeBounds().value();
				RECT R{};
				CHECK(GetWindowRect(F.Visual(Id).GetHandle(), &R));
				MapWindowPoints(nullptr, F.Visual(Id).GetParent()->GetHandle(), reinterpret_cast<POINT*>(&R), 2);
				CHECK(R.left == B.Left && R.top == B.Top && R.right - R.left == B.Width && R.bottom - R.top == B.Height);
			};
			NativeBounds();
			F.Click(K::Undo);
			CHECK(Bounds(F, Id) == B && F.Snapshot().GetDocument() == Before.GetDocument());
			NativeBounds();
			F.Click(K::Redo);
			CHECK(Bounds(F, Id) == Expected);
			NativeBounds();
			auto& Current = dynamic_cast<DclExample::TMeter&>(F.Visual(Id));
			CHECK(Current.GetLevel() == 40 && Current.GetOnLevelChange().GetBindingKind() == TEventBindingKind::Empty);
			CHECK(F.Shell->GetHandle() == Host);
			CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
			std::printf(
				"7R_CUSTOM_POINTER kind=%s same_host=%p show_delta=0 host_delta=0 capture=1 feedback_exact=1 commit=1 undo_redo=1 exact_custom=1 input_inert=1\n",
				Resize ? "southeast" : "body", Host);
		}

		void Move()
		{
			TFixture F;
			const auto Id = F.Place();
			const auto B = Bounds(F, Id);
			const auto Before = F.Snapshot();
			const auto History = F.Session().GetUndoCount();
			auto P = F.Body();
			const auto Native = F.Visual(Id).GetHandle();
			F.Down(P);
			CHECK(Access::Active(*F.Shell) && GetCapture() == F.Canvas().GetHandle());
			const auto Generation = F.Canvas().GetViewGeneration();
			F.Move(Offset(F, P, 20, -10));
			CHECK(Bounds(F, Id) == B && &F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == History);
			CHECK(F.Canvas().GetViewGeneration() == Generation && F.Visual(Id).GetHandle() == Native);
			F.Up(Offset(F, P, 25, -13));
			CHECK(Bounds(F, Id) == (TGestureBounds{ B.Left + 25, B.Top - 13, B.Width, B.Height }));
			CHECK(F.Session().GetUndoCount() == History + 1 && !Access::Active(*F.Shell) && GetCapture() == nullptr);
			F.Click(K::Undo);
			CHECK(Bounds(F, Id) == B);
			F.Click(K::Redo);
			CHECK(Bounds(F, Id).Left == B.Left + 25);
			CHECK(!F.App.GetLastException());
			PropertyGridPointer(F, false);
			CustomControlPointer(F, false);
		}

		void Cancel()
		{
			for (int Kind = 0; Kind < 9; ++Kind)
			{
				TFixture F;
				auto Id = F.Place();
				auto Before = F.Snapshot();
				F.Session().PrepareSavedMarker(Before).Publish();
				const auto Count = F.Session().GetUndoCount();
				auto P = F.Body();
				F.Down(P);
				if (Kind == 0)
				{
					F.Up(Offset(F, P, 3, 3));
				}
				else if (Kind == 1)
				{
					F.Move(Offset(F, P, 10, 5));
					F.Up(P);
				}
				else
				{
					F.Move(Offset(F, P, 10, 5));
					if (Kind == 2)
					{
						NativeSendMessage(F.Canvas().GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
					}
					if (Kind == 3)
					{
						NativeSendMessage(F.Canvas().GetHandle(), WM_KEYDOWN, VK_TAB, 0);
					}
					if (Kind == 4)
					{
						SetFocus(F.Edit("Geometry.x").GetHandle());
					}
					if (Kind == 5)
					{
						SetCapture(F.CapturePeer().GetHandle());
						ReleaseCapture();
					}
					if (Kind == 6)
					{
						NativeSendMessage(F.Canvas().GetHandle(), WM_CANCELMODE, 0, 0);
					}
					if (Kind == 7)
					{
						NativeSendMessage(F.Shell->GetHandle(), WM_ACTIVATEAPP, FALSE, 0);
					}
					if (Kind == 8)
					{
						TDesignerContextInput Menu(*F.Shell);
						const auto Right = [&]
						{
							NativeSendMessage(F.Canvas().GetHandle(), WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(P.x, P.y));
							NativeSendMessage(F.Canvas().GetHandle(), WM_RBUTTONUP, 0, MAKELPARAM(P.x, P.y));
							Menu.Check();
						};
						CHECK(Access::Active(*F.Shell));
						Right();
						CHECK(Menu.Opened == 0 && !Access::Active(*F.Shell) && !GetCapture());
						Right();
						CHECK(Menu.Opened == 1 && Access::Selected(*F.Shell) == Id && !F.Shell->GetNativePopupActive());
					}
				}
				CHECK(!Access::Active(*F.Shell) && GetCapture() != F.Canvas().GetHandle());
				CHECK(
					&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == Count && !F.Session().IsContentModified());
				CHECK(!F.App.GetLastException());
			}
		}

		void Resize()
		{
			for (auto Role : { TGrip::NW, TGrip::N, TGrip::NE, TGrip::E, TGrip::SE, TGrip::S, TGrip::SW, TGrip::W })
			{
				TFixture F;
				auto Id = F.Place();
				auto B = Bounds(F, Id);
				const auto Count = F.Session().GetUndoCount();
				auto P = F.Grip(Role);
				F.Down(P, true);
				CHECK(Access::Active(*F.Shell));
				F.Move(Offset(F, P, 10, 7));
				CHECK(Bounds(F, Id) == B);
				F.Up(Offset(F, P, 12, 8));
				CHECK(Bounds(F, Id) == CalculateBounds(B, Role, 12, 8, false));
				CHECK(F.Session().GetUndoCount() == Count + 1);
				CHECK(!F.App.GetLastException());
				if (Role == TGrip::SE)
				{
					PropertyGridPointer(F, true);
					CustomControlPointer(F, true);
				}
			}
			for (auto Role : { TGrip::E, TGrip::S, TGrip::SE })
			{
				TFixture F;
				const auto Id = F.Root();
				auto B = Bounds(F, Id);
				auto Origin = F.Canvas().GetViewOrigin();
				auto P = F.Grip(Role);
				F.Down(P, true);
				F.Up(Offset(F, P, 12, 8));
				CHECK(Bounds(F, Id) == CalculateBounds(B, Role, 12, 8, true));
				CHECK(F.Canvas().GetViewOrigin().X == Origin.X && F.Canvas().GetViewOrigin().Y == Origin.Y);
			}
			TFixture F;
			auto Id = F.Place();
			const std::array Zero{ TFormProperty("Geometry",
				[&]
				{
					auto G = std::get<TChildGeometry>(F.Visual(Id).GetGeometry());
					G.Width = 0;
					G.Height = 0;
					G.Position.X = -5;
					return TControlGeometry{ G };
				}()) };
			F.Patch(Id, Zero);
			if (Access::Scene(*F.Shell).Shape.GripCount != 1)
			{
				const auto B = F.Visual(Id).GetNativeBounds().value();
				std::printf("ZERO_GRIP_FAILURE status=%u assigned=%d,%d,%d,%d parent_status=%u grips=%zu\n",
					static_cast<unsigned>(F.Visual(Id).GetLayoutStatus()), B.Left, B.Top, B.Width, B.Height,
					static_cast<unsigned>(F.Visual(Id).GetParent()->GetLayoutStatus()), Access::Scene(*F.Shell).Shape.GripCount);
			}
			// The compact move grip lies outside the parent client; only SE intersects it.
			CHECK(Access::Scene(*F.Shell).Shape.GripCount == 1 && Access::Scene(*F.Shell).Shape.Grips[0].second == TGrip::SE);
			auto P = F.Grip(TGrip::SE);
			F.Down(P, true);
			F.Up(Offset(F, P, 15, 9));
			CHECK(Bounds(F, Id).Width == 15 && Bounds(F, Id).Height == 9 && Bounds(F, Id).Left == -5);
			F.Click(K::SnapToGrid);
			for (const auto Role : { TGrip::NW, TGrip::N, TGrip::NE, TGrip::E, TGrip::SE, TGrip::S, TGrip::SW, TGrip::W })
			{
				F.Patch(Id, std::array{ TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 17, 19 }, 80, 64 } }) });
				const auto Before = F.Snapshot();
				const auto History = F.Session().GetUndoCount();
				const auto B = Bounds(F, Id);
				const auto Scene = Access::Scene(*F.Shell);
				P = F.Grip(Role);
				F.Down(P, true);
				F.Move(Offset(F, P, 5, -7));
				const auto Expected = CalculateBounds(B, Role, 5, -7, false, TGeometryGrid(true, 8));
				CHECK(F.Snapshot().GetDocument() == Before.GetDocument() && F.Session().GetUndoCount() == History);
				const auto Projected = NativeBounds(F.Visual(Id),
					{ static_cast<int>(Expected.Left), static_cast<int>(Expected.Top), static_cast<int>(Expected.Width),
						static_cast<int>(Expected.Height) });
				const auto L = static_cast<std::int64_t>(Scene.Basis.x) + Projected.Left,
						   T = static_cast<std::int64_t>(Scene.Basis.y) + Projected.Top;
				const auto Shape = Adornment(
					{ L, T, L + Projected.Width, T + Projected.Height }, *Scene.AdornmentView, false, GetSysColor(COLOR_HIGHLIGHT), TGrip::None);
				std::vector<Detail::TProjectedAdornmentCell> Cells;
				for (std::size_t I = 0; I < Shape.Count; ++I)
				{
					const auto& R = Shape.Projected[I].Bounds;
					const auto Clip = Intersect(
						{ R.Left, R.Top, static_cast<std::int64_t>(R.Left) + R.Width, static_cast<std::int64_t>(R.Top) + R.Height }, Scene.Clip);
					if (Clip.Left < Clip.Right && Clip.Top < Clip.Bottom)
						Cells.push_back({ { static_cast<LONG>(Clip.Left), static_cast<LONG>(Clip.Top), static_cast<LONG>(Clip.Right - Clip.Left),
											  static_cast<LONG>(Clip.Bottom - Clip.Top) },
							Shape.Cells[I].Color });
				}
				std::vector<Detail::TProjectedAdornmentCell> Actual(Cells.size());
				CHECK(Detail::TDesignTestAccess::AdornmentCells(F.Canvas(), Actual) == Cells.size());
				for (std::size_t I = 0; I < Cells.size(); ++I)
					CHECK(Cells[I] == Actual[I]);
				F.Up(Offset(F, P, 5, -7));
				CHECK(Bounds(F, Id) == Expected && F.Session().GetUndoCount() == History + 1);
				F.Click(K::Undo);
				CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
			}
			F.Patch(Id,
				std::array{ TFormProperty("Geometry",
					[&]
					{
						auto G = std::get<TChildGeometry>(F.Visual(Id).GetGeometry());
						G.Position = TLogicalPoint{ 4, 4 };
						return TControlGeometry{ G };
					}()) });
			P = F.Body();
			F.Down(P);
			F.Move(Offset(F, P, -8, -8));
			F.Up(Offset(F, P, -8, -8));
			CHECK(Bounds(F, Id).Left == -8 && Bounds(F, Id).Top == -8);
			std::puts("7T_GRID_POINTER all_eight_grips=1 feedback_tuple_exact=1 commit_same_plan=1 undo=1 negative_ties_away=1");
		}

		void Reentrant()
		{
			for (int Kind = 0; Kind < 4; ++Kind)
			{
				TFixture F;
				F.Place();
				auto Before = F.Snapshot();
				auto Count = F.Session().GetUndoCount();
				auto P = F.Body();
				F.Down(P);
				HookAction = [&]
				{
					if (Kind == 0)
					{
						F.Up(Offset(F, P, 25, 10));
					}
					if (Kind == 1)
					{
						F.Click(K::Undo);
						F.Click(K::Redo);
					}
					if (Kind == 2)
					{
						NativeSendMessage(F.Canvas().GetHandle(), WM_KEYDOWN, VK_ESCAPE, 0);
					}
					if (Kind == 3)
					{
						NativeSendMessage(F.Canvas().GetHandle(), WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(P.x, P.y));
					}
				};
				Detail::TDesignTestAccess::AfterRegion(Hook);
				F.Move(Offset(F, P, 20, 5));
				CHECK(!Access::Active(*F.Shell) && GetCapture() == nullptr);
				CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == Count);
				CHECK(!F.App.GetLastException());
			}
			TFixture F;
			F.Place();
			auto Before = F.Snapshot();
			auto Count = F.Session().GetUndoCount();
			auto P = F.Body();
			F.Down(P);
			// Same snapshot after away/back is still a stale model draft.
			CHECK(F.Session().Undo() && F.Session().Redo());
			F.Up(Offset(F, P, 25, 10));
			CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == Count && !Access::Active(*F.Shell));
			CHECK(!F.App.GetLastException());
		}

		void Pump()
		{
			MSG M{};
			while (PeekMessageW(&M, nullptr, 0, 0, PM_REMOVE))
			{
				TranslateMessage(&M);
				DispatchMessageW(&M);
			}
		}

		void Geometry()
		{
			TFixture F;
			auto Edit = F.Session().BeginEdit("nested fixture");
			const std::array PanelProps{ TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 80, 50 }, 180, 140 } }) };
			auto Panel = Edit.Insert("TPanel", F.Root(), F.Root(), "Panel", true, PanelProps);
			const std::array ChildProps{ TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 20, 25 }, 80, 30 } }),
				TFormProperty("Visible", false), TFormProperty("Enabled", false) };
			auto Child = Edit.Insert("TButton", F.Root(), Panel, "HiddenButton", true, ChildProps);
			auto Nonvisual = Edit.Insert("TComponent", F.Root(), {}, "Data", true);
			F.Session().Commit(std::move(Edit));
			Access::Refresh(*F.Shell);
			Access::Select(*F.Shell, Child);
			Access::Settle(*F.Shell);
			CHECK(F.Visual(Child).Owner == &Access::Preview(*F.Shell).GetRoot() && F.Visual(Child).Parent == &F.Visual(Panel));
			CHECK(!F.Visual(Child).Visible && !F.Visual(Child).Enabled && IsWindowVisible(F.Visual(Child).GetHandle()));
			POINT ParentOrigin{};
			MapWindowPoints(F.Visual(Panel).GetHandle(), F.Canvas().GetHandle(), &ParentOrigin, 1);
			CHECK(Access::Scene(*F.Shell).Rectangle.Left == ParentOrigin.x + 20 && Access::Scene(*F.Shell).Rectangle.Top == ParentOrigin.y + 25);
			auto P = F.Body();
			F.Down(P);
			F.Up(Offset(F, P, -30, -35));
			CHECK(Bounds(F, Child).Left == -10 && Bounds(F, Child).Top == -10);
			Access::Select(*F.Shell, Nonvisual);
			Access::Settle(*F.Shell);
			CHECK(!F.Plane() && Access::Scene(*F.Shell).Shape.Count == 0);
			Access::Select(*F.Shell, Child);
			Access::Settle(*F.Shell);
			const std::array Outside{ TFormProperty("Geometry",
				[&]
				{
					auto G = std::get<TChildGeometry>(F.Visual(Child).GetGeometry());
					G.Position.X = 3000;
					return TControlGeometry{ G };
				}()) };
			F.Patch(Child, Outside);
			CHECK(!F.Plane() && !Access::Scene(*F.Shell).Eligible);
			const std::array Return{ TFormProperty("Geometry",
				[&]
				{
					auto G = std::get<TChildGeometry>(F.Visual(Child).GetGeometry());
					G.Position = TLogicalPoint{ 20, 25 };
					return TControlGeometry{ G };
				}()) };
			F.Patch(Child, Return);
			P = F.Body();
			F.Down(P);
			const auto Before = F.Snapshot();
			Access::Origin(*F.Shell, { 40, 55 });
			Pump();
			CHECK(!Access::Active(*F.Shell) && &Before.GetDocument() == &F.Snapshot().GetDocument() && F.Plane());
			P = F.Body();
			F.Down(P);
			CHECK(SetWindowPos(F.Shell->GetHandle(), nullptr, 45, 45, 0, 0, SWP_NOSIZE | SWP_NOZORDER));
			Pump();
			CHECK(!Access::Active(*F.Shell) && GetCapture() == nullptr && F.Plane() && !F.App.GetLastException());
			auto Point = F.Grip(TGrip::SE);
			CHECK(UpdateWindow(F.Plane()));
			ClientToScreen(F.Canvas().GetHandle(), &Point);
			const TWindowImage Image(F.Shell->GetHandle(), F.Plane());
			const auto Pixel = Image.PixelAtScreen(Point);
			if (Pixel != GetSysColor(COLOR_HIGHLIGHT))
			{
				Image.Report(F.Plane(), "gesture grip", Point);
				GripPixelFailure(F.Plane(), F.Canvas().GetHandle(), Point, Pixel, S_OK, Image.GetDc(), Image.GetBounds());
				throw std::runtime_error("Gesture grip pixel mismatch");
			}
			CHECK(Pixel == GetSysColor(COLOR_HIGHLIGHT));
			const std::array Large{ TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { -500, -500 }, 2000, 2000 } }) };
			F.Patch(Child, Large);
			CHECK(F.Plane() && Access::Scene(*F.Shell).Shape.GripCount == 0);
			const auto BodyPixels = F.Canvas().SurfaceToPixels(F.Canvas().FormToSurface({ 120, 100 }));
			POINT Body{ BodyPixels.X, BodyPixels.Y };
			F.Down(Body);
			CHECK(Access::Active(*F.Shell));
			F.Move(Offset(F, Body, 15, 5));
			F.Up(Offset(F, Body, 20, 10));
			CHECK(Bounds(F, Child).Left == -480 && Bounds(F, Child).Top == -490 && !F.App.GetLastException());
		}

		LRESULT CALLBACK CaptureHook(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam, UINT_PTR Id, DWORD_PTR)
		{
			if (Message == WM_CAPTURECHANGED && HookAction)
			{
				Hook();
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, CaptureHook, Id);
			}
			return DefSubclassProc(Window, Message, WParam, LParam);
		}

		void Completion()
		{
			{
				TFixture F;
				Access::Select(*F.Shell, F.Root());
				Access::Settle(*F.Shell);
				const auto Before = F.Snapshot();
				const auto History = F.Session().GetUndoCount();
				auto& Editor = F.Edit("Geometry.clientWidth");
				Editor.Text = L"100000";
				NativeSendMessage(Editor.GetHandle(), WM_KEYDOWN, VK_RETURN, 0);
				Access::Settle(*F.Shell);
				CHECK(Bounds(F, F.Root()).Width == 100000 && F.Session().GetUndoCount() == History + 1);
				CHECK(F.Canvas().IsViewActive() && !F.App.GetLastException() && !Access::Active(*F.Shell) && !GetCapture());
				const auto Pixels = F.Visual(F.Root()).GetNativeBounds().value();
				CHECK(Pixels.Width < LogicalToPixels(TLogicalSize{ 100000, 0 }, F.Canvas().GetWindowDpi().value()).Width);
				F.Click(K::Undo);
				CHECK(F.Snapshot().GetDocument() == Before.GetDocument());
				std::puts("NATIVE_GEOMETRY_INSPECTOR canonical_large=1 normalized_preview=1 history_one=1 undo_exact=1 no_capture=1");
			}
			for (bool Acquisition : { false, true })
			{
				TFixture F;
				F.Place();
				auto Before = F.Snapshot();
				auto Count = F.Session().GetUndoCount();
				auto P = F.Body();
				const auto Window = Acquisition ? F.CapturePeer().GetHandle() : F.Canvas().GetHandle();
				F.Install(Acquisition ? static_cast<TWinControl&>(F.CapturePeer()) : F.Canvas(), CaptureHook, 87);
				if (Acquisition)
				{
					SetCapture(Window);
				}
				else
				{
					F.Down(P);
					F.Move(Offset(F, P, 15, 8));
				}
				HookAction = [&]
				{
					F.Click(K::Undo);
					F.Click(K::Redo);
				};
				if (Acquisition)
				{
					F.Down(P);
				}
				else
				{
					F.Up(Offset(F, P, 20, 10));
				}
				HookAction = {};
				CHECK(GetCapture() != F.Canvas().GetHandle() && !Access::Active(*F.Shell));
				CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == Count && !F.App.GetLastException());
			}
			{
				TFixture F;
				auto Id = F.Place();
				Access::Select(*F.Shell, F.Root());
				Access::Settle(*F.Shell);
				auto B = Bounds(F, Id);
				const auto Native = F.Visual(Id).GetHandle();
				POINT Local = NativePoint(F.Visual(Id), { 40, 15 });
				MapWindowPoints(Native, F.Canvas().GetHandle(), &Local, 1);
				F.Down(Local);
				F.Up(Local);
				Access::Settle(*F.Shell);
				CHECK(Access::Scene(*F.Shell).Id == Id && !Access::Active(*F.Shell));
				F.Down(F.Body());
				CHECK(Access::Active(*F.Shell));
				F.Up(F.Body());
				CHECK(Bounds(F, Id) == B);
				auto& Caption = F.Edit("Caption");
				Caption.SelectAll();
				const wchar_t Text[] = L"pending";
				NativeSendMessage(Caption.GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(Text));
				const auto Count = F.Session().GetUndoCount();
				F.Down(F.Body());
				CHECK(!Access::Active(*F.Shell) && F.Session().GetUndoCount() == Count + 1);
				DesignerToolboxInput(*F.Shell, "TButton");
				CHECK(!F.Plane());
				F.Click(K::Pointer);
				CHECK(F.Plane());
			}
			{
				TFixture F;
				const std::array Negative{ TFormProperty("Geometry",
					[&]
					{
						auto G = std::get<TFormGeometry>(F.Visual(F.Root()).GetGeometry());
						G.DesktopPosition.X = -1000;
						return TControlGeometry{ G };
					}()) };
				F.Patch(F.Root(), Negative);
				const auto Before = F.Snapshot();
				const auto Count = F.Session().GetUndoCount();
				auto P = F.Grip(TGrip::E);
				P.x -= 3;
				F.Down(P, true);
				CHECK(Access::Active(*F.Shell));
				TDesignInput Input;
				Input.Kind = TDesignInputKind::PointerMove;
				Input.Button = WM_MOUSEMOVE;
				Input.Generation = F.Canvas().GetViewGeneration();
				POINT PixelOrigin{};
				CHECK(ClientToScreen(F.Canvas().GetHandle(), &PixelOrigin));
				// The desktop position is independent of client resizing. Exercise a
				// signed-range shrink from the actual canvas origin without native mapping wrap.
				const auto ScreenLeft = std::max<std::int64_t>(INT_MIN, static_cast<std::int64_t>(INT_MIN) + PixelOrigin.x);
				Input.ScreenPosition = { static_cast<int>(ScreenLeft), PixelOrigin.y + P.y };
				POINT ExtremePixels{ Input.ScreenPosition.X, Input.ScreenPosition.Y };
				SetLastError(0);
				CHECK(MapWindowPoints(HWND_DESKTOP, F.Canvas().GetHandle(), &ExtremePixels, 1) != 0 || GetLastError() == 0);
				std::printf("7W_SIGNED_RANGE_GESTURE start=%ld current=%ld delta=%lld client_width=%lld\n", P.x, ExtremePixels.x,
					static_cast<long long>(ExtremePixels.x) - P.x, Bounds(F, F.Root()).Width);
				Input.SurfacePosition = F.Canvas().SurfacePixelsToLogical({ ExtremePixels.x, ExtremePixels.y });
				Access::Typed(*F.Shell, Input);
				Input.Kind = TDesignInputKind::PointerUp;
				Input.Button = WM_LBUTTONUP;
				Access::Typed(*F.Shell, Input);
				CHECK(&F.Snapshot().GetDocument() == &Before.GetDocument() && F.Session().GetUndoCount() == Count);
				CHECK(!Access::Active(*F.Shell) && GetCapture() == nullptr && !F.App.GetLastException());
			}
		}

		void Failure()
		{
			TFixture F;
			const auto Id = F.Place();
			const auto B = Bounds(F, Id);
			auto Count = F.Session().GetUndoCount();
			auto P = F.Body();
			F.Down(P);
			Detail::TDesignTestAccess::Fail(Detail::TDesignFault::RegionTransfer);
			F.Move(Offset(F, P, 20, 5));
			std::wprintf(L"feedback failure status: %ls\n", F.Control<TStatusBar>("StatusBar").GetPanel(3).Text.c_str());
			CHECK(!Access::Active(*F.Shell) && GetCapture() == nullptr && Bounds(F, Id) == B && F.Session().GetUndoCount() == Count);
			std::array<wchar_t, 1024> NativeStatus{};
			NativeSendMessage(F.Control<TStatusBar>("StatusBar").GetHandle(), SB_GETTEXTW, 3, reinterpret_cast<LPARAM>(NativeStatus.data()));
			CHECK(std::wstring_view(NativeStatus.data()).find(L"Retry preview") != std::wstring_view::npos);
			F.Click(K::RetryPreview);
			CHECK(F.Plane());
			P = F.Body();
			F.Down(P);
			Access::FailPreview(*F.Shell);
			F.Up(Offset(F, P, 20, 5));
			CHECK(F.Session().GetUndoCount() == Count + 1 && !F.Canvas().IsViewActive());
			F.Click(K::RetryPreview);
			CHECK(F.Canvas().IsViewActive() && Bounds(F, Id).Left == B.Left + 20);
			F.Click(K::Undo);
			const auto After = Bounds(F, Id);
			std::printf("undo bounds %lld/%lld/%lld/%lld expected %lld/%lld/%lld/%lld exception=%d\n", After.Left, After.Top, After.Width,
				After.Height, B.Left, B.Top, B.Width, B.Height, F.App.GetLastException() != nullptr);
			if (F.App.GetLastException())
			{
				try
				{
					std::rethrow_exception(F.App.GetLastException());
				}
				catch (const std::exception& E)
				{
					std::printf("application error: %s\n", E.what());
				}
			}
			CHECK(Bounds(F, Id) == B && !F.App.GetLastException());
		}

		std::function<void(UINT)> CommandActor;

		LRESULT CALLBACK CommandHook(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR)
		{
			if (M >= WM_APP + 230 && M <= WM_APP + 234)
			{
				auto Call = CommandActor;
				Call(M);
				return 0;
			}
			if (M == WM_NCDESTROY)
				RemoveWindowSubclass(H, CommandHook, Id);
			return DefSubclassProc(H, M, W, L);
		}

		struct TQueuedDesignerInput
		{
			TFixture& F;
			TScopedKeyboardState Keyboard;
			int Case = 0;
			unsigned Saves = 0, Hooks = 0;
			std::size_t History = 0;
			std::uint64_t Session = 0, AfterHookCommand = 0;
			TDocumentSnapshot Source, BeforeUndo;
			std::string Child;
			std::filesystem::path Saved = std::filesystem::absolute(std::filesystem::path(DCL_TEST_WORK_ROOT) / "queued-designer-save.dclForm");
			std::filesystem::path Opened = std::filesystem::absolute(std::filesystem::path(DCL_TEST_WORK_ROOT) / "queued-designer-open.dclForm");

			void Setup()
			{
				Access::Refresh(*F.Shell);
				Access::Settle(*F.Shell);
				if (Case == 0)
				{
					std::filesystem::remove(Saved);
					Access::SavePathDecision(*F.Shell,
						[this]() -> std::optional<std::filesystem::path>
						{
							++Saves;
							return Saved;
						});
				}
				if (Case == 1)
				{
					BeforeUndo = F.Snapshot();
					F.Patch(F.Root(), std::array{ TFormProperty("Caption", std::string("Queued undo")) });
				}
				if (Case == 2)
				{
					F.Session().PrepareSavedMarker(F.Snapshot()).Publish();
					F.Click(K::New);
				}
				if (Case == 3)
				{
					auto Data = F.Snapshot().GetDocument();
					for (auto& N : Data.GetData().Nodes)
						if (N.Id == Data.GetData().Root)
							for (auto& P : N.Properties)
								if (P.Name == "Caption")
									P.Value = std::string("Opened queued document");
					SaveFormFile(Opened, Data, Access::Catalog(*F.Shell).GetFormCatalog());
				}
				if (Case == 4)
				{
					auto Edit = F.Session().BeginEdit("Queued selection fixture");
					Child = Edit.Insert("TButton", F.Root(), F.Root(), "QueuedChild", false);
					CHECK(F.Session().Commit(std::move(Edit)));
					Access::Settle(*F.Shell);
					F.Session().Select(std::array<std::string_view, 1>{ F.Root() });
					Access::Settle(*F.Shell);
				}
				F.Session().PrepareSavedMarker(F.Snapshot()).Publish();
				Access::Settle(*F.Shell);
				Source = F.Snapshot();
				History = F.Session().GetUndoCount();
				Session = Access::SessionSerial(*F.Shell);
				HookAction = [this]
				{
					++Hooks;
					F.Canvas().RefreshView();
					CHECK(Detail::TDesignTestAccess::StaleRetrieved(F.Canvas()));
					if (Case == 2)
						F.Click(K::New);
					if (Case == 3)
						Access::LoadFixture(*F.Shell, Opened);
					if (Case == 4)
					{
						F.Session().Select(std::array<std::string_view, 1>{ Child });
						Access::Settle(*F.Shell);
					}
					if (Case == 5)
						Access::QuestionBlocked(*F.Shell, true);
					if (Case == 6)
						F.Patch(F.Root(), std::array{ TFormProperty("Caption", std::string("Changed after retrieval")) });
					if (Case == 7)
					{
						auto& Edit = F.Edit(Access::Scene(*F.Shell).Root ? "Geometry.clientWidth" : "Geometry.width");
						Edit.Text = L"123";
						CHECK(GetFocus() == Edit.GetHandle());
					}
					AfterHookCommand = Access::CommandSerial(*F.Shell);
				};
				Detail::TDesignTestAccess::AfterRetrieve(Hook);
				std::array<BYTE, 256> Keys{};
				Keys[VK_CONTROL] = 0x80;
				Keyboard.Set(Keys);
				CHECK(SetFocus(F.Canvas().GetHandle()) || GetFocus() == F.Canvas().GetHandle());
				CHECK(PostMessageW(F.Canvas().GetHandle(), WM_KEYDOWN, Case == 1 ? 'Z' : 'S', 0));
				CHECK(PostMessageW(F.Shell->GetHandle(), WM_APP + 234, 0, 0));
			}

			void Finish()
			{
				Keyboard.Restore();
				if (auto Error = Detail::TDesignTestAccess::TakeRetrievedFailure())
				{
					try
					{
						std::rethrow_exception(Error);
					}
					catch (const std::exception& E)
					{
						std::fprintf(stderr, "DESIGNER_QUEUED_HOOK_FAILURE case=%d what=%s\n", Case, E.what());
					}
					catch (...)
					{
						std::fprintf(stderr, "DESIGNER_QUEUED_HOOK_FAILURE case=%d nonstandard=1\n", Case);
					}
					CHECK(false && "Designer queued retrieval hook failed");
					F.Shell->Close();
					return;
				}
				CHECK(!HookAction && Hooks == static_cast<unsigned>(Case + 1));
				CHECK(Access::CommandSerial(*F.Shell) == AfterHookCommand + (Case < 2 ? 1u : 0u));
				if (Case == 0)
				{
					CHECK(Saves == 1 && Access::Path(*F.Shell) == Saved && !F.Session().IsContentModified());
					CHECK(ReadFormFile(Saved, Access::Catalog(*F.Shell).GetFormCatalog()) == Source.GetDocument());
					CHECK(F.Session().GetUndoCount() == History && F.Snapshot().GetDocument() == Source.GetDocument());
				}
				else
					CHECK(Saves == 1);
				if (Case == 1)
					CHECK(F.Snapshot().GetDocument() == BeforeUndo.GetDocument() && F.Session().GetUndoCount() == History - 1 &&
						F.Session().GetRedoCount() == 1);
				if (Case == 2 || Case == 3)
					CHECK(Access::SessionSerial(*F.Shell) > Session && !F.Session().GetUndoCount());
				else
					CHECK(Access::SessionSerial(*F.Shell) == Session);
				if (Case == 4)
					CHECK(F.Snapshot().GetDocument() == Source.GetDocument() && F.Session().GetUndoCount() == History &&
						F.Session().GetSelection().back() == Child);
				if (Case == 5)
				{
					CHECK(F.Snapshot().GetDocument() == Source.GetDocument());
					Access::QuestionBlocked(*F.Shell, false);
				}
				if (Case == 6)
					CHECK(F.Session().GetUndoCount() == History + 1);
				if (Case == 7)
				{
					auto& Grid = F.Control<TPropertyGrid>("PropertiesGrid");
					CHECK(Grid.HasPendingEdit() && F.Snapshot().GetDocument() == Source.GetDocument() && F.Session().GetUndoCount() == History);
					Grid.CancelEdit();
				}
				std::printf(
					"7T_DESIGNER_QUEUED case=%d save_choices=%u command_attempts=%u document_session_checked=1\n", Case, Saves, Case < 2 ? 1u : 0u);
				if (++Case < 8)
					CHECK(PostMessageW(F.Shell->GetHandle(), WM_APP + 233, 0, 0));
				else
				{
					F.Session().PrepareSavedMarker(F.Snapshot()).Publish();
					F.Shell->Close();
					std::filesystem::remove(Saved);
					std::filesystem::remove(Opened);
				}
			}
		};

		void CommandAttempts()
		{
			TFixture F;
			F.Place();
			// Question actors use the already admitted gesture host and add no visible dialog.
			const auto QuestionSource = F.Snapshot();
			const auto QuestionHistory = F.Session().GetUndoCount();
			unsigned QuestionDecisions = 0, ChooserDecisions = 0, UnexpectedChooserAttempts = 0;
			Access::SavePathDecision(*F.Shell,
				[&]() -> std::optional<std::filesystem::path>
				{
					++ChooserDecisions;
					return {};
				});
			for (const auto Answer : { TQuestionResult::Cancel, TQuestionResult::Save })
			{
				Access::QuestionDecision(*F.Shell,
					[&](const TQuestionOptions&)
					{
						++QuestionDecisions;
						CHECK(!Access::Ready(*F.Shell) && !Access::Scene(*F.Shell).Eligible);
						return Answer;
					});
				F.Click(K::New);
				Access::Settle(*F.Shell);
				CHECK(Access::QuestionIdle(*F.Shell) && Access::Scene(*F.Shell).Eligible);
				CHECK(F.Snapshot().GetDocument() == QuestionSource.GetDocument() && F.Session().GetUndoCount() == QuestionHistory);
				const auto Body = F.Body();
				F.Down(Body);
				CHECK(Access::Active(*F.Shell));
				CHECK(GetCapture() == F.Canvas().GetHandle());
				F.Up(Body);
				CHECK(!Access::Active(*F.Shell) && !GetCapture() && F.Session().GetUndoCount() == QuestionHistory);
			}
			CHECK(QuestionDecisions == 2 && ChooserDecisions == 1 && !F.App.GetLastException());
			Access::QuestionDecision(*F.Shell, {});
			Access::SavePathDecision(*F.Shell,
				[&]() -> std::optional<std::filesystem::path>
				{
					++UnexpectedChooserAttempts;
					CHECK(false && "Blocked command attempted a native file chooser");
					return {};
				});
			std::puts(
				"QUESTION_EXIT_GESTURE real_question_dispatch=2 cancel_and_save_chooser_cancel=1 decision_seam_calls=2 save_path_seam_calls=1 native_file_dialogs=0 phase_suppression_restored=1 immediate_capture=1 extra_shows=0");
			const auto Count = F.Session().GetUndoCount();
			const auto Before = F.Snapshot();
			const auto P = F.Body();
			TScopedKeyboardState Keyboard;
			std::array<BYTE, 256> Keys{};
			int Kind = 0;
			std::uint64_t Serial = 0, BeforeQuestionGeneration = 0;
			TQueuedDesignerInput Queued{ F };
			F.Install(*F.Shell, CommandHook, 231);
			const auto PostKey = [&]
			{
				UINT Key = VK_F5, Message = WM_KEYDOWN;
				Keys.fill(0);
				if (Kind == 1)
				{
					Key = 'Y';
					Keys[VK_CONTROL] = 0x80;
				}
				if (Kind == 2 || Kind == 3)
				{
					Key = 'S';
					Keys[VK_CONTROL] = 0x80;
				}
				if (Kind == 4)
				{
					Key = 'F';
					Message = WM_SYSKEYDOWN;
					Keys[VK_MENU] = 0x80;
				}
				Keyboard.Set(Keys);
				CHECK(PostMessageW(F.Canvas().GetHandle(), Message, Key, Kind == 4 ? (LPARAM{ 1 } << 29) : 0));
				CHECK(PostMessageW(F.Shell->GetHandle(), WM_APP + 231, 0, 0));
			};
			CommandActor = [&](UINT M)
			{
				if (M == WM_APP + 233)
				{
					Queued.Setup();
					return;
				}
				if (M == WM_APP + 234)
				{
					Queued.Finish();
					return;
				}
				if (M == WM_APP + 232)
				{
					CHECK(Kind == 3 && F.Canvas().GetViewGeneration() > BeforeQuestionGeneration);
					CHECK(Access::QuestionShowing(*F.Shell));
					CHECK(!Access::RecoveryRestoreQueued(*F.Shell));
					CHECK(!Access::QuestionQueued(*F.Shell));
					SetFocus(F.Canvas().GetHandle());
					CHECK(GetFocus() == F.Canvas().GetHandle());
					PostKey();
					return;
				}
				if (M == WM_APP + 230)
				{
					Access::Settle(*F.Shell);
					CHECK(!Access::Active(*F.Shell) && !GetCapture());
					F.Down(P);
					F.Move(Offset(F, P, 20, 5));
					CHECK(Access::Active(*F.Shell));
					CHECK(GetCapture() == F.Canvas().GetHandle());
					Serial = Access::CommandSerial(*F.Shell);
					SetFocus(F.Canvas().GetHandle());
					CHECK(GetFocus() == F.Canvas().GetHandle());
					if (Kind == 2)
						Access::Busy(*F.Shell, true);
					if (Kind == 3)
					{
						BeforeQuestionGeneration = F.Canvas().GetViewGeneration();
						Access::QuestionBlocked(*F.Shell, true);
						CHECK(PostMessageW(F.Shell->GetHandle(), WM_APP + 232, 0, 0));
						return;
					}
					PostKey();
				}
				else
				{
					CHECK(Access::CommandSerial(*F.Shell) == Serial + 1);
					CHECK(!Access::Active(*F.Shell) && GetCapture() != F.Canvas().GetHandle());
					CHECK(F.Session().GetUndoCount() == Count && &F.Snapshot().GetDocument() == &Before.GetDocument());
					if (Kind == 4)
					{
						CHECK(F.Shell->GetNativePopupActive());
						NativeSendMessage(F.Shell->GetHandle(), WM_CANCELMODE, 0, 0);
					}
					Access::Busy(*F.Shell, false);
					Access::QuestionBlocked(*F.Shell, false);
					F.Up(Offset(F, P, 20, 5));
					CHECK(F.Session().GetUndoCount() == Count);
					Keyboard.Restore();
					std::printf("GESTURE_COMMAND_CASE kind=%d passed\n", Kind);
					if (++Kind < 5)
						CHECK(PostMessageW(F.Shell->GetHandle(), WM_APP + 230, 0, 0));
					else
					{
						F.Session().PrepareSavedMarker(F.Snapshot()).Publish();
						CHECK(PostMessageW(F.Shell->GetHandle(), WM_APP + 233, 0, 0));
					}
				}
			};
			CHECK(PostMessageW(F.Shell->GetHandle(), WM_APP + 230, 0, 0));
			CHECK(F.App.Run(*F.Shell) == 0 && Kind == 5 && !F.App.GetLastException());
			CHECK(Queued.Case == 8 && Queued.Hooks == 8 && Queued.Saves == 1);
			CHECK(UnexpectedChooserAttempts == 0);
			Access::SavePathDecision(*F.Shell, {});
			CommandActor = {};
		}
	}

	// Capture mode: frames and a repaint trace of a move and a resize gesture.
	namespace
	{
		std::map<HWND, std::pair<int, int>>* TracedPaints = nullptr;

		LRESULT CALLBACK TracePaints(int Code, WPARAM W, LPARAM L)
		{
			if (Code == HC_ACTION && TracedPaints)
			{
				const auto& Message = *reinterpret_cast<const CWPSTRUCT*>(L);
				if (Message.message == WM_PAINT)
					++(*TracedPaints)[Message.hwnd].first;
				if (Message.message == WM_ERASEBKGND)
					++(*TracedPaints)[Message.hwnd].second;
			}
			return CallNextHookEx(nullptr, Code, W, L);
		}
	}

	// The native toolbox list reports a press that moved past the drag threshold.
	void ToolboxBeginDrag(TFixture& F, std::string_view Class)
	{
		DesignerToolboxInput(*F.Shell, Class);
		auto& List = F.Control<TListView>("Toolbox");
		int Index = 0;
		while (List.GetItems().Get(static_cast<std::size_t>(Index)).Key != Class)
			++Index;
		NMLISTVIEW Notify{};
		Notify.hdr.hwndFrom = List.GetHandle();
		Notify.hdr.idFrom = static_cast<UINT_PTR>(GetDlgCtrlID(List.GetHandle()));
		Notify.hdr.code = LVN_BEGINDRAG;
		Notify.iItem = Index;
		NativeSendMessage(GetParent(List.GetHandle()), WM_NOTIFY, Notify.hdr.idFrom, reinterpret_cast<LPARAM>(&Notify));
	}

	// A canvas point at a 96-unit client position of a preview control.
	POINT CanvasPoint(TFixture& F, std::string_view Id, TLogicalPoint Position)
	{
		auto Point = NativePoint(F.Visual(Id), Position);
		MapWindowPoints(F.Visual(Id).GetHandle(), F.Canvas().GetHandle(), &Point, 1);
		return Point;
	}

	void ToolboxDrop()
	{
		TFixture F;
		auto& Tray = F.Control<TListView>("ComponentTray");
		const auto Canvas = F.Canvas().GetHandle();
		const auto Position = [&](std::string_view Id)
		{
			return std::get<TChildGeometry>(F.Visual(Id).GetGeometry()).Position;
		};
		const auto History = F.Session().GetUndoCount();
		F.Control<TListView>("Toolbox").SetGroupCollapsed("#all", false);
		ToolboxBeginDrag(F, "#all:TPanel");
		CHECK(GetCapture() == Canvas && Access::Armed(*F.Shell) == "TPanel");
		F.Move(CanvasPoint(F, F.Root(), { 50, 45 }));
		CHECK(GetCapture() == Canvas && F.Plane() && GetCursor() == LoadCursorW(nullptr, IDC_ARROW));
		std::array<Detail::TProjectedAdornmentCell, 64> Cells;
		CHECK(Detail::TDesignTestAccess::AdornmentCells(F.Canvas(), Cells) > 0 && F.Session().GetUndoCount() == History);
		F.Up(CanvasPoint(F, F.Root(), { 50, 45 }));
		const auto Panel = Access::Selected(*F.Shell);
		CHECK(!GetCapture() && F.Session().GetUndoCount() == History + 1 && Access::Armed(*F.Shell).empty());
		CHECK(dynamic_cast<TPanel*>(&F.Visual(Panel)) && F.Visual(Panel).GetParent() == &F.Visual(F.Root()));
		CHECK((Position(Panel) == TLogicalPoint{ 50, 45 }) && GetFocus() == Canvas);
		// The drop goes into the container under the pointer.
		ToolboxBeginDrag(F, "TButton");
		F.Move(CanvasPoint(F, Panel, { 18, 15 }));
		F.Up(CanvasPoint(F, Panel, { 18, 15 }));
		const auto Button = Access::Selected(*F.Shell);
		CHECK(F.Visual(Button).GetParent() == &F.Visual(Panel) && (Position(Button) == TLogicalPoint{ 18, 15 }));
		CHECK(F.Session().GetUndoCount() == History + 2);
		// Escape and a release outside the form cancel the drag.
		ToolboxBeginDrag(F, "TButton");
		F.Move(CanvasPoint(F, Panel, { 40, 40 }));
		const auto List = F.Control<TListView>("Toolbox").GetHandle();
		NativeSendMessage(List, WM_KEYDOWN, VK_ESCAPE, 0);
		NativeSendMessage(List, WM_KEYUP, VK_ESCAPE, 0);
		CHECK(!GetCapture() && Access::Armed(*F.Shell).empty() && F.Session().GetUndoCount() == History + 2);
		ToolboxBeginDrag(F, "TButton");
		F.Move({ -40, -40 });
		CHECK(GetCursor() == LoadCursorW(nullptr, IDC_NO));
		F.Up({ -40, -40 });
		CHECK(!GetCapture() && Access::Armed(*F.Shell).empty() && F.Session().GetUndoCount() == History + 2);
		// A nonvisual component dropped on the form goes to the tray.
		ToolboxBeginDrag(F, "TComponent");
		F.Move(CanvasPoint(F, Panel, { 40, 40 }));
		F.Up(CanvasPoint(F, Panel, { 40, 40 }));
		CHECK(Tray.GetItems().GetCount() == 1 && F.Session().GetUndoCount() == History + 3);
	}

	int MoveCapture(const std::filesystem::path& Output)
	{
		const auto Folder = std::filesystem::absolute(Output);
		std::filesystem::create_directories(Folder);
		TFixture F;
		const auto Id = F.Place();
		auto Seed = F.Session().BeginEdit("Capture neighbours");
		const auto Panel = Seed.Insert("TPanel", F.Root(), F.Root(), "Panel1", false,
			std::array{ TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 140, 30 }, 180, 110 } }) });
		Seed.Insert("TButton", F.Root(), Panel, "Inner", false,
			std::array{ TFormProperty("Geometry", TControlGeometry{ TChildGeometry{ { 20, 30 }, 90, 28 } }) });
		CHECK(F.Session().Commit(std::move(Seed)));
		F.Session().Select(std::array<std::string_view, 1>{ Id });
		Access::Refresh(*F.Shell);
		Access::Settle(*F.Shell);
		const auto Canvas = F.Canvas().GetHandle();
		const auto Host = GetParent(Canvas);
		std::ofstream Trace(Folder / L"trace.txt");
		const auto Narrow = [](std::wstring_view Text)
		{
			std::string Result;
			for (const auto Character : Text)
				Result.push_back(static_cast<char>(Character));
			return Result;
		};
		const auto Name = [&](HWND Window)
		{
			if (Window == Canvas)
				return std::string("Canvas");
			if (Window == F.Plane())
				return std::string("Plane");
			for (const auto& N : F.Snapshot().GetDocument().GetData().Nodes)
			{
				auto Ref = Access::Preview(*F.Shell).GetReference<TWinControl>(N.Id);
				if (Ref && Ref.Get()->HandleAllocated() && Ref.Get()->GetHandle() == Window)
					return N.Name;
			}
			wchar_t Class[64]{};
			GetClassNameW(Window, Class, 64);
			return Narrow(Class);
		};
		const auto InCanvas = [&](RECT R)
		{
			MapWindowPoints(nullptr, Canvas, reinterpret_cast<POINT*>(&R), 2);
			return R;
		};
		const auto Write = [&](const char* Label, RECT R)
		{
			Trace << "  " << Label << " " << R.left << "," << R.top << " " << R.right - R.left << "x" << R.bottom - R.top << "\n";
		};
		const auto Step = [&](const wchar_t* Label, POINT Pointer)
		{
			Trace << "STEP " << Narrow(Label) << " pointer " << Pointer.x << "," << Pointer.y << "\n";
			std::vector<HWND> Windows{ Host };
			EnumChildWindows(
				Host,
				[](HWND W, LPARAM L)
				{
					reinterpret_cast<std::vector<HWND>*>(L)->push_back(W);
					return TRUE;
				},
				reinterpret_cast<LPARAM>(&Windows));
			for (const auto Window : Windows)
			{
				RECT Update{};
				if (IsWindowVisible(Window) && GetUpdateRect(Window, &Update, FALSE))
				{
					MapWindowPoints(Window, Canvas, reinterpret_cast<POINT*>(&Update), 2);
					Write(("invalid " + Name(Window)).c_str(), Update);
				}
			}
			std::map<HWND, std::pair<int, int>> Counts;
			TracedPaints = &Counts;
			const auto Hook = SetWindowsHookExW(WH_CALLWNDPROC, TracePaints, nullptr, GetCurrentThreadId());
			RedrawWindow(F.Shell->GetHandle(), nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN);
			UnhookWindowsHookEx(Hook);
			TracedPaints = nullptr;
			for (const auto& [Window, Count] : Counts)
				Trace << "  painted " << Name(Window) << " paint=" << Count.first << " erase=" << Count.second << "\n";
			std::array<Detail::TProjectedAdornmentCell, 64> Cells;
			const auto Count = Detail::TDesignTestAccess::AdornmentCells(F.Canvas(), Cells);
			RECT Box{ INT_MAX, INT_MAX, INT_MIN, INT_MIN };
			for (std::size_t I = 0; I < Count; ++I)
			{
				const auto& B = Cells[I].Bounds;
				Box = { std::min<LONG>(Box.left, B.Left), std::min<LONG>(Box.top, B.Top), std::max<LONG>(Box.right, B.Left + B.Width),
					std::max<LONG>(Box.bottom, B.Top + B.Height) };
			}
			if (Count)
				Write("feedback", Box);
			RECT Control{};
			GetWindowRect(F.Visual(Id).GetHandle(), &Control);
			Write("control", InCanvas(Control));
			CaptureWindowScene(*F.Shell, F.Shell->GetHandle(), Folder / (std::wstring(Label) + L".bmp"));
		};
		const auto P = F.Body();
		Step(L"move-0-start", P);
		F.Down(P);
		const std::array<std::pair<int, int>, 5> Moves{ { { 2, 1 }, { 6, 3 }, { 27, 15 }, { 64, 38 }, { 120, 40 } } };
		for (std::size_t I = 0; I < Moves.size(); ++I)
		{
			const auto Point = Offset(F, P, Moves[I].first, Moves[I].second);
			F.Move(Point);
			Step((L"move-" + std::to_wstring(I + 1)).c_str(), Point);
		}
		const auto End = Offset(F, P, 120, 40);
		F.Up(End);
		Access::Settle(*F.Shell);
		Step(L"move-6-released", End);
		// The release over the panel moved the button into it.
		CHECK(F.Visual(Id).GetParent() == &F.Visual(Panel));
		const auto Grip = F.Grip(TGrip::SE);
		F.Down(Grip, true);
		const std::array<std::pair<int, int>, 3> Sizes{ { { 9, 5 }, { 30, 18 }, { 55, 31 } } };
		for (std::size_t I = 0; I < Sizes.size(); ++I)
		{
			const auto Point = Offset(F, Grip, Sizes[I].first, Sizes[I].second);
			F.Move(Point);
			Step((L"resize-" + std::to_wstring(I + 1)).c_str(), Point);
		}
		const auto Last = Offset(F, Grip, 55, 31);
		F.Up(Last);
		Access::Settle(*F.Shell);
		Step(L"resize-4-released", Last);
		// A toolbox drag shows the target container and the default-size outline.
		ToolboxBeginDrag(F, "TCheckBox");
		const std::array<std::pair<std::string, TLogicalPoint>, 2> Drops{ { { F.Root(), { 30, 150 } }, { Panel, { 24, 70 } } } };
		for (std::size_t I = 0; I < Drops.size(); ++I)
		{
			const auto Point = CanvasPoint(F, Drops[I].first, Drops[I].second);
			F.Move(Point);
			Step((L"drop-" + std::to_wstring(I + 1)).c_str(), Point);
		}
		const auto Drop = CanvasPoint(F, Panel, { 24, 70 });
		F.Up(Drop);
		Access::Settle(*F.Shell);
		Step(L"drop-3-released", Drop);
		CHECK(F.Visual(Access::Selected(*F.Shell)).GetParent() == &F.Visual(Panel));
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

	int Entry(int Argc, char** Argv)
	{
		if (Argc != 2)
		{
			return 2;
		}
		const std::string_view Name = Argv[1];
		if (Name == "arithmetic")
		{
			Run("arithmetic", Arithmetic);
		}
		else if (Name == "move")
		{
			Run("move", Move);
		}
		else if (Name == "cancel")
		{
			Run("cancel", Cancel);
		}
		else if (Name == "resize")
		{
			Run("resize", Resize);
			Run("layout interaction", LayoutInteractions);
		}
		else if (Name == "reentrant")
		{
			Run("reentrant", Reentrant);
		}
		else if (Name == "geometry")
		{
			Run("geometry", Geometry);
		}
		else if (Name == "completion")
		{
			Run("completion", Completion);
		}
		else if (Name == "failure")
		{
			Run("failure", Failure);
		}
		else if (Name == "commands")
		{
			Run("commands", CommandAttempts);
		}
		else if (Name == "toolbox-drop")
		{
			Run("toolbox drop", ToolboxDrop);
		}
		else
		{
			return 2;
		}
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::Gestures
