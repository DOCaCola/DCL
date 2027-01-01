#pragma once
#include <windows.h>
#include <algorithm>
#include <memory>
#include <system_error>
#include <utility>

namespace Dcl::Detail
{
	// One identity per native view; retirement never revives an earlier paint DC.
	struct TNativePaintLifetime
	{
		bool Current = true;
	};

	using TNativePaintLease = std::shared_ptr<const TNativePaintLifetime>;

	class TNativePaintScope final
	{
	public:
		explicit TNativePaintScope(HWND Window, TNativePaintLease Lifetime = {})
			: Window_(Window)
			, Lifetime_(std::move(Lifetime))
			, Dc_(BeginPaint(Window, &Paint_))
		{
			if (!Dc_ && (!Lifetime_ || Lifetime_->Current))
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "BeginPaint");
		}

		~TNativePaintScope() noexcept
		{
			if ((!Lifetime_ || Lifetime_->Current) && !EndPaint(Window_, &Paint_))
				std::terminate();
		}

		HDC GetDc() const noexcept
		{
			return Dc_;
		}

		const RECT& GetClip() const noexcept
		{
			return Paint_.rcPaint;
		}

		TNativePaintScope(const TNativePaintScope&) = delete;
		TNativePaintScope& operator=(const TNativePaintScope&) = delete;

	private:
		const HWND Window_;
		const TNativePaintLease Lifetime_;
		PAINTSTRUCT Paint_{};
		const HDC Dc_;
	};

	class TCustomPaintBitmap final
	{
	public:
#ifdef DCL_RUNTIME_INSTRUMENTED
		inline static thread_local std::size_t CreatedDibs = 0;
#endif
		template<class Purpose = void>
		static std::shared_ptr<TCustomPaintBitmap> Acquire(HDC Target, int Width, int Height)
		{
			// Thread teardown releases only GDI handles. No session or window must still exist.
			static thread_local std::shared_ptr<TCustomPaintBitmap> Buffer;
			// Each purpose retains at most 2 MiB of 32-bit pixels on this thread.
			constexpr long long MaxPixels = 512 * 1024;
			if (static_cast<long long>(Width) * Height > MaxPixels || Buffer.use_count() > 1)
				return std::make_shared<TCustomPaintBitmap>(Target, Width, Height);
			// A wide paint followed by a tall one must also stay within the bound.
			if (!Buffer || static_cast<long long>(std::max(Width, Buffer->Width_)) * std::max(Height, Buffer->Height_) > MaxPixels)
				Buffer = std::make_shared<TCustomPaintBitmap>(Target, Width, Height);
			else
				Buffer->EnsureSize(Width, Height);
			return Buffer;
		}

		TCustomPaintBitmap(HDC Target, int Width, int Height)
			: Dc_(CreateCompatibleDC(Target))
		{
			if (!Dc_)
				Fail("Create custom paint DC");
			try
			{
				EnsureSize(Width, Height);
			}
			catch (...)
			{
				DeleteDC(Dc_);
				throw;
			}
		}

		~TCustomPaintBitmap()
		{
			DeleteDC(Dc_);
			DeleteObject(Bitmap_);
			if (Region_)
				DeleteObject(Region_);
		}

		TCustomPaintBitmap(const TCustomPaintBitmap&) = delete;

		void SetClip(HDC Target, const RECT& Area)
		{
			if (!SetViewportOrgEx(Dc_, -Area.left, -Area.top, nullptr))
				Fail("Set custom paint origin");
			RECT Bounds{};
			const auto Kind = GetClipBox(Target, &Bounds);
			if (Kind == ERROR)
				Fail("Read custom paint bounds");
			if (Kind == COMPLEXREGION)
			{
				if (!Region_)
					Region_ = CreateRectRgn(0, 0, 0, 0);
				POINT Origin{};
				if (!Region_ || GetRandomRgn(Target, Region_, SYSRGN) != 1 || !GetDCOrgEx(Target, &Origin) ||
					OffsetRgn(Region_, -Origin.x - Area.left, -Origin.y - Area.top) == ERROR || SelectClipRgn(Dc_, Region_) == ERROR)
					Fail("Copy custom paint update region");
			}
			else if (IntersectClipRect(Dc_, Bounds.left, Bounds.top, Bounds.right, Bounds.bottom) == ERROR)
				Fail("Clip custom paint bitmap");
		}

		HDC GetDc() const noexcept
		{
			return Dc_;
		}

		DWORD* Pixels() const noexcept
		{
			return Pixels_;
		}

		int Stride() const noexcept
		{
			return Width_;
		}

	private:
		[[noreturn]] static void Fail(const char* Operation)
		{
			throw std::system_error(GetLastError(), std::system_category(), Operation);
		}

		void EnsureSize(int Width, int Height)
		{
			if (Width <= Width_ && Height <= Height_)
				return;
			Width = std::max(Width, Width_);
			Height = std::max(Height, Height_);
			BITMAPINFO Info{};
			Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			Info.bmiHeader.biWidth = Width;
			Info.bmiHeader.biHeight = -Height;
			Info.bmiHeader.biPlanes = 1;
			Info.bmiHeader.biBitCount = 32;
			void* Pixels = nullptr;
			const auto Next = CreateDIBSection(Dc_, &Info, DIB_RGB_COLORS, &Pixels, nullptr, 0);
			if (!Next)
				Fail("Create custom paint bitmap");
#ifdef DCL_RUNTIME_INSTRUMENTED
			++CreatedDibs;
#endif
			if (!SelectObject(Dc_, Next))
			{
				const auto Error = GetLastError();
				DeleteObject(Next);
				throw std::system_error(Error, std::system_category(), "Select custom paint bitmap");
			}
			if (Bitmap_)
				DeleteObject(Bitmap_);
			Bitmap_ = Next;
			Pixels_ = static_cast<DWORD*>(Pixels);
			Width_ = Width;
			Height_ = Height;
		}

		HDC Dc_;
		HBITMAP Bitmap_ = nullptr;
		DWORD* Pixels_ = nullptr;
		HRGN Region_ = nullptr;
		int Width_ = 0, Height_ = 0;
	};

	class TNativeDcState final
	{
	public:
		explicit TNativeDcState(HDC Dc, TNativePaintLease Paint = {})
			: Dc_(Dc)
			, Paint_(std::move(Paint))
			, Saved_(SaveDC(Dc))
		{
			if (!Saved_)
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "SaveDC");
		}

		~TNativeDcState() noexcept
		{
			if ((!Paint_ || Paint_->Current) && !RestoreDC(Dc_, Saved_))
				std::terminate();
		}

		TNativeDcState(const TNativeDcState&) = delete;
		TNativeDcState& operator=(const TNativeDcState&) = delete;

	private:
		const HDC Dc_;
		const TNativePaintLease Paint_;
		const int Saved_;
	};
}
