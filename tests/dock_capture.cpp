#include "test_suites.hpp"
#include "window_capture.hpp"
#include <dcl/windows.hpp>
#include <cstdio>
#include <vector>
using namespace Dcl;

namespace DclTests::Docking
{
	namespace
	{
		void Require(bool Value, const char* Message)
		{
			if (!Value)
				throw std::runtime_error(Message);
		}

		BOOL CALLBACK CollectGuide(HWND Window, LPARAM Data)
		{
			wchar_t Class[64]{};
			GetClassNameW(Window, Class, 64);
			if (std::wstring_view(Class) == L"Dcl.Native.DockGuide" && IsWindowVisible(Window))
				reinterpret_cast<std::vector<HWND>*>(Data)->push_back(Window);
			return TRUE;
		}

		// The number of windows below a top-level window in the z-order.
		std::size_t WindowsBelow(HWND Window)
		{
			std::size_t Count = 0;
			for (HWND Next = GetWindow(Window, GW_HWNDNEXT); Next; Next = GetWindow(Next, GW_HWNDNEXT))
				++Count;
			return Count;
		}

		// Renders the root and blends the dock guide windows over it from the bottom
		// up, as the desktop compositor does with their per-pixel alpha.
		void SaveScene(HWND Root, const std::filesystem::path& Path)
		{
			PaintPendingScene(Root);
			RECT Bounds{};
			Require(GetWindowRect(Root, &Bounds) != FALSE, "Dock scene bounds");
			TImageBitmap Scene(Bounds.right - Bounds.left, Bounds.bottom - Bounds.top);
			RenderOwnedWindow(Root, Scene, 0);
			std::vector<HWND> Guides;
			EnumThreadWindows(GetCurrentThreadId(), CollectGuide, reinterpret_cast<LPARAM>(&Guides));
			std::ranges::sort(Guides, {}, WindowsBelow);
			for (const auto Guide : Guides)
			{
				RECT R{};
				Require(GetWindowRect(Guide, &R) != FALSE, "Dock guide bounds");
				Require(SetViewportOrgEx(Scene.Dc, R.left - Bounds.left, R.top - Bounds.top, nullptr) != FALSE, "Dock guide origin");
				SendMessageW(Guide, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(Scene.Dc), PRF_CLIENT);
			}
			Require(SetViewportOrgEx(Scene.Dc, 0, 0, nullptr) != FALSE, "Dock scene origin");
			Require(GdiFlush() != FALSE, "Dock scene synchronization");
			Scene.Save(Path);
			std::printf("DOCK_SCENE path=[%ls] guide_windows=%zu\n", Path.c_str(), Guides.size());
		}
	} // namespace

	int Capture(const std::filesystem::path& Output)
	{
		const auto Folder = std::filesystem::absolute(Output);
		std::filesystem::create_directories(Folder);
		TUiContext Ui;
		TApplication App{ Ui };
		auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
		Root->Visible = false;
		Root->Caption = L"Dock layout";
		Root->SetGeometry(TFormGeometry{ { 100, 100 }, { 900, 560 } });
		auto& Site = Root->Create<TPanel>();
		Site.Parent = Root.get();
		Site.Align = TAlign::Client;
		Site.DockSite = true;
		Site.UseDockManager = true;
		const auto MakeTool = [&](const char* Name, const wchar_t* Caption) -> TPanel&
		{
			auto& Tool = Root->Create<TPanel>();
			Tool.Name = Name;
			Tool.Caption = Caption;
			Tool.Parent = Root.get();
			Tool.DragKind = TDragKind::Dock;
			return Tool;
		};
		auto& Explorer = MakeTool("Explorer", L"Explorer");
		auto& Properties = MakeTool("Properties", L"Properties");
		auto& Messages = MakeTool("Messages", L"Messages");
		auto& Search = MakeTool("Search", L"Search results");
		auto& Tasks = MakeTool("Tasks", L"Tasks");
		Properties.LRDockWidth = 240;
		Messages.TBDockHeight = 170;
		Root->Realize();
		Require(Explorer.ManualDock(Site), "Dock the explorer");
		Require(Properties.ManualDock(Site, TAlign::Right), "Dock the properties");
		Require(Messages.ManualDock(Site, TAlign::Bottom, &Explorer), "Dock the messages");
		Require(Search.ManualDock(Site, TAlign::Client, &Messages), "Tab the search results");
		Require(Tasks.ManualDock(Site, TAlign::Client, &Messages), "Tab the tasks");
		const auto Work = CaptureWorkArea(Root->GetHandle());
		PlaceCaptureRoot(*Root, Work.left + 40, Work.top + 40, 900, 560);
		Root->Show(SW_SHOWNOACTIVATE);
		// The explorer pane shows the active caption as if the focus were inside it.
		SendMessageW(Explorer.GetHandle(), WM_SETFOCUS, 0, 0);
		SaveScene(Root->GetHandle(), Folder / L"dock-tabbed-pane.bmp");

		const auto Dpi = *Root->GetWindowDpi();
		const auto Px = [&](int Value)
		{
			return LogicalToPixels(TLogicalSize{ Value, 0 }, Dpi).Width;
		};
		RECT Dragged{};
		GetWindowRect(Properties.GetHandle(), &Dragged);
		POINT Grab{ Dragged.left + Px(10), Dragged.top - Px(10) };
		ScreenToClient(Site.GetHandle(), &Grab);
		SendMessageW(Site.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Grab.x, Grab.y));
		Require(GetCapture() == Properties.GetHandle(), "Pane caption starts a dock drag");
		// Hover the left button of the five-way guide over the explorer pane: the
		// 112-unit cross is centered on the pane and the button's center lies 20
		// units from the cross's left edge.
		RECT Pane{};
		GetWindowRect(Explorer.GetHandle(), &Pane);
		Pane.top -= Px(20);
		const POINT Target{ (Pane.left + Pane.right) / 2 - Px(56) + Px(20), (Pane.top + Pane.bottom) / 2 };
		Require(GetAncestor(WindowFromPoint(Target), GA_ROOT) == Root->GetHandle(), "The capture point is covered by another window");
		POINT Client = Target;
		ScreenToClient(Properties.GetHandle(), &Client);
		SendMessageW(Properties.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(Client.x, Client.y));
		SendMessageW(Properties.GetHandle(), WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(Client.x, Client.y));
		SaveScene(Root->GetHandle(), Folder / L"dock-drag-guides.bmp");
		Properties.EndDrag(false);

		// Pin the properties and the tabbed bottom pane, then hover the properties tab.
		const auto PressPin = [&](TWinControl& Tool)
		{
			RECT Shown{};
			GetWindowRect(Tool.GetHandle(), &Shown);
			POINT Pin{ Shown.right - Px(30), Shown.top - Px(10) };
			ScreenToClient(Site.GetHandle(), &Pin);
			SendMessageW(Site.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(Pin.x, Pin.y));
			SendMessageW(Site.GetHandle(), WM_LBUTTONUP, 0, MAKELPARAM(Pin.x, Pin.y));
		};
		PressPin(Properties);
		PressPin(Tasks);
		Require(!IsWindowVisible(Properties.GetHandle()) && !IsWindowVisible(Tasks.GetHandle()), "Pin the panes");
		RECT Content{};
		GetWindowRect(Explorer.GetHandle(), &Content);
		POINT Tab{ Content.right + Px(12), Content.top - Px(20) + Px(10) };
		ScreenToClient(Site.GetHandle(), &Tab);
		SendMessageW(Site.GetHandle(), WM_MOUSEHOVER, 0, MAKELPARAM(Tab.x, Tab.y));
		Require(IsWindowVisible(Properties.GetHandle()), "Slide out the properties");
		SaveScene(Root->GetHandle(), Folder / L"dock-auto-hide.bmp");
		return 0;
	}
} // namespace DclTests::Docking
