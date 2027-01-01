#pragma once
#include <windows.h>
#include <stdexcept>
#include <string_view>

class TVerificationHostPolicy
{
	inline static DWORD Failure_ = 0;
	inline static unsigned Applied_ = 0;
	HHOOK Hook_;

	static LRESULT CALLBACK Creating(int Code, WPARAM W, LPARAM L)
	{
		if (Code == HCBT_CREATEWND)
		{
			auto& C = *reinterpret_cast<CBT_CREATEWNDW*>(L)->lpcs;
			wchar_t Class[128]{};
			GetClassNameW(reinterpret_cast<HWND>(W), Class, 128);
			if (!(C.style & WS_CHILD) && std::wstring_view(Class) == L"Dcl.Native.Window")
			{
				C.dwExStyle |= WS_EX_NOACTIVATE;
				SetLastError(0);
				if (!SetWindowLongPtrW(
						reinterpret_cast<HWND>(W), GWL_EXSTYLE, GetWindowLongPtrW(reinterpret_cast<HWND>(W), GWL_EXSTYLE) | WS_EX_NOACTIVATE) &&
					GetLastError())
				{
					Failure_ = GetLastError();
					return 1;
				}
				++Applied_;
			}
		}
		return CallNextHookEx(nullptr, Code, W, L);
	}

public:
	TVerificationHostPolicy()
		: Hook_(SetWindowsHookExW(WH_CBT, Creating, nullptr, GetCurrentThreadId()))
	{
		Failure_ = 0;
		Applied_ = 0;
		if (!Hook_)
			throw std::runtime_error("Verification host creation policy unavailable");
	}

	~TVerificationHostPolicy()
	{
		UnhookWindowsHookEx(Hook_);
	}

	void Check(HWND Root) const
	{
		if (Failure_ || Applied_ != 1 || !(GetWindowLongPtrW(Root, GWL_EXSTYLE) & WS_EX_NOACTIVATE))
			throw std::runtime_error("Verification host creation policy differs");
	}
};

class TVerificationPaintTarget
{
public:
	explicit TVerificationPaintTarget(HWND Parent)
		: Dc_(CreateCompatibleDC(nullptr))
	{
		if (!Dc_)
			throw std::runtime_error("Verification memory DC unavailable");
		try
		{
			RECT Client{};
			if (!GetClientRect(Parent, &Client))
				throw std::runtime_error("Verification client bounds unavailable");
			BITMAPINFO Info{};
			Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			Info.bmiHeader.biWidth = Client.right;
			Info.bmiHeader.biHeight = -Client.bottom;
			Info.bmiHeader.biPlanes = 1;
			Info.bmiHeader.biBitCount = 32;
			void* Pixels = nullptr;
			Bitmap_ = CreateDIBSection(Dc_, &Info, DIB_RGB_COLORS, &Pixels, nullptr, 0);
			if (!Bitmap_)
				throw std::runtime_error("Verification bitmap unavailable");
			Previous_ = SelectObject(Dc_, Bitmap_);
			if (!Previous_ || Previous_ == HGDI_ERROR)
				throw std::runtime_error("Verification bitmap selection failed");
		}
		catch (...)
		{
			Release();
			throw;
		}
	}

	~TVerificationPaintTarget() noexcept
	{
		Release();
	}

	TVerificationPaintTarget(const TVerificationPaintTarget&) = delete;

	HDC Get() const noexcept
	{
		return Dc_;
	}

private:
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

	HDC Dc_ = nullptr;
	HBITMAP Bitmap_ = nullptr;
	HGDIOBJ Previous_ = nullptr;
};
