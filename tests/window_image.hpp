#pragma once
#include "native_callback.hpp"
#include <windows.h>
#include <span>
#include <array>
#include <memory>
#include <optional>
#include "window_image_diagnostics.hpp"

namespace DclTests
{
	inline void WindowImageRequire(bool Value, const char* Message)
	{
		ImageRequire(Value, Message);
	}

	inline void PaintPendingScene(HWND Window)
	{
		TNativeActorBoundary Actor("pending paint barrier");
		ImageRequire(RedrawWindow(Window, nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN) != FALSE, "Pending-only window paint barrier");
	}

	inline void RenderOwnedWindow(HWND Window, TImageBitmap& Image, UINT Flags)
	{
		const RECT R{ 0, 0, Image.Width, Image.Height };
		ImageRequire(FillRect(Image.Dc, &R, GetSysColorBrush(COLOR_APPWORKSPACE)) != FALSE, "Memory image background");
		ImageRequire(PrintWindow(Window, Image.Dc, Flags) != FALSE, "Owned HWND PrintWindow memory render");
		ImageRequire(GdiFlush() != FALSE, "Memory image synchronization");
	}

	class TWindowImage
	{
		struct TSubject
		{
			HWND Window;
			RECT Bounds;
			std::unique_ptr<TImageBitmap> Dc;
		};

		HWND Root_;
		RECT Bounds_{};
		std::unique_ptr<TImageBitmap> Primary_;
		mutable std::unique_ptr<TImageBitmap> FullContentDiagnostic_;
		std::unique_ptr<TImageState> Before_, Captured_;
		mutable std::vector<TSubject> Subjects_;
		mutable bool Reported_ = false;

		void CaptureDiagnostics() const
		{
			if (FullContentDiagnostic_)
				return;
			FullContentDiagnostic_ = std::make_unique<TImageBitmap>(Primary_->Width, Primary_->Height);
			RenderOwnedWindow(Root_, *FullContentDiagnostic_, PW_RENDERFULLCONTENT);
			for (auto& S : Subjects_)
			{
				S.Dc = std::make_unique<TImageBitmap>(S.Bounds.right - S.Bounds.left, S.Bounds.bottom - S.Bounds.top);
				RenderOwnedWindow(S.Window, *S.Dc, 0);
			}
		}

	public:
		explicit TWindowImage(HWND Root, std::span<const HWND> Subjects = {})
			: Root_(Root)
		{
			if (!IsWindowVisible(Root))
				throw std::runtime_error("Window image requires a visible HWND: " + std::to_string(reinterpret_cast<std::uintptr_t>(Root)));
			ImageRequire(GetWindowRect(Root, &Bounds_) != FALSE, "Window image bounds");
			const int W = Bounds_.right - Bounds_.left, H = Bounds_.bottom - Bounds_.top;
			Primary_ = std::make_unique<TImageBitmap>(W, H);
			Before_ = std::make_unique<TImageState>(Root);
			PaintPendingScene(Root);
			RenderOwnedWindow(Root, *Primary_, 0);
			Captured_ = std::make_unique<TImageState>(Root);
			for (auto Window : Subjects)
			{
				if (!Window || Window == Root)
					continue;
				RECT R{};
				ImageRequire(GetWindowRect(Window, &R) != FALSE, "Diagnostic subject bounds");
				Subjects_.push_back({ Window, R, {} });
			}
		}

		TWindowImage(HWND Root, HWND Subject)
			: TWindowImage(Root, std::array<HWND, 1>{ Subject })
		{
		}

		TWindowImage(const TWindowImage&) = delete;
		TWindowImage& operator=(const TWindowImage&) = delete;

		HDC GetDc() const noexcept
		{
			return Primary_->Dc;
		}

		HDC GetFullContentDiagnosticDc() const
		{
			CaptureDiagnostics();
			return FullContentDiagnostic_->Dc;
		}

		HDC GetSubjectPrintedDc(HWND Window) const
		{
			CaptureDiagnostics();
			for (const auto& S : Subjects_)
				if (S.Window == Window)
					return S.Dc->Dc;
			throw std::logic_error("Window image subject was not captured.");
		}

		RECT GetSubjectBounds(HWND Window) const
		{
			for (const auto& S : Subjects_)
				if (S.Window == Window)
					return S.Bounds;
			throw std::logic_error("Window image subject was not captured.");
		}

		RECT GetBounds() const noexcept
		{
			return Bounds_;
		}

		COLORREF PixelAtScreen(POINT P) const
		{
			return Primary_->Pixel(P.x - Bounds_.left, P.y - Bounds_.top);
		}

		COLORREF CheckedPixel(POINT Point, HWND Subject, COLORREF Expected, const char* Context, bool Equal = true) const
		{
			const auto Actual = PixelAtScreen(Point);
			if ((Actual == Expected) != Equal)
			{
				Report(Subject, Context, Point);
				throw std::runtime_error(std::string(Context) + " pixel mismatch");
			}
			return Actual;
		}

		void Report(HWND Subject, const char* Context, std::optional<POINT> Point = {}) const
		{
			CaptureDiagnostics();
			std::printf("WINDOW_IMAGE_MISMATCH context=%s root=%p subject=%p bounds=%ld,%ld,%ld,%ld primary_flags=0 diagnostic_flags=2\n", Context,
				Root_, Subject, Bounds_.left, Bounds_.top, Bounds_.right, Bounds_.bottom);
			if (!Reported_)
			{
				const auto Folder = std::filesystem::absolute(std::filesystem::path(DCL_TEST_WORK_ROOT) / L"window-images");
				std::filesystem::create_directories(Folder);
				const auto Stem = std::to_string(GetCurrentProcessId()) + "-" + std::to_string(Before_->Tick) + "-" +
					std::to_string(reinterpret_cast<std::uintptr_t>(Root_));
				Primary_->Save(Folder / (Stem + "-print0.bmp"));
				FullContentDiagnostic_->Save(Folder / (Stem + "-pw2.bmp"));
				for (const auto& S : Subjects_)
					S.Dc->Save(Folder / (Stem + "-child-" + std::to_string(reinterpret_cast<std::uintptr_t>(S.Window)) + ".bmp"));
				Reported_ = true;
			}
			Before_->Print(Subject, Root_, "before_pending_paint");
			Captured_->Print(Subject, Root_, "captured");
			if (Point)
			{
				std::printf("WINDOW_DIAGNOSTIC_PIXEL point=%ld,%ld primary_print0=%06lx diagnostic_pw2=%06lx \n", Point->x, Point->y,
					PixelAtScreen(*Point), FullContentDiagnostic_->Pixel(Point->x - Bounds_.left, Point->y - Bounds_.top));
				for (const auto& S : Subjects_)
					if (S.Window == Subject && Point->x >= S.Bounds.left && Point->x < S.Bounds.right && Point->y >= S.Bounds.top &&
						Point->y < S.Bounds.bottom)
						std::printf("WINDOW_DIAGNOSTIC_CHILD_PIXEL hwnd=%p pixel=%06lx\n", S.Window,
							S.Dc->Pixel(Point->x - S.Bounds.left, Point->y - S.Bounds.top));
			}
		}
	};
}
