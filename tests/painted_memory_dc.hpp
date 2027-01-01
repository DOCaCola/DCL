#pragma once
#include <windows.h>
#include <stdexcept>
#include <system_error>

namespace DclTests
{
	// Every pixel belongs to an owned DIB; no desktop or application pixels are read.
	class TPaintedMemoryDc
	{
	public:
		TPaintedMemoryDc(int Width, int Height)
			: Width_(Width)
			, Height_(Height)
			, Dc_(CreateCompatibleDC(nullptr))
		{
			if (!Dc_)
				Fail("Create test paint DC");
			try
			{
				BITMAPINFO Info{};
				Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
				Info.bmiHeader.biWidth = Width;
				Info.bmiHeader.biHeight = -Height;
				Info.bmiHeader.biPlanes = 1;
				Info.bmiHeader.biBitCount = 32;

				Bitmap_ = CreateDIBSection(Dc_, &Info, DIB_RGB_COLORS, &Pixels_, nullptr, 0);
				if (!Bitmap_)
					Fail("Create test paint bitmap");
				Previous_ = SelectObject(Dc_, Bitmap_);
				if (!Previous_ || Previous_ == HGDI_ERROR)
					Fail("Select test paint bitmap");
			}
			catch (...)
			{
				Release();
				throw;
			}
		}

		~TPaintedMemoryDc() noexcept
		{
			Release();
		}

		TPaintedMemoryDc(const TPaintedMemoryDc&) = delete;

		HDC Get() const noexcept
		{
			return Dc_;
		}

		void Fill(COLORREF Color)
		{
			const auto Brush = CreateSolidBrush(Color);
			if (!Brush)
				Fail("Create test fill brush");
			const RECT R{ 0, 0, Width_, Height_ };
			const auto Done = FillRect(Dc_, &R, Brush);
			if (!DeleteObject(Brush))
				std::terminate();
			if (!Done)
				Fail("Fill test bitmap");
		}

		COLORREF Pixel(int X, int Y) const
		{
			const auto Value = GetPixel(Dc_, X, Y);
			if (Value == CLR_INVALID)
				Fail("Read test bitmap pixel");
			return Value;
		}

		bool Equals(const TPaintedMemoryDc& Other) const
		{
			if (Width_ != Other.Width_ || Height_ != Other.Height_)
				return false;
			if (!GdiFlush())
				Fail("Complete test bitmap writes");
			const auto* A = static_cast<const DWORD*>(Pixels_);
			const auto* B = static_cast<const DWORD*>(Other.Pixels_);
			const auto Count = static_cast<std::size_t>(Width_) * Height_;
			for (std::size_t I = 0; I < Count; ++I)
				if ((A[I] & 0xffffff) != (B[I] & 0xffffff))
					return false;
			return true;
		}

	private:
		[[noreturn]] static void Fail(const char* What)
		{
			throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), What);
		}

		void Release() noexcept
		{
			if (Previous_ && Previous_ != HGDI_ERROR)
				if (!SelectObject(Dc_, Previous_))
					std::terminate();
			if (Bitmap_ && !DeleteObject(Bitmap_))
				std::terminate();
			if (Dc_ && !DeleteDC(Dc_))
				std::terminate();
		}

		int Width_, Height_;
		HDC Dc_ = nullptr;
		HBITMAP Bitmap_ = nullptr;
		void* Pixels_ = nullptr;
		HGDIOBJ Previous_ = nullptr;
	};
}
