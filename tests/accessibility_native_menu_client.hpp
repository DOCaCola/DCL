#pragma once
#include <dcl/windows.hpp>
#include "test_support.hpp"
#include "test_message_wait.hpp"
#include <objbase.h>
#include <oleacc.h>
#include <UIAutomation.h>
#include <wrl/client.h>
#include <array>
#include <mutex>
#include <thread>
#include <optional>
#include <vector>
#include <system_error>

namespace DclTests
{
	struct TNativeMenuAccessibleRow
	{
		std::wstring Name, Description, Accelerator, LegacyName, LegacyDescription;
		DWORD Role = 0, State = 0;
		CONTROLTYPEID Type = 0;
		bool Enabled = false;
	};

	struct TNativeMenuAccessibleView
	{
		HWND Window = nullptr;
		LONG Object = 0, Child = 0;
		std::wstring Name;
		CONTROLTYPEID Type = 0;
		std::vector<TNativeMenuAccessibleRow> Items;
	};

	class TNativeMenuAccessibleClient
	{
		template<class T>
		using ComPtr = Microsoft::WRL::ComPtr<T>;

		struct TRequest
		{
			HWND Window = nullptr;
			LONG Object = 0, Child = 0;
			bool Bar = false;
		};

		struct TResult
		{
			std::optional<TNativeMenuAccessibleView> View;
			std::exception_ptr Error;
		};

		DWORD Process = GetCurrentProcessId(), Thread = GetCurrentThreadId();
		HWINEVENTHOOK Hook = nullptr;
		HANDLE Wake = CreateEventW(nullptr, FALSE, FALSE, nullptr), Ready = CreateEventW(nullptr, TRUE, FALSE, nullptr),
			   Finished = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		std::thread Worker;
		std::mutex Mutex;
		std::array<TRequest, 8> Requests{};
		std::array<TResult, 8> Results{};
		std::size_t Requested = 0, Read = 0, Completed = 0, Consumed = 0, EventCount = 0;
		std::array<HWND, 8> EventWindows{};
		bool Stop = false, Overflow = false;
		inline static thread_local TNativeMenuAccessibleClient* Active = nullptr;

		static void Require(HRESULT H, const char* Operation)
		{
			std::printf("NATIVE_MENU_CLIENT_OPERATION operation=%s hr=%08lx\n", Operation, static_cast<unsigned long>(H));
			if (FAILED(H))
				throw std::system_error(static_cast<int>(H), std::system_category(), Operation);
		}

		static std::wstring Text(IUIAutomationElement& E, PROPERTYID Id)
		{
			VARIANT A{}, B{};
			Require(E.GetCurrentPropertyValue(Id, &A), "current text");
			Require(E.GetCachedPropertyValue(Id, &B), "cached text");
			const bool Typed = A.vt == VT_BSTR && B.vt == VT_BSTR;
			std::wstring Value = Typed ? std::wstring(A.bstrVal ? A.bstrVal : L"", SysStringLen(A.bstrVal)) : L"";
			const bool Equal = Typed && Value == std::wstring_view(B.bstrVal ? B.bstrVal : L"", SysStringLen(B.bstrVal));
			std::printf(
				"NATIVE_MENU_CLIENT_TEXT property=%ld current_type=%u cached_type=%u equal=%d value=[%ls]\n", Id, A.vt, B.vt, Equal, Value.c_str());
			VariantClear(&A);
			VariantClear(&B);
			if (!Equal)
				throw std::runtime_error("Native menu text/cache mismatch.");
			return Value;
		}

		static TNativeMenuAccessibleView Query(IUIAutomation& Ui, const TRequest& R)
		{
			ComPtr<IUIAutomationCacheRequest> Cache;
			Require(Ui.CreateCacheRequest(&Cache), "cache");
			for (const auto Id : { UIA_NamePropertyId, UIA_FullDescriptionPropertyId, UIA_AcceleratorKeyPropertyId })
				Require(Cache->AddProperty(Id), "cache property");
			ComPtr<IUIAutomationElement> Root;
			Require(Ui.ElementFromHandleBuildCache(R.Window, Cache.Get(), &Root), "event/Form ElementFromHandleBuildCache");
			ComPtr<IUIAutomationTreeWalker> Walker;
			Require(Ui.get_RawViewWalker(&Walker), "RawView walker");
			if (R.Bar)
			{
				ComPtr<IUIAutomationElement> Child, Bar;
				Require(Walker->GetFirstChildElementBuildCache(Root.Get(), Cache.Get(), &Child), "Form first child");
				unsigned Visited = 0, Matches = 0;
				while (Child)
				{
					if (++Visited > 128)
						throw std::runtime_error("Form menu-bar navigation bound.");
					CONTROLTYPEID Type = 0;
					Require(Child->get_CurrentControlType(&Type), "Form child type");
					if (Type == UIA_MenuBarControlTypeId)
					{
						Bar = Child;
						++Matches;
					}
					ComPtr<IUIAutomationElement> Next;
					Require(Walker->GetNextSiblingElementBuildCache(Child.Get(), Cache.Get(), &Next), "Form next child");
					Child = Next;
				}
				if (Matches != 1)
					throw std::runtime_error("Native menu-bar route is not unique.");
				Root = Bar;
			}
			TNativeMenuAccessibleView View;
			View.Window = R.Window;
			View.Object = R.Object;
			View.Child = R.Child;
			View.Name = Text(*Root.Get(), UIA_NamePropertyId);
			Require(Root->get_CurrentControlType(&View.Type), "root type");
			if (View.Type != (R.Bar ? UIA_MenuBarControlTypeId : UIA_MenuControlTypeId))
				throw std::runtime_error("Native menu root type mismatch.");
			ComPtr<IUIAutomationElement> Child;
			Require(Walker->GetFirstChildElementBuildCache(Root.Get(), Cache.Get(), &Child), "menu first child");
			while (Child)
			{
				if (View.Items.size() >= 128)
					throw std::runtime_error("Native menu child navigation bound.");
				TNativeMenuAccessibleRow Row;
				Row.Name = Text(*Child.Get(), UIA_NamePropertyId);
				Row.Description = Text(*Child.Get(), UIA_FullDescriptionPropertyId);
				Row.Accelerator = Text(*Child.Get(), UIA_AcceleratorKeyPropertyId);
				Require(Child->get_CurrentControlType(&Row.Type), "item type");
				BOOL Enabled = FALSE;
				Require(Child->get_CurrentIsEnabled(&Enabled), "item enabled");
				Row.Enabled = Enabled != FALSE;
				ComPtr<IUIAutomationLegacyIAccessiblePattern> Legacy;
				Require(Child->GetCurrentPatternAs(UIA_LegacyIAccessiblePatternId, IID_PPV_ARGS(&Legacy)), "Legacy pattern");
				BSTR Value = nullptr;
				Require(Legacy->get_CurrentName(&Value), "Legacy Name");
				Row.LegacyName.assign(Value ? Value : L"", SysStringLen(Value));
				SysFreeString(Value);
				Value = nullptr;
				Require(Legacy->get_CurrentDescription(&Value), "Legacy Description");
				Row.LegacyDescription.assign(Value ? Value : L"", SysStringLen(Value));
				SysFreeString(Value);
				Require(Legacy->get_CurrentRole(&Row.Role), "Legacy Role");
				Require(Legacy->get_CurrentState(&Row.State), "Legacy State");
				std::printf(
					"NATIVE_MENU_CLIENT_ROW window=%p index=%zu name=[%ls] description=[%ls] accelerator=[%ls] legacy_name=[%ls] legacy_description=[%ls] role=%lu type=%d enabled=%d state=%lu\n",
					R.Window, View.Items.size(), Row.Name.c_str(), Row.Description.c_str(), Row.Accelerator.c_str(), Row.LegacyName.c_str(),
					Row.LegacyDescription.c_str(), Row.Role, Row.Type, Row.Enabled, Row.State);
				View.Items.push_back(std::move(Row));
				ComPtr<IUIAutomationElement> Next;
				Require(Walker->GetNextSiblingElementBuildCache(Child.Get(), Cache.Get(), &Next), "menu next child");
				Child = Next;
			}
			return View;
		}

		bool Initialized = false;
		std::exception_ptr InitializationError, EventError;

		void Enqueue(TRequest R)
		{
			std::lock_guard Lock(Mutex);
			if (Requested == Requests.size())
				Overflow = true;
			else
				Requests[Requested++] = R;
			SetEvent(Wake);
			SetEvent(Ready);
		}

		static void CALLBACK Event(HWINEVENTHOOK, DWORD Kind, HWND Window, LONG Object, LONG Child, DWORD EventThread, DWORD Time) noexcept
		{
			auto* S = Active;
			if (!S || Kind != EVENT_SYSTEM_MENUPOPUPSTART)
				return;
			try
			{
				DWORD Pid = 0;
				const auto Tid = GetWindowThreadProcessId(Window, &Pid);
				wchar_t Class[32]{};
				const auto Length = GetClassNameW(Window, Class, 32);
				std::printf(
					"NATIVE_MENU_CLIENT_EVENT kind=%lu window=%p object=%ld child=%ld event_thread=%lu window_thread=%lu process=%lu class=[%ls] time=%lu\n",
					Kind, Window, Object, Child, EventThread, Tid, Pid, Class, Time);
				if (Pid != S->Process || Tid != S->Thread || EventThread != S->Thread || !Length || std::wstring_view(Class) != L"#32768")
					throw std::runtime_error("Native menu event identity mismatch.");
				{
					std::lock_guard Lock(S->Mutex);
					if (S->EventCount == S->EventWindows.size())
						S->Overflow = true;
					else
						S->EventWindows[S->EventCount++] = Window;
				}
				S->Enqueue({ Window, Object, Child, false });
			}
			catch (...)
			{
				std::lock_guard Lock(S->Mutex);
				S->EventError = std::current_exception();
				SetEvent(S->Ready);
			}
		}

		template<class P>
		void Wait(P Predicate)
		{
			const auto Deadline = GetTickCount64() + 10000;
			for (;;)
			{
				{
					std::lock_guard Lock(Mutex);
					if (EventError)
						std::rethrow_exception(EventError);
					if (Overflow)
						throw std::runtime_error("Native menu event queue bound.");
					if (Predicate())
						return;
					ResetEvent(Ready);
				}
				const auto Now = GetTickCount64();
				if (Now >= Deadline)
					throw std::runtime_error("Native menu client ten-second deadline.");
				const auto Result = WaitWithTestMessages(Ready, static_cast<DWORD>(Deadline - Now));
				if (Result != WAIT_OBJECT_0 && Result != WAIT_OBJECT_0 + 1)
					throw std::runtime_error("Native menu client request wait failed.");
			}
		}

		void Run() noexcept
		{
			bool Com = false;
			try
			{
				if (!SetThreadDesktop(GetThreadDesktop(Thread)))
					throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Menu client desktop");
				Require(CoInitializeEx(nullptr, COINIT_MULTITHREADED), "MTA initialize");
				Com = true;
				ComPtr<IUIAutomation> Ui;
				Require(CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Ui)), "UIA create");
				{
					std::lock_guard Lock(Mutex);
					Initialized = true;
					SetEvent(Ready);
				}
				for (;;)
				{
					TRequest Request;
					std::size_t Index = 0;
					{
						std::unique_lock Lock(Mutex);
						if (Stop)
							break;
						if (Read == Requested)
						{
							Lock.unlock();
							WaitForSingleObject(Wake, INFINITE);
							continue;
						}
						Index = Read++;
						Request = Requests[Index];
					}
					TResult Result;
					try
					{
						Result.View = Query(*Ui.Get(), Request);
					}
					catch (...)
					{
						Result.Error = std::current_exception();
					}
					{
						std::lock_guard Lock(Mutex);
						Results[Index] = std::move(Result);
						++Completed;
						SetEvent(Ready);
					}
				}
			}
			catch (...)
			{
				std::lock_guard Lock(Mutex);
				InitializationError = std::current_exception();
				Initialized = true;
				SetEvent(Ready);
			}
			if (Com)
				CoUninitialize();
			SetEvent(Finished);
		}

		void Close() noexcept
		{
			if (Hook)
			{
				CHECK(UnhookWinEvent(Hook));
				Hook = nullptr;
				Active = nullptr;
			}
			if (Worker.joinable())
			{
				{
					std::lock_guard Lock(Mutex);
					Stop = true;
				}
				SetEvent(Wake);
				const auto Deadline = GetTickCount64() + 10000;
				while (WaitForSingleObject(Finished, 0) != WAIT_OBJECT_0)
				{
					const auto Now = GetTickCount64();
					if (Now >= Deadline)
					{
						std::fputs("NATIVE_MENU_CLIENT_CLOSE_TIMEOUT\n", stderr);
						ExitProcess(3);
					}
					const auto Result = WaitWithTestMessages(Finished, static_cast<DWORD>(Deadline - Now));
					if (Result != WAIT_OBJECT_0 && Result != WAIT_OBJECT_0 + 1)
					{
						std::fputs("NATIVE_MENU_CLIENT_CLOSE_WAIT_FAILED", stderr);
						ExitProcess(3);
					}
				}
				Worker.join();
			}
			if (Wake)
			{
				CloseHandle(Wake);
				Wake = nullptr;
			}
			if (Ready)
			{
				CloseHandle(Ready);
				Ready = nullptr;
			}
			if (Finished)
			{
				CloseHandle(Finished);
				Finished = nullptr;
			}
		}

	public:
		explicit TNativeMenuAccessibleClient(bool Listen = true)
		{
			try
			{
				if (!Wake || !Ready || !Finished)
					throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Native menu client event");
				Worker = std::thread(
					[this]
					{
						Run();
					});
				Wait(
					[&]
					{
						return Initialized;
					});
				if (InitializationError)
					std::rethrow_exception(InitializationError);
				if (Listen)
				{
					if (Active)
						throw std::logic_error("Native menu client already installed on this thread.");
					Active = this;
					Hook = SetWinEventHook(
						EVENT_SYSTEM_MENUPOPUPSTART, EVENT_SYSTEM_MENUPOPUPSTART, nullptr, Event, Process, Thread, WINEVENT_OUTOFCONTEXT);
					if (!Hook)
					{
						Active = nullptr;
						throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Native menu WinEvent registration");
					}
				}
			}
			catch (...)
			{
				Close();
				throw;
			}
		}

		~TNativeMenuAccessibleClient()
		{
			Close();
		}

		TNativeMenuAccessibleView Next()
		{
			Wait(
				[&]
				{
					return Completed > Consumed;
				});
			TResult Result;
			{
				std::lock_guard Lock(Mutex);
				Result = std::move(Results[Consumed++]);
			}
			if (Result.Error)
				std::rethrow_exception(Result.Error);
			return std::move(*Result.View);
		}

		TNativeMenuAccessibleView Revisit(HWND EventWindow)
		{
			TRequest Request;
			bool Found = false;
			{
				std::lock_guard Lock(Mutex);
				for (std::size_t I = 0; I < EventCount; ++I)
					Found = Found || EventWindows[I] == EventWindow;
				if (Found)
					for (std::size_t I = 0; I < Requested; ++I)
						if (Requests[I].Window == EventWindow && !Requests[I].Bar)
						{
							Request = Requests[I];
							break;
						}
			}
			if (!Found)
				throw std::logic_error("Menu revisit requires this client's retained WinEvent window.");
			Enqueue(Request);
			return Next();
		}

		void CheckCount(std::size_t Expected, std::optional<std::size_t> ExpectedEvents = {})
		{
			std::lock_guard Lock(Mutex);
			CHECK(!Overflow && !EventError && Requested == Expected && Completed == Expected && Consumed == Expected &&
				EventCount == ExpectedEvents.value_or(Expected));
		}

		static TNativeMenuAccessibleView Bar(HWND Window)
		{
			TNativeMenuAccessibleClient Client(false);
			Client.Enqueue({ Window, OBJID_MENU, CHILDID_SELF, true });
			auto View = Client.Next();
			Client.CheckCount(1, 0);
			return View;
		}
	};
}

namespace DclTests
{
	inline void CheckNativeMenuAccessibleCommand(const TNativeMenuAccessibleView& View, std::size_t Index, std::wstring_view Name,
		std::wstring_view Description, std::wstring_view Accelerator, DWORD Role = ROLE_SYSTEM_MENUITEM)
	{
		CHECK(Index < View.Items.size());
		if (Index >= View.Items.size())
			throw TScenarioFailure{};
		const auto& R = View.Items[Index];
		CHECK(R.Name == Name && R.LegacyName == Name && R.Description == Description && R.LegacyDescription == Description &&
			R.Accelerator == Accelerator && R.Role == Role);
	}

	inline void CheckNativeMenuAccessibleHeading(const TNativeMenuAccessibleView& View, std::size_t Index, std::wstring_view Name)
	{
		CHECK(Index < View.Items.size());
		if (Index >= View.Items.size())
			throw TScenarioFailure{};
		const auto& R = View.Items[Index];
		CHECK(R.Name == Name && R.LegacyName == Name && R.Description.empty() && R.LegacyDescription.empty() && R.Role == ROLE_SYSTEM_MENUITEM &&
			R.Type == UIA_MenuItemControlTypeId);
	}
}
