#pragma once
#include "native_callback.hpp"
#include <array>
#include <commctrl.h>

namespace DclTests
{
	class TToolbarHotReceipt
	{
		struct TSource
		{
			HWND Window = nullptr;
			UINT Message = 0;
			bool Retrieved = false;
			const char* Actor = "none";
		};

		struct THot
		{
			HWND Window = nullptr;
			int Old = 0, Next = 0;
			DWORD Flags = 0;
			TSource Source;
		};

		inline static thread_local std::array<THot, 64> Records{};
		inline static thread_local unsigned Count = 0;
		inline static thread_local TToolbarHotReceipt* Current = nullptr;
		std::array<TSource, 16> Sources{};
		unsigned Depth = 0;
		bool Overflow = false;
		MSG Retrieved{};
		HHOOK Get = nullptr, Call = nullptr, Return = nullptr;

		static bool IsSource(UINT Message)
		{
			return Message == WM_MOUSEMOVE || Message == TB_SETHOTITEM;
		}

		static LRESULT CALLBACK Getting(int Code, WPARAM W, LPARAM L)
		{
			if (Code >= 0 && W == PM_REMOVE)
				Current->Retrieved = *reinterpret_cast<MSG*>(L);
			return CallNextHookEx(nullptr, Code, W, L);
		}

		static LRESULT CALLBACK Calling(int Code, WPARAM W, LPARAM L)
		{
			if (Code >= 0)
			{
				auto& S = *Current;
				const auto& M = *reinterpret_cast<CWPSTRUCT*>(L);
				if (IsSource(M.message))
				{
					if (S.Depth < S.Sources.size())
						S.Sources[S.Depth] = { M.hwnd, M.message,
							S.Retrieved.hwnd == M.hwnd && S.Retrieved.message == M.message && S.Retrieved.wParam == M.wParam &&
								S.Retrieved.lParam == M.lParam,
							TNativeActorBoundary::CurrentActor() };
					else
						S.Overflow = true;
					++S.Depth;
				}
				if (M.message == WM_NOTIFY)
				{
					const auto* Header = reinterpret_cast<const NMHDR*>(M.lParam);
					if (Header && Header->code == TBN_HOTITEMCHANGE)
					{
						const auto& Hot = *reinterpret_cast<const NMTBHOTITEM*>(Header);
						const auto Source = S.Depth && S.Depth <= S.Sources.size() ? S.Sources[S.Depth - 1] : TSource{};
						Records[Count++ % Records.size()] = { Header->hwndFrom, Hot.idOld, Hot.idNew, Hot.dwFlags, Source };
					}
				}
			}
			return CallNextHookEx(nullptr, Code, W, L);
		}

		static LRESULT CALLBACK Returning(int Code, WPARAM W, LPARAM L)
		{
			if (Code >= 0 && IsSource(reinterpret_cast<CWPRETSTRUCT*>(L)->message))
			{
				if (Current->Depth)
					--Current->Depth;
				else
					Current->Overflow = true;
			}
			return CallNextHookEx(nullptr, Code, W, L);
		}

	public:
		TToolbarHotReceipt()
		{
			CHECK(!Current);
			Current = this;
			const auto Thread = GetCurrentThreadId();
			Get = SetWindowsHookExW(WH_GETMESSAGE, Getting, nullptr, Thread);
			Call = SetWindowsHookExW(WH_CALLWNDPROC, Calling, nullptr, Thread);
			Return = SetWindowsHookExW(WH_CALLWNDPROCRET, Returning, nullptr, Thread);
			CHECK(Get && Call && Return);
		}

		~TToolbarHotReceipt()
		{
			if (Return)
				CHECK(UnhookWindowsHookEx(Return));
			if (Call)
				CHECK(UnhookWindowsHookEx(Call));
			if (Get)
				CHECK(UnhookWindowsHookEx(Get));
			Current = nullptr;
		}

		static void Print(HWND Toolbar)
		{
			POINT Cursor{};
			const bool Read = GetCursorPos(&Cursor) != FALSE;
			const auto Under = Read ? WindowFromPoint(Cursor) : nullptr;
			const auto Root = Under ? GetAncestor(Under, GA_ROOT) : nullptr;
			DWORD Pid = 0;
			if (Root)
				GetWindowThreadProcessId(Root, &Pid);
			std::fprintf(stderr,
				"TOOLBAR_STATUS_CURSOR read=%d point=%ld,%ld under=%p root=%p pid=%lu test_owned_visible_root=%d trace_overflow=%d\n", Read, Cursor.x,
				Cursor.y, Under, Root, Pid, Pid == GetCurrentProcessId() && Root && IsWindowVisible(Root), Current && Current->Overflow);
			const auto Begin = Count > Records.size() ? Count - static_cast<unsigned>(Records.size()) : 0;
			bool Found = false;
			for (auto I = Begin; I < Count; ++I)
			{
				const auto& H = Records[I % Records.size()];
				if (H.Window != Toolbar)
					continue;
				Found = true;
				std::fprintf(stderr,
					"TOOLBAR_STATUS_HOT ordinal=%u hwnd=%p old=%d next=%d flags=%lx source_window=%p source_message=%x retrieved_match=%d actor=%s\n",
					I, H.Window, H.Old, H.Next, H.Flags, H.Source.Window, H.Source.Message, H.Source.Retrieved, H.Source.Actor);
			}
			std::fprintf(stderr, "TOOLBAR_STATUS_HOT_SUMMARY toolbar=%p records=%u matching=%d\n", Toolbar, Count, Found);
		}
	};
}
