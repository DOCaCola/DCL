#pragma once
#include "native_callback.hpp"
#include <dcl/windows_action_bands.hpp>
#include <commctrl.h>
#include <functional>
#include <stdexcept>
#include <string>

namespace DclTests
{
	// Drives the first action popup a form opens, as a keyboard user would. It
	// notices the owned popup window when it is created, hands the popup's
	// client items to Inspect once the popup loop runs, and then chooses the
	// visible item whose caption equals Choose with posted arrow keys and Enter.
	// An empty Choose dismisses the popup with Escape.
	class TActionPopupInput
	{
	public:
		HWND Root;
		std::function<Dcl::TActionClients&()> Source;
		std::wstring Choose;
		std::function<void(Dcl::TActionClients&)> Inspect;
		std::function<void()> Exited;
		// Inspect closes the popup itself, for example by invalidating its source.
		bool CloseFromInspection = false;
		unsigned Entered = 0;
		unsigned Opened = 0;
		unsigned Destroyed = 0;
		unsigned Cancelled = 0;
		// The keyboard path to the chosen item passed a disabled item.
		bool PassedDisabled = false;
		HWND PopupWindow = nullptr;
		HWND LastPopupCreated = nullptr;
		unsigned PopupCreations = 0;
		std::exception_ptr Error;

		TActionPopupInput(HWND Window, std::function<Dcl::TActionClients&()> Items)
			: Root(Window)
			, Source(std::move(Items))
		{
			CHECK(!Current);
			Current = this;
			CreateHook = SetWindowsHookExW(WH_CBT, Created, nullptr, GetCurrentThreadId());
			CHECK(CreateHook);
			DestroyHook = SetWindowsHookExW(WH_CALLWNDPROC, Destroying, nullptr, GetCurrentThreadId());
			CHECK(DestroyHook);
			CHECK(SetWindowSubclass(Root, Procedure, SubclassId, reinterpret_cast<DWORD_PTR>(this)));
		}

		TActionPopupInput(const TActionPopupInput&) = delete;
		TActionPopupInput& operator=(const TActionPopupInput&) = delete;

		~TActionPopupInput()
		{
			if (IsWindow(Root))
				CHECK(RemoveWindowSubclass(Root, Procedure, SubclassId));
			CHECK(UnhookWindowsHookEx(DestroyHook));
			CHECK(UnhookWindowsHookEx(CreateHook));
			Current = nullptr;
		}

		void Check()
		{
			if (Error)
				std::rethrow_exception(Error);
		}

		static std::wstring Caption(Dcl::TActionClients& Items, std::size_t Index)
		{
			return std::wstring(Items.GetItem(Index).EffectiveCaption());
		}

	private:
		static constexpr UINT Act = WM_APP + 0x6D5;
		static constexpr UINT_PTR SubclassId = 0x6D5;
		inline static thread_local TActionPopupInput* Current = nullptr;
		HHOOK CreateHook = nullptr;
		HHOOK DestroyHook = nullptr;

		void Post(WPARAM Key)
		{
			CHECK(PostMessageW(Root, WM_KEYDOWN, Key, 0));
		}

		void Navigate()
		{
			auto& Items = Source();
			if (Inspect)
				Inspect(Items);
			if (CloseFromInspection)
				return;
			if (Choose.empty())
			{
				++Cancelled;
				Post(VK_ESCAPE);
				return;
			}
			// Down selects the first item of a popup without a hot item, as one
			// opened with the pointer, and otherwise the next item; it skips
			// separators.
			auto* Bar = dynamic_cast<Dcl::TCustomActionBar*>(
				reinterpret_cast<Dcl::TWinControl*>(GetWindowLongPtrW(GetWindow(PopupWindow, GW_CHILD), GWLP_USERDATA)));
			CHECK(Bar);
			unsigned Steps = Bar && Bar->GetHotItem() ? 0 : 1;
			for (std::size_t I = 0; I < Items.GetComponentCount(); ++I)
			{
				auto& Item = Items.GetItem(I);
				if (!Item.GetVisible() || Item.GetSeparator())
					continue;
				if (Item.EffectiveCaption() == Choose)
				{
					for (unsigned Step = 0; Step < Steps; ++Step)
						Post(VK_DOWN);
					Post(VK_RETURN);
					return;
				}
				if (!Item.CanExecute())
					PassedDisabled = true;
				++Steps;
			}
			throw std::logic_error("The action popup has no item with the requested caption.");
		}

		static LRESULT CALLBACK Created(int Code, WPARAM W, LPARAM L)
		{
			if (Code == HCBT_CREATEWND && Current)
			{
				auto& A = *Current;
				const auto& Create = *reinterpret_cast<CBT_CREATEWNDW*>(L)->lpcs;
				const DWORD PopupExStyle = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
				const bool Popup = (Create.style & WS_POPUP) && (Create.dwExStyle & PopupExStyle) == PopupExStyle;
				if (Popup && Create.hwndParent == A.Root)
				{
					A.LastPopupCreated = reinterpret_cast<HWND>(W);
					++A.PopupCreations;
					if (!A.PopupWindow)
					{
						A.PopupWindow = A.LastPopupCreated;
						++A.Entered;
						CHECK(PostMessageW(A.Root, Act, W, 0));
					}
				}
			}
			return CallNextHookEx(nullptr, Code, W, L);
		}

		static LRESULT CALLBACK Destroying(int Code, WPARAM W, LPARAM L)
		{
			if (Code >= 0 && Current)
			{
				auto& A = *Current;
				const auto& Message = *reinterpret_cast<CWPSTRUCT*>(L);
				if (Message.message == WM_NCDESTROY && Message.hwnd == A.PopupWindow)
				{
					A.PopupWindow = nullptr;
					++A.Destroyed;
					if (A.Exited)
						A.Exited();
				}
			}
			return CallNextHookEx(nullptr, Code, W, L);
		}

		static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& A = *reinterpret_cast<TActionPopupInput*>(Data);
			if (Message == Act)
			{
				if (reinterpret_cast<HWND>(W) != A.PopupWindow)
					return 0;
				++A.Opened;
				try
				{
					A.Navigate();
				}
				catch (...)
				{
					A.Error = std::current_exception();
					PostMessageW(A.Root, WM_CANCELMODE, 0, 0);
				}
				return 0;
			}
			if (Message == WM_NCDESTROY)
				RemoveWindowSubclass(Window, Procedure, Id);
			return DefSubclassProc(Window, Message, W, L);
		}
	};
}
