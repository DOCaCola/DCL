#pragma once
#include "native_callback.hpp"
#include "scoped_keyboard_state.hpp"
#include <dcl/windows_menus.hpp>
#include <commctrl.h>
#include <functional>
#include <array>
#include <vector>

namespace DclTests
{
	class TNativeMenuInput
	{
	public:
		HWND Root;
		HMENU Menu = nullptr;
		unsigned Opened = 0, Entered = 0, Destroyed = 0, CancelAttempted = 0, CancelSucceeded = 0, EscapeRetrieved = 0;
		std::wstring Choose, OpenSubmenu;
		std::function<void(HMENU)> InspectNested, Resumed;
		unsigned NestedOpened = 0, NestedClosed = 0;
		std::function<void(HMENU)> Inspect;
		std::function<void(HMENU, int)> BeforeConfirm;
		bool CloseFromInspection = false, DismissWithEscape = false;
		std::exception_ptr Error;
		HWND PopupWindow = nullptr;
		std::function<void()> Exited;
		std::function<Dcl::TContextMenu&()> Source;
		std::function<HMENU()> MenuHandle;
		std::function<Dcl::TMenuItem&(std::size_t)> MenuItem;
		TScopedKeyboardState Keyboard;
		HHOOK Hook = nullptr, KeyHook = nullptr;
		unsigned RetrievedKeys = 0;
		UINT LastKeyMessage = 0;
		WPARAM LastKey = 0;
		Dcl::TComponentRef<Dcl::TMenuItem> ExpectedItem;
		int Target = -1, Highlighted = -1;
		UINT ExpectedCommand = 0;
		Dcl::TActionId ExpectedAction = 0;
		std::vector<bool> Visited;
		int Previous = -1;
		bool SawDisabled = false, SkippedDisabled = false;
		inline static thread_local TNativeMenuInput* Current = nullptr;

		TNativeMenuInput(HWND Window, std::function<Dcl::TContextMenu&()> MenuSource)
			: Root(Window)
			, Source(std::move(MenuSource))
			, MenuHandle(
				  [this]
				  {
					  return Source().GetHandle();
				  })
			, MenuItem(
				  [this](std::size_t Index) -> Dcl::TMenuItem&
				  {
					  return Source().GetItem(Index);
				  })
		{
			Install();
		}

		TNativeMenuInput(HWND Window, std::function<HMENU()> HandleSource, std::function<Dcl::TMenuItem&(std::size_t)> ItemSource)
			: Root(Window)
			, MenuHandle(std::move(HandleSource))
			, MenuItem(std::move(ItemSource))
		{
			Install();
		}

		void Install()
		{
			CHECK(!Current);
			Current = this;
			Hook = SetWindowsHookExW(WH_CALLWNDPROC, Shown, nullptr, GetCurrentThreadId());
			CHECK(Hook);
			KeyHook = SetWindowsHookExW(WH_GETMESSAGE, Keys, nullptr, GetCurrentThreadId());
			CHECK(KeyHook);
			CHECK(SetWindowSubclass(Root, Procedure, 0x6D1, reinterpret_cast<DWORD_PTR>(this)));
		}

		~TNativeMenuInput()
		{
			if (IsWindow(Root))
				CHECK(RemoveWindowSubclass(Root, Procedure, 0x6D1));
			if (KeyHook)
				CHECK(UnhookWindowsHookEx(KeyHook));
			if (Hook)
				CHECK(UnhookWindowsHookEx(Hook));
			Current = nullptr;
		}

		void Check()
		{
			if (Error)
				std::rethrow_exception(Error);
		}

		static std::wstring Caption(HMENU Menu, int Position)
		{
			const auto Length = GetMenuStringW(Menu, Position, nullptr, 0, MF_BYPOSITION);
			std::wstring Text(static_cast<std::size_t>(Length) + 1, wchar_t{});
			GetMenuStringW(Menu, Position, Text.data(), Length + 1, MF_BYPOSITION);
			Text.resize(Length);
			return Text;
		}

		void Print() const
		{
			std::fprintf(stderr, "MENU_KEYS retrieved=%u last_message=%x last_key=%llu%c", RetrievedKeys, LastKeyMessage,
				static_cast<unsigned long long>(LastKey), 10);
			std::fprintf(stderr, "CONTEXT_ACTOR opened=%u entered=%u target=%d highlight=%d expected_command=%u action=%u%c", Opened, Entered, Target,
				Highlighted, ExpectedCommand, ExpectedAction, 10);
			std::fprintf(stderr, "MENU_CANCEL attempted=%u succeeded=%u escape_retrieved=%u destroyed=%u%c", CancelAttempted, CancelSucceeded,
				EscapeRetrieved, Destroyed, 10);
			if (Menu && IsMenu(Menu))
				for (int I = 0; I < GetMenuItemCount(Menu); ++I)
				{
					MENUITEMINFOW Info{ sizeof(Info) };
					Info.fMask = MIIM_ID | MIIM_STATE | MIIM_FTYPE;
					GetMenuItemInfoW(Menu, I, TRUE, &Info);
					std::fprintf(stderr, "CONTEXT_ITEM position=%d id=%u state=%x type=%x caption=%ls%c", I, Info.wID, Info.fState, Info.fType,
						Caption(Menu, I).c_str(), 10);
				}
		}

	private:
		struct TPopupFrame
		{
			HWND Window = nullptr;
			HMENU Menu = nullptr;
			bool Scheduled = false, Started = false;
		};

		std::array<TPopupFrame, 2> Popups{};
		std::size_t Depth = 0;
		HMENU OpeningChild = nullptr;
		bool NestedComplete = false, NavigatingSubmenu = false;
		static constexpr UINT Act = WM_APP + 0x6D1, Advance = WM_APP + 0x6D2;

		void RejectNavigation(const char* Predicate)
		{
			std::fprintf(stderr, "MENU_REJECT predicate=%s\n", Predicate);
			Print();
			CHECK(false);
			CHECK(EndMenu());
		}

		void Navigate()
		{
			GUITHREADINFO Thread{ sizeof(Thread) };
			if (!GetGUIThreadInfo(GetCurrentThreadId(), &Thread))
			{
				RejectNavigation("thread-info");
				return;
			}
			if (Thread.hwndMenuOwner != Root)
			{
				RejectNavigation("owner");
				return;
			}
			if (!(Thread.flags & GUI_INMENUMODE))
			{
				RejectNavigation("menu-mode");
				return;
			}
			if (!(Thread.flags & GUI_POPUPMENUMODE))
			{
				RejectNavigation("popup-mode");
				return;
			}
			if (!PopupWindow)
			{
				RejectNavigation("popup-window");
				return;
			}
			if (!IsWindowVisible(PopupWindow))
			{
				RejectNavigation("popup-visible");
				return;
			}
			Highlighted = -1;
			const auto Count = GetMenuItemCount(Menu);
			for (int I = 0; I < Count; ++I)
			{
				MENUITEMINFOW Info{ sizeof(Info) };
				Info.fMask = MIIM_STATE;
				CHECK(GetMenuItemInfoW(Menu, I, TRUE, &Info));
				if (Info.fState & MFS_HILITE)
				{
					CHECK(Highlighted == -1);
					Highlighted = I;
				}
			}
			if (Highlighted < 0)
			{
				RejectNavigation("missing-highlight");
				return;
			}
			if (Highlighted >= Count)
			{
				RejectNavigation("highlight-range");
				return;
			}
			MENUITEMINFOW Info{ sizeof(Info) };
			Info.fMask = MIIM_ID | MIIM_STATE | MIIM_FTYPE | MIIM_SUBMENU;
			CHECK(GetMenuItemInfoW(Menu, Highlighted, TRUE, &Info));
			if (Info.fState & MFS_DISABLED)
				SawDisabled = true;
			for (int I = Previous + 1; I < Highlighted; ++I)
			{
				MENUITEMINFOW Skipped{ sizeof(Skipped) };
				Skipped.fMask = MIIM_STATE | MIIM_FTYPE;
				CHECK(GetMenuItemInfoW(Menu, I, TRUE, &Skipped));
				if (!(Skipped.fType & MFT_SEPARATOR) && (Skipped.fState & MFS_DISABLED))
					SkippedDisabled = true;
			}
			Previous = Highlighted;
			if (Highlighted == Target)
			{
				const auto& Item = MenuItem(static_cast<std::size_t>(Target));
				if (Item.GetIdentity() != ExpectedItem.GetIdentity() || Info.wID != ExpectedCommand || Item.GetNativeCommandId() != ExpectedCommand ||
					(ExpectedAction ? (!Item.GetAction() || Item.GetAction().Get()->GetActionId() != ExpectedAction)
									: Item.GetAction().GetIdentity() != 0) ||
					(Info.fState & MFS_DISABLED))
				{
					std::fprintf(stderr,
						"MENU_IDENTITY expected_item=%llu actual_item=%llu expected_id=%u actual_id=%u native_id=%u expected_action=%u actual_action=%u disabled=%d%c",
						static_cast<unsigned long long>(ExpectedItem.GetIdentity()), static_cast<unsigned long long>(Item.GetIdentity()),
						ExpectedCommand, Item.GetNativeCommandId(), Info.wID, ExpectedAction,
						Item.GetAction() ? Item.GetAction().Get()->GetActionId() : 0, static_cast<bool>(Info.fState & MFS_DISABLED), 10);
					RejectNavigation("identity");
					return;
				}
				if (NavigatingSubmenu)
				{
					CHECK(Item.GetKind() == Dcl::TMenuItemKind::Submenu && Info.hSubMenu);
					OpeningChild = Info.hSubMenu;
					CHECK(PostMessageW(Root, WM_KEYDOWN, VK_RIGHT, 0));
					return;
				}
				if (BeforeConfirm)
					BeforeConfirm(Menu, Highlighted);
				CHECK(PostMessageW(Root, WM_KEYDOWN, VK_RETURN, 0));
				return;
			}
			if (Info.fType & MFT_SEPARATOR)
			{
				RejectNavigation("separator");
				return;
			}
			if (Visited.at(static_cast<std::size_t>(Highlighted)))
			{
				RejectNavigation("visited");
				return;
			}
			Visited.at(static_cast<std::size_t>(Highlighted)) = true;
			// Observe each native step: separators are skipped; disabled item
			// behavior is read back rather than inferred from an enabled-row count.
			CHECK(PostMessageW(Root, WM_KEYDOWN, VK_DOWN, 0));
			CHECK(PostMessageW(Root, Advance, 0, 0));
		}

		static LRESULT CALLBACK Keys(int Code, WPARAM W, LPARAM L)
		{
			if (Code >= 0 && W == PM_REMOVE && Current)
			{
				const auto& M = *reinterpret_cast<MSG*>(L);
				auto& A = *Current;
				if ((M.hwnd == A.Root || M.hwnd == A.PopupWindow) && M.message >= WM_KEYFIRST && M.message <= WM_KEYLAST)
				{
					++A.RetrievedKeys;
					A.LastKeyMessage = M.message;
					A.LastKey = M.wParam;
					if (M.message == WM_KEYDOWN && M.wParam == VK_ESCAPE)
						++A.EscapeRetrieved;
				}
			}
			return CallNextHookEx(nullptr, Code, W, L);
		}

		static LRESULT CALLBACK Shown(int Code, WPARAM W, LPARAM L)
		{
			if (Code >= 0 && Current)
			{
				auto& A = *Current;
				const auto& M = *reinterpret_cast<CWPSTRUCT*>(L);
				if (M.message == WM_NCDESTROY)
					for (std::size_t I = 0; I < A.Depth; ++I)
						if (A.Popups[I].Window == M.hwnd)
						{
							if (I + 1 != A.Depth)
							{
								CHECK(false);
								EndMenu();
								break;
							}
							--A.Depth;
							++A.Destroyed;
							if (A.Depth)
							{
								A.PopupWindow = A.Popups[A.Depth - 1].Window;
								A.Menu = A.Popups[A.Depth - 1].Menu;
								A.NestedComplete = true;
								++A.NestedClosed;
								CHECK(PostMessageW(A.Root, Act, 0, 0));
							}
							else
							{
								A.PopupWindow = nullptr;
								A.Menu = nullptr;
								A.Keyboard.Restore();
								if (A.Exited)
									A.Exited();
							}
							break;
						}
				if (M.message == WM_WINDOWPOSCHANGED && (reinterpret_cast<WINDOWPOS*>(M.lParam)->flags & SWP_SHOWWINDOW))
				{
					wchar_t Class[32]{};
					GetClassNameW(M.hwnd, Class, 32);
					if (std::wstring_view(Class) == L"#32768")
					{
						bool Known = false;
						for (std::size_t I = 0; I < A.Depth; ++I)
							Known = Known || A.Popups[I].Window == M.hwnd;
						if (!Known)
						{
							if (A.Depth == A.Popups.size())
							{
								CHECK(false);
								EndMenu();
								return CallNextHookEx(nullptr, Code, W, L);
							}
							const auto Menu = A.Depth ? A.OpeningChild : A.MenuHandle();
							CHECK(Menu && IsMenu(Menu));
							A.Popups[A.Depth++] = { M.hwnd, Menu };
							A.OpeningChild = nullptr;
							A.PopupWindow = M.hwnd;
							A.Menu = Menu;
							++A.Entered;
						}
					}
				}
			}
			return CallNextHookEx(nullptr, Code, W, L);
		}

		static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& A = *reinterpret_cast<TNativeMenuInput*>(Data);

			// Start after the native menu finishes opening and can consume its own keyboard input.
			if (Message == WM_ENTERIDLE && W == MSGF_MENU && A.Depth && !A.Popups[A.Depth - 1].Scheduled)
			{
				A.Popups[A.Depth - 1].Scheduled = true;
				CHECK(PostMessageW(Window, Act, 0, 0));
			}
			if (Message == Act)
			{
				try
				{
					if (!A.Depth || A.PopupWindow != A.Popups[A.Depth - 1].Window)
						throw std::logic_error("Native popup actor lost its active frame.");
					auto& Frame = A.Popups[A.Depth - 1];
					const bool First = !Frame.Started;
					Frame.Started = true;
					if (First && A.Depth == 1)
						++A.Opened;
					GUITHREADINFO Info{ sizeof(Info) };
					CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &Info) && Info.hwndMenuOwner == A.Root && (Info.flags & GUI_INMENUMODE) &&
						(Info.flags & GUI_POPUPMENUMODE));
					CHECK(A.PopupWindow && IsWindowVisible(A.PopupWindow));
					A.Menu = Frame.Menu;
					MENUBARINFO Popup{ sizeof(Popup) };
					if (!GetMenuBarInfo(A.PopupWindow, OBJID_CLIENT, 0, &Popup) || !Popup.hMenu || Popup.hMenu != A.Menu || !IsMenu(A.Menu))
					{
						A.RejectNavigation("active-popup-menu");
						return 0;
					}
					if (A.Depth > 1)
					{
						CHECK(First);
						++A.NestedOpened;
						if (A.InspectNested)
							A.InspectNested(A.Menu);
						if (!A.CloseFromInspection)
							CHECK(PostMessageW(Window, WM_KEYDOWN, VK_ESCAPE, 0));
						return 0;
					}
					if (First && A.Inspect)
						A.Inspect(A.Menu);
					if (!First && A.Resumed)
						A.Resumed(A.Menu);
					if (A.CloseFromInspection)
						return 0;
					if (A.Choose.empty() && A.OpenSubmenu.empty() && !A.DismissWithEscape)
					{
						++A.CancelAttempted;
						const bool Cancelled = EndMenu() != FALSE;
						if (Cancelled)
							++A.CancelSucceeded;
						if (!Cancelled)
							A.Print();
						CHECK(Cancelled);
						return 0;
					}
					if (!A.Keyboard.Active())
					{
						auto Keys = ReadKeyboardTable();
						for (auto Key : { VK_SHIFT, VK_LSHIFT, VK_RSHIFT, VK_CONTROL, VK_LCONTROL, VK_RCONTROL, VK_MENU, VK_LMENU, VK_RMENU })
							Keys[Key] = 0;
						A.Keyboard.Set(Keys);
					}
					if (A.DismissWithEscape)
					{
						CHECK(PostMessageW(Window, WM_KEYDOWN, VK_ESCAPE, 0));
						return 0;
					}
					A.NavigatingSubmenu = !A.NestedComplete && !A.OpenSubmenu.empty();
					const auto& Choice = A.NavigatingSubmenu ? A.OpenSubmenu : A.Choose;
					A.Target = -1;
					const auto Count = GetMenuItemCount(A.Menu);
					for (int I = 0; I < Count; ++I)
						if (Caption(A.Menu, I) == Choice)
						{
							A.Target = I;
							break;
						}
					if (A.Target < 0)
					{
						A.RejectNavigation("missing-target");
						return 0;
					}
					auto& Item = A.MenuItem(static_cast<std::size_t>(A.Target));
					A.ExpectedItem = Dcl::TComponentRef<Dcl::TMenuItem>(Item);
					A.ExpectedCommand = Item.GetNativeCommandId();
					CHECK(Item.GetKind() == (A.NavigatingSubmenu ? Dcl::TMenuItemKind::Submenu : Dcl::TMenuItemKind::Command));
					CHECK(A.NavigatingSubmenu ? !A.ExpectedCommand : A.ExpectedCommand != 0);
					A.ExpectedAction = Item.GetAction() ? Item.GetAction().Get()->GetActionId() : 0;
					CHECK(!Item.GetAction().GetIdentity() || Item.GetAction());
					A.Visited.assign(static_cast<std::size_t>(Count), false);
					A.Previous = -1;
					A.SawDisabled = false;
					A.SkippedDisabled = false;
					CHECK(PostMessageW(Window, WM_KEYDOWN, VK_DOWN, 0));
					CHECK(PostMessageW(Window, Advance, 0, 0));
				}
				catch (...)
				{
					A.Error = std::current_exception();
					EndMenu();
				}
				return 0;
			}
			if (Message == Advance)
			{
				try
				{
					A.Navigate();
				}
				catch (...)
				{
					A.Error = std::current_exception();
					EndMenu();
				}
				return 0;
			}
			if (Message == WM_NCDESTROY)
				RemoveWindowSubclass(Window, Procedure, Id);
			return DefSubclassProc(Window, Message, W, L);
		}
	};
}
