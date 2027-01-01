#pragma once
#include <dcl/windows_bars.hpp>
#include "test_support.hpp"

namespace DclTests
{
	class TStatusPublicationObserver
	{
	public:
		explicit TStatusPublicationObserver(Dcl::TStatusBar& Bar)
			: Bar_(Bar)
			, Window_(Bar.GetHandle())
		{
			CHECK(SetWindowSubclass(Window_, Procedure, reinterpret_cast<UINT_PTR>(this), reinterpret_cast<DWORD_PTR>(this)));
		}

		~TStatusPublicationObserver()
		{
			if (Window_)
				CHECK(RemoveWindowSubclass(Window_, Procedure, reinterpret_cast<UINT_PTR>(this)));
		}

		unsigned Errors = 0;

	private:
		Dcl::TStatusBar& Bar_;
		HWND Window_;

		static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& Self = *reinterpret_cast<TStatusPublicationObserver*>(Data);
			const auto Result = DefSubclassProc(Window, Message, W, L);
			if (Message == SB_SETTEXTW && LOWORD(W) == 3 && Self.Bar_.GetPanel(3).Kind == Dcl::TStatusBarPanelKind::Error)
			{
				++Self.Errors;
				CHECK(SendMessageW(Window, SB_GETICON, 3, 0) != 0);
			}
			if (Message == WM_NCDESTROY)
			{
				RemoveWindowSubclass(Window, Procedure, Id);
				Self.Window_ = nullptr;
			}
			return Result;
		}
	};
}
