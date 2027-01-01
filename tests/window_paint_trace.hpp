#pragma once
#include <windows.h>
#include <array>
#include <stdexcept>

namespace DclTests
{
	class TWindowPaintScope
	{
	public:
		struct TRecord
		{
			HWND Window = nullptr;
			unsigned Paint = 0, Erase = 0, LastPaint = 0, LastErase = 0;
		};

	private:
		inline static thread_local TWindowPaintScope* Current_ = nullptr;
		std::array<TRecord, 4096> Records_{};
		unsigned Sequence_ = 0;
		HHOOK Hook_ = nullptr;
		bool Overflow_ = false;

		static LRESULT CALLBACK Observe(int Code, WPARAM W, LPARAM L)
		{
			if (Code >= 0)
			{
				auto& S = *Current_;
				const auto& M = *reinterpret_cast<CWPSTRUCT*>(L);
				if (M.message == WM_NCCREATE || M.message == WM_NCDESTROY || M.message == WM_PAINT || M.message == WM_ERASEBKGND ||
					M.message == WM_SIZE)
				{
					TRecord* Found = nullptr;
					TRecord* Free = nullptr;
					for (auto& R : S.Records_)
					{
						if (R.Window == M.hwnd)
						{
							Found = &R;
							break;
						}
						if (!R.Window && !Free)
							Free = &R;
					}
					if (M.message == WM_NCDESTROY)
					{
						if (Found)
							*Found = {};
					}
					else
					{
						if (!Found)
						{
							Found = Free;
							if (Found)
								*Found = { M.hwnd };
							else
								S.Overflow_ = true;
						}
						if (Found)
						{
							if (M.message == WM_PAINT)
							{
								++Found->Paint;
								Found->LastPaint = ++S.Sequence_;
							}
							if (M.message == WM_ERASEBKGND)
							{
								++Found->Erase;
								Found->LastErase = ++S.Sequence_;
							}
							if (M.message == WM_SIZE && !(GetWindowLongPtrW(M.hwnd, GWL_STYLE) & WS_CHILD))
								for (auto& R : S.Records_)
									if (R.Window == M.hwnd || IsChild(M.hwnd, R.Window))
										R.Paint = R.Erase = R.LastPaint = R.LastErase = 0;
						}
					}
				}
			}
			return CallNextHookEx(nullptr, Code, W, L);
		}

	public:
		TWindowPaintScope()
		{
			Current_ = this;
			Hook_ = SetWindowsHookExW(WH_CALLWNDPROC, Observe, nullptr, GetCurrentThreadId());
			if (!Hook_)
			{
				Current_ = nullptr;
				throw std::runtime_error("Window paint observation hook.");
			}
		}

		~TWindowPaintScope()
		{
			UnhookWindowsHookEx(Hook_);
			Current_ = nullptr;
		}

		bool Overflow() const noexcept
		{
			return Overflow_;
		}

		static TRecord Read(HWND Window)
		{
			if (Current_)
				for (const auto& R : Current_->Records_)
					if (R.Window == Window)
						return R;
			return { Window };
		}
	};
}
