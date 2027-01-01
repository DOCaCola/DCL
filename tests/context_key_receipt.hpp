#pragma once
#include "test_support.hpp"
#include <array>

namespace DclTests
{
	class TContextKeyReceipt
	{
		struct TReceipt
		{
			char Kind;
			UINT Message;
			HWND Window, Focus;
			WPARAM Key;
			LPARAM Flags;
			LRESULT Result;
			bool Shift;
		};

		std::array<TReceipt, 32> Records{};
		unsigned Count = 0;
		HHOOK Get = nullptr, Call = nullptr, Return = nullptr;
		inline static thread_local TContextKeyReceipt* Current = nullptr;

		static bool Relevant(UINT M, WPARAM W)
		{
			return M == WM_CONTEXTMENU || ((M == WM_SYSKEYDOWN || M == WM_SYSKEYUP) && W == VK_F10);
		}

		void Record(char K, HWND H, UINT M, WPARAM W, LPARAM L, LRESULT R = 0)
		{
			if (Count < Records.size())
				Records[Count] = { K, M, H, GetFocus(), W, L, R, (GetKeyState(VK_SHIFT) & 0x8000) != 0 };
			++Count;
		}

		static LRESULT CALLBACK Getting(int Code, WPARAM W, LPARAM L)
		{
			if (Code >= 0 && W == PM_REMOVE)
			{
				const auto& M = *reinterpret_cast<MSG*>(L);
				if (Relevant(M.message, M.wParam))
					Current->Record('G', M.hwnd, M.message, M.wParam, M.lParam);
			}
			return CallNextHookEx(nullptr, Code, W, L);
		}

		static LRESULT CALLBACK Calling(int Code, WPARAM W, LPARAM L)
		{
			if (Code >= 0)
			{
				const auto& M = *reinterpret_cast<CWPSTRUCT*>(L);
				if (Relevant(M.message, M.wParam))
					Current->Record('C', M.hwnd, M.message, M.wParam, M.lParam);
			}
			return CallNextHookEx(nullptr, Code, W, L);
		}

		static LRESULT CALLBACK Returning(int Code, WPARAM W, LPARAM L)
		{
			if (Code >= 0)
			{
				const auto& M = *reinterpret_cast<CWPRETSTRUCT*>(L);
				if (Relevant(M.message, M.wParam))
					Current->Record('R', M.hwnd, M.message, M.wParam, M.lParam, M.lResult);
			}
			return CallNextHookEx(nullptr, Code, W, L);
		}

	public:
		HWND Canvas;
		std::uint64_t Epoch;

		TContextKeyReceipt(HWND Window, std::uint64_t Generation)
			: Canvas(Window)
			, Epoch(Generation)
		{
			CHECK(!Current);
			Current = this;
			const auto Thread = GetCurrentThreadId();
			Get = SetWindowsHookExW(WH_GETMESSAGE, Getting, nullptr, Thread);
			Call = SetWindowsHookExW(WH_CALLWNDPROC, Calling, nullptr, Thread);
			Return = SetWindowsHookExW(WH_CALLWNDPROCRET, Returning, nullptr, Thread);
			CHECK(Get && Call && Return);
		}

		~TContextKeyReceipt()
		{
			if (Return)
				CHECK(UnhookWindowsHookEx(Return));
			if (Call)
				CHECK(UnhookWindowsHookEx(Call));
			if (Get)
				CHECK(UnhookWindowsHookEx(Get));
			Current = nullptr;
		}

		void Print() const
		{
			std::fprintf(stderr, "CONTEXT_KEY_CAPTURE canvas=%p epoch=%llu receipts=%u overflow=%d\n", Canvas, static_cast<unsigned long long>(Epoch),
				Count, Count > Records.size());
			for (unsigned I = 0; I < std::min<std::size_t>(Count, Records.size()); ++I)
			{
				const auto& R = Records[I];
				std::fprintf(stderr, "CONTEXT_KEY_RECEIPT kind=%c hwnd=%p message=%x key=%llu flags=%llx result=%lld focus=%p shift=%d\n", R.Kind,
					R.Window, R.Message, static_cast<unsigned long long>(R.Key), static_cast<unsigned long long>(R.Flags),
					static_cast<long long>(R.Result), R.Focus, R.Shift);
			}
		}
	};
}
