#pragma once
#include <windows.h>
#include <cstdint>
#include <vector>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <stdexcept>
#include "window_paint_trace.hpp"

namespace DclTests
{
	inline void ImageRequire(bool Value, const char* Message)
	{
		if (!Value)
			throw std::runtime_error(Message);
	}

	class TImageBitmap
	{
		HGDIOBJ Previous_ = nullptr;

	public:
		HDC Dc = nullptr;
		HBITMAP Bitmap = nullptr;
		std::uint32_t* Pixels = nullptr;
		int Width, Height;

		TImageBitmap(int W, int H)
			: Width(W)
			, Height(H)
		{
			try
			{
				Dc = CreateCompatibleDC(nullptr);
				ImageRequire(Dc != nullptr, "Window image DC");
				BITMAPINFO Info{};
				Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
				Info.bmiHeader.biWidth = W;
				Info.bmiHeader.biHeight = -H;
				Info.bmiHeader.biPlanes = 1;
				Info.bmiHeader.biBitCount = 32;
				void* Bits = nullptr;
				Bitmap = CreateDIBSection(Dc, &Info, DIB_RGB_COLORS, &Bits, nullptr, 0);
				ImageRequire(Bitmap != nullptr, "Window image DIB");
				Pixels = static_cast<std::uint32_t*>(Bits);
				Previous_ = SelectObject(Dc, Bitmap);
				ImageRequire(Previous_ && Previous_ != HGDI_ERROR, "Window image select");
			}
			catch (...)
			{
				Clear();
				throw;
			}
		}

		~TImageBitmap()
		{
			Clear();
		}

		TImageBitmap(const TImageBitmap&) = delete;
		TImageBitmap& operator=(const TImageBitmap&) = delete;

		COLORREF Pixel(int X, int Y) const
		{
			ImageRequire(X >= 0 && Y >= 0 && X < Width && Y < Height, "Window image point outside bounds");
			const auto V = Pixels[static_cast<std::size_t>(Y) * Width + X];
			return RGB((V >> 16) & 255, (V >> 8) & 255, V & 255);
		}

		void Save(const std::filesystem::path& Path) const
		{
			BITMAPFILEHEADER File{};
			File.bfType = 0x4d42;
			File.bfOffBits = sizeof(File) + sizeof(BITMAPINFOHEADER);
			const auto Bytes = static_cast<DWORD>(Width * Height * sizeof(std::uint32_t));
			File.bfSize = File.bfOffBits + Bytes;
			BITMAPINFOHEADER Info{};
			Info.biSize = sizeof(Info);
			Info.biWidth = Width;
			Info.biHeight = -Height;
			Info.biPlanes = 1;
			Info.biBitCount = 32;
			Info.biSizeImage = Bytes;
			std::ofstream Out(Path, std::ios::binary);
			Out.write(reinterpret_cast<const char*>(&File), sizeof(File));
			Out.write(reinterpret_cast<const char*>(&Info), sizeof(Info));
			Out.write(reinterpret_cast<const char*>(Pixels), Bytes);
			Out.close();
			ImageRequire(Out.good(), "Window diagnostic bitmap write");
			std::printf("WINDOW_DIAGNOSTIC_BITMAP path=[%ls]\n", Path.c_str());
		}

	private:
		void Clear() noexcept
		{
			if (Previous_)
				SelectObject(Dc, Previous_);
			if (Bitmap)
				DeleteObject(Bitmap);
			if (Dc)
				DeleteDC(Dc);
		}
	};

	struct TImageWindowState
	{
		HWND Window = nullptr, Parent = nullptr, Above = nullptr, Below = nullptr;
		RECT Screen{}, InParent{}, Update{};
		LONG_PTR Style = 0, ExStyle = 0;
		BOOL Visible = FALSE, HasUpdate = FALSE;
		int Region = ERROR;
		wchar_t Class[64]{};
		TWindowPaintScope::TRecord Paint;
	};

	class TImageState
	{
	public:
		std::vector<TImageWindowState> Windows;
		DWORD Tick = GetTickCount();
		bool Layout = false, Restore = false;

		explicit TImageState(HWND Root)
		{
			Add(Root);
			EnumChildWindows(
				Root,
				[](HWND W, LPARAM L) -> BOOL
				{
					reinterpret_cast<TImageState*>(L)->Add(W);
					return TRUE;
				},
				reinterpret_cast<LPARAM>(this));
			MSG M{};
			constexpr UINT LayoutMessage = WM_APP + 0x4D2, RestoreMessage = WM_APP + 0x4D7;
			Layout = PeekMessageW(&M, Root, LayoutMessage, LayoutMessage, PM_NOREMOVE | PM_QS_POSTMESSAGE) != FALSE;
			Restore = PeekMessageW(&M, Root, RestoreMessage, RestoreMessage, PM_NOREMOVE | PM_QS_POSTMESSAGE) != FALSE;
		}

		void Print(HWND Subject, HWND Root, const char* Phase) const
		{
			std::printf("WINDOW_DIAGNOSTIC_STATE phase=%s tick=%lu layout_queued=%d restore_queued=%d\n", Phase, Tick, Layout, Restore);
			for (auto W = Subject; W;)
			{
				HWND Parent = nullptr;
				for (const auto& S : Windows)
					if (S.Window == W)
					{
						Parent = S.Parent;
						std::printf(
							"WINDOW_DIAGNOSTIC_CHAIN phase=%s hwnd=%p class=[%ls] parent=%p above=%p below=%p visible=%d screen=%ld,%ld,%ld,%ld parent_rect=%ld,%ld,%ld,%ld style=%llx exstyle=%llx clip_children=%d clip_siblings=%d update=%d region=%d update_rect=%ld,%ld,%ld,%ld paint=%u erase=%u last_paint=%u last_erase=%u\n",
							Phase, W, S.Class, S.Parent, S.Above, S.Below, S.Visible, S.Screen.left, S.Screen.top, S.Screen.right, S.Screen.bottom,
							S.InParent.left, S.InParent.top, S.InParent.right, S.InParent.bottom, static_cast<unsigned long long>(S.Style),
							static_cast<unsigned long long>(S.ExStyle), (S.Style & WS_CLIPCHILDREN) != 0, (S.Style & WS_CLIPSIBLINGS) != 0,
							S.HasUpdate, S.Region, S.Update.left, S.Update.top, S.Update.right, S.Update.bottom, S.Paint.Paint, S.Paint.Erase,
							S.Paint.LastPaint, S.Paint.LastErase);
					}
				if (W == Root)
					break;
				W = Parent;
			}
		}

	private:
		void Add(HWND W)
		{
			TImageWindowState S;
			S.Window = W;
			S.Parent = GetParent(W);
			S.Above = GetWindow(W, GW_HWNDPREV);
			S.Below = GetWindow(W, GW_HWNDNEXT);
			ImageRequire(GetWindowRect(W, &S.Screen) != FALSE, "Diagnostic window bounds");
			S.InParent = S.Screen;
			MapWindowPoints(nullptr, S.Parent, reinterpret_cast<POINT*>(&S.InParent), 2);
			S.Style = GetWindowLongPtrW(W, GWL_STYLE);
			S.ExStyle = GetWindowLongPtrW(W, GWL_EXSTYLE);
			S.Visible = IsWindowVisible(W);
			GetClassNameW(W, S.Class, 64);
			S.HasUpdate = GetUpdateRect(W, &S.Update, FALSE);
			const auto Region = CreateRectRgn(0, 0, 0, 0);
			ImageRequire(Region != nullptr, "Diagnostic update region");
			S.Region = GetUpdateRgn(W, Region, FALSE);
			DeleteObject(Region);
			ImageRequire(S.Region != ERROR, "Diagnostic update region state");
			S.Paint = TWindowPaintScope::Read(W);
			Windows.push_back(S);
		}
	};
}
