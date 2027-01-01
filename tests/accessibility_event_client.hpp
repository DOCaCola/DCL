#pragma once
#include <dcl/accessibility.hpp>
#include <windows.h>
#include <ole2.h>
#include <UIAutomation.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstdio>
#include <memory>
#include <mutex>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include "test_message_wait.hpp"

namespace DclTests
{
	using Dcl::TAccessiblePartId;

	struct TAccessibleClientShutdown
	{
		bool Joined = false, ComUninitialized = false;
	};

	struct TAccessibleClientEvent
	{
		enum class TKind
		{
			Property,
			Automation,
			Structure
		};
		TKind Kind;
		int Id = 0;
		std::vector<int> Runtime;
		std::wstring Text;
		double Number = 0;
		VARTYPE Type = VT_EMPTY;
		HRESULT Code = S_OK;
		std::uint64_t Arrived = 0;
		std::int64_t EntryCounter = 0;
		HRESULT ProcessCode = E_PENDING;
		DWORD ProcessId = 0;
		DWORD CallbackThread = 0;
		const void* Handler = nullptr;
		int RequestedId = 0;
		TreeScope Scope = TreeScope_None;
		std::vector<int> RegisteredRuntime;
		std::vector<double> Numbers;
	};

	inline std::vector<int> AccessibleClientRuntime(SAFEARRAY* Array)
	{
		if (!Array)
			throw std::runtime_error("Client runtime identity missing.");
		LONG First = 0, Last = -1;
		if (FAILED(SafeArrayGetLBound(Array, 1, &First)) || FAILED(SafeArrayGetUBound(Array, 1, &Last)))
			throw std::runtime_error("Client runtime identity bounds failed.");
		std::vector<int> Result;
		for (LONG I = First; I <= Last; ++I)
		{
			int Value = 0;
			if (FAILED(SafeArrayGetElement(Array, &I, &Value)))
				throw std::runtime_error("Client runtime identity element failed.");
			Result.push_back(Value);
		}
		return Result;
	}

	inline TAccessiblePartId AccessibleClientPart(const std::vector<int>& Runtime)
	{
		return Runtime.size() >= 5 ? std::uint64_t{ std::bit_cast<std::uint32_t>(Runtime[Runtime.size() - 2]) } |
				(std::uint64_t{ std::bit_cast<std::uint32_t>(Runtime.back()) } << 32)
								   : 0;
	}

	struct TAccessibleClientEventState
	{
		struct TFocusSender
		{
			std::vector<int> Runtime;
			Microsoft::WRL::ComPtr<IUIAutomationElement> Element;
		};

		std::mutex Mutex;
		std::vector<TAccessibleClientEvent> Events;
		std::vector<TFocusSender> FocusSenders;
		HANDLE Changed = CreateEventW(nullptr, FALSE, FALSE, nullptr);

		~TAccessibleClientEventState()
		{
			CloseHandle(Changed);
		}
	};

	class TAccessibleClientEventHandler final
		: public IUIAutomationPropertyChangedEventHandler
		, public IUIAutomationEventHandler
		, public IUIAutomationStructureChangedEventHandler
		, public IUIAutomationFocusChangedEventHandler
	{
	public:
		TAccessibleClientEventHandler(
			std::shared_ptr<TAccessibleClientEventState> State, int RequestedId, TreeScope Scope, const std::vector<int>& RegisteredRuntime)
			: State_(std::move(State))
			, RequestedId_(RequestedId)
			, Scope_(Scope)
			, RegisteredRuntime_(RegisteredRuntime)
		{
		}

		void TraceRegistration() const
		{
			std::printf("ACCESSIBILITY_CLIENT_REGISTRATION handler=%p requested=%d scope=%d element_runtime=", static_cast<const void*>(this),
				RequestedId_, static_cast<int>(Scope_));
			for (const auto N : RegisteredRuntime_)
				std::printf("%d,", N);
			std::puts("");
		}

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID Id, void** Out) override
		{
			if (!Out)
				return E_POINTER;
			*Out = nullptr;
			if (Id == IID_IUnknown || Id == __uuidof(IUIAutomationPropertyChangedEventHandler))
				*Out = static_cast<IUIAutomationPropertyChangedEventHandler*>(this);
			else if (Id == __uuidof(IUIAutomationEventHandler))
				*Out = static_cast<IUIAutomationEventHandler*>(this);
			else if (Id == __uuidof(IUIAutomationStructureChangedEventHandler))
				*Out = static_cast<IUIAutomationStructureChangedEventHandler*>(this);
			else if (Id == __uuidof(IUIAutomationFocusChangedEventHandler))
				*Out = static_cast<IUIAutomationFocusChangedEventHandler*>(this);
			else
				return E_NOINTERFACE;
			AddRef();
			return S_OK;
		}

		ULONG STDMETHODCALLTYPE AddRef() override
		{
			return ++References_;
		}

		ULONG STDMETHODCALLTYPE Release() override
		{
			const auto N = --References_;
			if (!N)
				delete this;
			return N;
		}

		HRESULT STDMETHODCALLTYPE HandlePropertyChangedEvent(IUIAutomationElement* Sender, PROPERTYID Id, VARIANT Value) override
		{
			return Record(Sender, { TAccessibleClientEvent::TKind::Property, Id }, &Value);
		}

		HRESULT STDMETHODCALLTYPE HandleAutomationEvent(IUIAutomationElement* Sender, EVENTID Id) override
		{
			return Record(Sender, { TAccessibleClientEvent::TKind::Automation, Id });
		}

		HRESULT STDMETHODCALLTYPE HandleFocusChangedEvent(IUIAutomationElement* Sender) override
		{
			LARGE_INTEGER Entry{};
			QueryPerformanceCounter(&Entry);
			return Record(Sender, { TAccessibleClientEvent::TKind::Automation, UIA_AutomationFocusChangedEventId }, nullptr, Entry.QuadPart);
		}

		HRESULT STDMETHODCALLTYPE HandleStructureChangedEvent(IUIAutomationElement* Sender, StructureChangeType Type, SAFEARRAY*) override
		{
			return Record(Sender, { TAccessibleClientEvent::TKind::Structure, static_cast<int>(Type) });
		}

	private:
		HRESULT Record(IUIAutomationElement* Sender, TAccessibleClientEvent E, const VARIANT* Value = nullptr, std::int64_t EntryCounter = 0) noexcept
		{
			try
			{
				E.EntryCounter = EntryCounter;
				E.Arrived = GetTickCount64();
				E.CallbackThread = GetCurrentThreadId();
				E.Handler = this;
				E.RequestedId = RequestedId_;
				E.Scope = Scope_;
				E.RegisteredRuntime = RegisteredRuntime_;
				VARIANT Identity{};
				E.Code = Sender->GetCachedPropertyValue(UIA_RuntimeIdPropertyId, &Identity);
				if (SUCCEEDED(E.Code))
				{
					if (Identity.vt == (VT_ARRAY | VT_I4))
						E.Runtime = AccessibleClientRuntime(Identity.parray);
					else
						E.Code = E_UNEXPECTED;
				}
				VariantClear(&Identity);
				if (E.Id == UIA_AutomationFocusChangedEventId)
				{
					VARIANT Process{};
					E.ProcessCode = Sender->GetCachedPropertyValue(UIA_ProcessIdPropertyId, &Process);
					if (SUCCEEDED(E.ProcessCode) && Process.vt == VT_I4)
						E.ProcessId = static_cast<DWORD>(Process.lVal);
					else if (SUCCEEDED(E.ProcessCode))
						E.ProcessCode = E_UNEXPECTED;
					VariantClear(&Process);
				}
				if (Value)
				{
					E.Type = Value->vt;
					if (Value->vt == VT_BSTR)
						E.Text.assign(Value->bstrVal, SysStringLen(Value->bstrVal));
					if (Value->vt == VT_R8)
						E.Number = Value->dblVal;
					if (Value->vt == VT_I4)
						E.Number = Value->lVal;
					if (Value->vt == VT_BOOL)
						E.Number = Value->boolVal != VARIANT_FALSE;
					if (Value->vt == (VT_ARRAY | VT_R8))
					{
						LONG First = 0, Last = -1;
						if (FAILED(SafeArrayGetLBound(Value->parray, 1, &First)) || FAILED(SafeArrayGetUBound(Value->parray, 1, &Last)))
							throw std::runtime_error("Client numeric property bounds failed.");
						for (LONG I = First; I <= Last; ++I)
						{
							double N = 0;
							if (FAILED(SafeArrayGetElement(Value->parray, &I, &N)))
								throw std::runtime_error("Client numeric property element failed.");
							E.Numbers.push_back(N);
						}
					}
				}
				{
					std::lock_guard Lock(State_->Mutex);
					if (E.Kind == TAccessibleClientEvent::TKind::Automation && E.Id == UIA_AutomationFocusChangedEventId && SUCCEEDED(E.Code))
						State_->FocusSenders.push_back({ E.Runtime, Sender });
					State_->Events.push_back(std::move(E));
				}
				SetEvent(State_->Changed);
				return S_OK;
			}
			catch (...)
			{
				return E_FAIL;
			}
		}

		std::atomic<ULONG> References_{ 1 };
		std::shared_ptr<TAccessibleClientEventState> State_;
		const int RequestedId_;
		const TreeScope Scope_;
		const std::vector<int> RegisteredRuntime_;
	};

	class TAccessibilityEventClient
	{
	public:
		enum class TFocusPolicy
		{
			Automatic,
			Preserve
		};

		explicit TAccessibilityEventClient(HWND Window, bool FocusEvents = false, TAccessibleClientShutdown* Shutdown = nullptr,
			std::span<const EVENTID> AdditionalEvents = {}, std::span<const PROPERTYID> AdditionalProperties = {},
			TFocusPolicy FocusPolicy = TFocusPolicy::Automatic)
			: Window_(Window)
			, FocusEvents_(FocusEvents)
			, Shutdown_(Shutdown)
			, FocusPolicy_(FocusPolicy)
			, AdditionalEvents_(AdditionalEvents.begin(), AdditionalEvents.end())
			, AdditionalProperties_(AdditionalProperties.begin(), AdditionalProperties.end())
			, Worker_(
				  [this]
				  {
					  Run();
				  })
		{
			Phase(1);
		}

		~TAccessibilityEventClient()
		{
			Close();
		}

		void Close()
		{
			if (!Worker_.joinable())
				return;
			Phase(3);
			Worker_.join();
			if (Shutdown_)
				Shutdown_->Joined = true;
			CloseHandle(Request_);
			CloseHandle(Done_);
		}

		HRESULT Code = E_PENDING;

		void PrintLastPhase(const char* Boundary) const
		{
			const auto& E = LastPhase_;
			std::printf(
				"ACCESSIBILITY_CLIENT_PHASE_FAILURE boundary=%s instance=%p request=%u request_thread=%lu worker=%u worker_thread=%lu phase_hr=%08lx walker_hr=%08lx walker=%p child_hr=%08lx child=%p runtime_hr=%08lx array=%p dimensions=%u low_hr=%08lx low=%ld high_hr=%08lx high=%ld decoded=%zu completed=%zu root_count=%zu target_count=%zu\n",
				Boundary, this, RequestedCommand_, RequestThread_, E.Command, E.Thread, static_cast<unsigned long>(Code),
				static_cast<unsigned long>(E.WalkerCode), E.Walker, static_cast<unsigned long>(E.ChildCode), E.Child,
				static_cast<unsigned long>(E.RuntimeCode), E.Array, E.Dimensions, static_cast<unsigned long>(E.LowCode), E.Low,
				static_cast<unsigned long>(E.HighCode), E.High, E.Decoded, E.Completed, RootRuntime.size(), TargetRuntime_.size());
		}

		double RangeValue = 0, RangeMinimum = 0, RangeMaximum = 0, RangeSmallChange = 0, RangeLargeChange = 0;
		BOOL RangeReadOnly = FALSE, ValueReadOnly = FALSE, KeyboardFocusable = TRUE;
		std::wstring ValueText;

		void ReadRange()
		{
			Phase(9);
		}

		void SetRange(double Value)
		{
			RangeRequest_ = Value;
			Phase(10);
		}

		void InvokeRoot()
		{
			Phase(11);
		}

		void ReadValue()
		{
			Phase(12);
		}

		void ReadFocusability()
		{
			KeyboardFocusable = TRUE;
			Phase(13);
		}

		std::vector<int> RootRuntime;
		std::vector<std::wstring> SelectedNames;
		std::vector<std::vector<int>> SelectedIds;

		void Selection()
		{
			Phase(2);
		}

		std::vector<int> WindowRuntime(HWND Window)
		{
			TargetWindow_ = Window;
			Phase(4);
			return TargetRuntime_;
		}

		std::vector<int> FirstChildRuntime(unsigned Depth = 1)
		{
			TargetDepth_ = Depth;
			TargetSibling_ = 0;
			Phase(6);
			return TargetRuntime_;
		}

		std::vector<int> ChildRuntime(unsigned Index)
		{
			TargetDepth_ = 1;
			TargetSibling_ = Index;
			Phase(6);
			return TargetRuntime_;
		}

		ExpandCollapseState Expansion = ExpandCollapseState_LeafNode;

		void FirstChildExpansion(unsigned Request = 0)
		{
			ExpansionRequest_ = Request;
			Phase(8);
		}

		std::vector<int> SelectedEditorRuntime()
		{
			Phase(7);
			return TargetRuntime_;
		}

		BOOL CurrentFocus = FALSE, PreviousFocus = FALSE;
		HRESULT CurrentFocusCode = E_PENDING, PreviousFocusCode = E_PENDING;
		bool PreviousFocusRead = false;

		void FocusState(const std::vector<int>& Runtime)
		{
			FocusRuntime_ = Runtime;
			Phase(5);
		}

		std::vector<TAccessibleClientEvent> Events() const
		{
			std::lock_guard Lock(State_->Mutex);
			return State_->Events;
		}

		void Trace(const char* Phase) const
		{
			const auto Values = Events();
			std::printf("ACCESSIBILITY_CLIENT_EVENTS phase=%s count=%zu\n", Phase, Values.size());
			for (const auto& E : Values)
			{
				const auto Part = AccessibleClientPart(E.Runtime);
				std::printf("ACCESSIBILITY_CLIENT_EVENT phase=%s kind=%d id=%d part=%llu hr=%08lx arrived=%llu runtime=", Phase,
					static_cast<int>(E.Kind), E.Id, static_cast<unsigned long long>(Part), static_cast<unsigned long>(E.Code),
					static_cast<unsigned long long>(E.Arrived));
				for (const auto N : E.Runtime)
					std::printf("%d,", N);
				std::printf(" handler=%p requested=%d scope=%d thread=%lu registered_runtime=", E.Handler, E.RequestedId, static_cast<int>(E.Scope),
					E.CallbackThread);
				for (const auto N : E.RegisteredRuntime)
					std::printf("%d,", N);
				std::puts("");
			}
		}

		template<class F>
		void Wait(F Predicate)
		{
			const auto Start = GetTickCount64();
			while (!Predicate(Events()))
			{
				if (GetTickCount64() - Start > 10000)
				{
					std::fprintf(stderr, "ACCESSIBILITY_EVENT_WAIT_TIMEOUT queue_status=%08lx\n", GetQueueStatus(QS_ALLINPUT));
					Trace("timeout");
					throw std::runtime_error("Expected subscribed accessibility event missing.");
				}
				Pump(State_->Changed);
			}
		}

	private:
		static void Pump(HANDLE Event)
		{
			const auto W = WaitWithTestMessages(Event, 50);
			if (W != WAIT_OBJECT_0 + 1 && W != WAIT_OBJECT_0 && W != WAIT_TIMEOUT)
				throw std::runtime_error("Accessibility client wait failed.");
		}

		void Phase(unsigned Command)
		{
			RequestedCommand_ = Command;
			RequestThread_ = GetCurrentThreadId();
			ResetEvent(Done_);
			Command_.store(Command, std::memory_order_release);
			SetEvent(Request_);
			const auto Start = GetTickCount64();
			while (WaitForSingleObject(Done_, 0) != WAIT_OBJECT_0)
			{
				if (GetTickCount64() - Start > 10000)
				{
					std::fprintf(stderr, "ACCESSIBILITY_EVENT_PHASE_TIMEOUT command=%u queue_status=%08lx\n", Command, GetQueueStatus(QS_ALLINPUT));
					std::terminate();
				}
				Pump(Done_);
			}
		}

		void Run() noexcept
		{
			using Microsoft::WRL::ComPtr;
			// Focus subscriptions are desktop-wide. Join the fixture's desktop before UI Automation enumerates providers.
			const auto Desktop = GetThreadDesktop(GetWindowThreadProcessId(Window_, nullptr));
			const auto Initialized =
				Desktop && SetThreadDesktop(Desktop) ? CoInitializeEx(nullptr, COINIT_MULTITHREADED) : HRESULT_FROM_WIN32(GetLastError());
			{
				ComPtr<IUIAutomation> Automation;
				ComPtr<IUIAutomationElement> Element;
				ComPtr<IUIAutomationElement> PreviousFocused;
				ComPtr<IUIAutomationRangeValuePattern> HeldRange;
				ComPtr<IUIAutomationValuePattern> HeldValue;
				ComPtr<IUIAutomationInvokePattern> HeldInvoke;
				std::vector<int> PreviousRuntime;
				ComPtr<IUIAutomationCacheRequest> Cache;
				std::vector<ComPtr<TAccessibleClientEventHandler>> Handlers;
				std::vector<int> RegisteredRuntime;
				const auto NewHandler = [&](int Id, TreeScope Scope)
				{
					ComPtr<TAccessibleClientEventHandler> Handler;
					Handler.Attach(new TAccessibleClientEventHandler(State_, Id, Scope, RegisteredRuntime));
					Handlers.push_back(Handler);
					return Handler;
				};
				const auto Created = [&]() -> HRESULT
				{
					if (FAILED(Initialized))
						return Initialized;
					if (FocusPolicy_ == TFocusPolicy::Automatic)
						return CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Automation));
					ComPtr<IUIAutomation2> Configured;
					auto Result = CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Configured));
					BOOL Before = TRUE, After = TRUE;
					if (SUCCEEDED(Result))
						Result = Configured->get_AutoSetFocus(&Before);
					const auto ReadBefore = Result;
					if (SUCCEEDED(Result))
						Result = Configured->put_AutoSetFocus(FALSE);
					const auto Write = Result;
					if (SUCCEEDED(Result))
						Result = Configured->get_AutoSetFocus(&After);
					const auto ReadAfter = Result;
					if (SUCCEEDED(Result) && (ReadBefore != S_OK || Write != S_OK || ReadAfter != S_OK || After != FALSE))
						Result = E_UNEXPECTED;
					if (SUCCEEDED(Result))
						Result = Configured.As(&Automation);
					std::printf(
						"ACCESSIBILITY_CLIENT_FOCUS_POLICY policy=preserve before_hr=%08lx before=%d put_hr=%08lx after_hr=%08lx after=%d required_interface=IUIAutomation2 result=%08lx%c",
						static_cast<unsigned long>(ReadBefore), Before, static_cast<unsigned long>(Write), static_cast<unsigned long>(ReadAfter),
						After, static_cast<unsigned long>(Result), 10);
					return Result;
				}();
				for (;;)
				{
					WaitForSingleObject(Request_, INFINITE);
					const auto Command = Command_.load(std::memory_order_acquire);
					LastPhase_ = {};
					LastPhase_.Command = Command;
					LastPhase_.Thread = GetCurrentThreadId();
					if (Command == 3)
					{
						if (Automation)
							Code = Automation->RemoveAllEventHandlers();
						{
							std::lock_guard Lock(State_->Mutex);
							State_->FocusSenders.clear();
						}
						PreviousFocused.Reset();
						Handlers.clear();
						HeldRange.Reset();
						HeldValue.Reset();
						HeldInvoke.Reset();
						Cache.Reset();
						Element.Reset();
						Automation.Reset();
						SetEvent(Done_);
						break;
					}
					Code = Created;
					if (SUCCEEDED(Code) && Command == 1)
					{
						Code = Automation->ElementFromHandle(Window_, &Element);
						if (SUCCEEDED(Code))
							Code = Automation->CreateCacheRequest(&Cache);
						if (SUCCEEDED(Code))
							Code = Cache->AddProperty(UIA_RuntimeIdPropertyId);
						if (SUCCEEDED(Code) && FocusEvents_)
							Code = Cache->AddProperty(UIA_ProcessIdPropertyId);
						if (SUCCEEDED(Code))
						{
							SAFEARRAY* Runtime = nullptr;
							const auto RuntimeCode = Element->GetRuntimeId(&Runtime);
							if (SUCCEEDED(RuntimeCode))
								RootRuntime = RegisteredRuntime = AccessibleClientRuntime(Runtime);
							if (Runtime)
								SafeArrayDestroy(Runtime);
							std::printf("ACCESSIBILITY_CLIENT_REGISTRATION_ELEMENT hr=%08lx\n", static_cast<unsigned long>(RuntimeCode));
							constexpr std::array<EVENTID, 3> Ids{ UIA_SelectionItem_ElementSelectedEventId,
								UIA_SelectionItem_ElementAddedToSelectionEventId, UIA_SelectionItem_ElementRemovedFromSelectionEventId };
							for (const auto Id : Ids)
								if (SUCCEEDED(Code))
								{
									auto Handler = NewHandler(Id, TreeScope_Subtree);
									Code = Automation->AddAutomationEventHandler(Id, Element.Get(), TreeScope_Subtree, Cache.Get(), Handler.Get());
								}
							for (const auto Id : AdditionalEvents_)
								if (SUCCEEDED(Code))
								{
									auto Handler = NewHandler(Id, TreeScope_Subtree);
									Code = Automation->AddAutomationEventHandler(Id, Element.Get(), TreeScope_Subtree, Cache.Get(), Handler.Get());
								}
						}
						if (SUCCEEDED(Code) && FocusEvents_)
						{
							auto Handler = NewHandler(UIA_AutomationFocusChangedEventId, TreeScope_None);
							Code = Automation->AddFocusChangedEventHandler(Cache.Get(), Handler.Get());
						}
						if (SUCCEEDED(Code))
						{
							auto Handler = NewHandler(UIA_StructureChangedEventId, TreeScope_Subtree);
							Code = Automation->AddStructureChangedEventHandler(Element.Get(), TreeScope_Subtree, Cache.Get(), Handler.Get());
						}
						const std::array<PROPERTYID, 5> BaseProperties{ UIA_NamePropertyId, UIA_FullDescriptionPropertyId,
							UIA_ScrollVerticalScrollPercentPropertyId, UIA_ScrollVerticalViewSizePropertyId,
							UIA_ScrollVerticallyScrollablePropertyId };
						std::vector<PROPERTYID> Properties(BaseProperties.begin(), BaseProperties.end());
						Properties.insert(Properties.end(), AdditionalProperties_.begin(), AdditionalProperties_.end());
						if (SUCCEEDED(Code))
						{
							auto Handler = NewHandler(UIA_AutomationPropertyChangedEventId, TreeScope_Subtree);
							Code = Automation->AddPropertyChangedEventHandlerNativeArray(
								Element.Get(), TreeScope_Subtree, Cache.Get(), Handler.Get(), Properties.data(), static_cast<int>(Properties.size()));
						}
						for (const auto& Handler : Handlers)
							Handler->TraceRegistration();
						std::printf("ACCESSIBILITY_CLIENT_REGISTERED_PROPERTIES ids=");
						for (const auto Id : Properties)
							std::printf("%d,", Id);
						std::puts("");
					}
					if (SUCCEEDED(Code) && Command == 2 && Element)
					{
						SelectedNames.clear();
						SelectedIds.clear();
						ComPtr<IUIAutomationSelectionPattern> Selection;
						Code = Element->GetCurrentPatternAs(UIA_SelectionPatternId, IID_PPV_ARGS(&Selection));
						if (SUCCEEDED(Code) && !Selection)
							Code = E_NOINTERFACE;
						ComPtr<IUIAutomationElementArray> Items;
						int Count = 0;
						if (SUCCEEDED(Code))
							Code = Selection->GetCurrentSelection(&Items);
						if (SUCCEEDED(Code))
							Code = Items ? Items->get_Length(&Count) : E_POINTER;
						for (int I = 0; I < Count && SUCCEEDED(Code); ++I)
						{
							ComPtr<IUIAutomationElement> Item;
							Code = Items->GetElement(I, &Item);
							if (SUCCEEDED(Code) && !Item)
								Code = E_POINTER;
							BSTR Name = nullptr;
							SAFEARRAY* Id = nullptr;
							if (SUCCEEDED(Code))
								Code = Item->get_CurrentName(&Name);
							if (SUCCEEDED(Code))
								Code = Item->GetRuntimeId(&Id);
							if (SUCCEEDED(Code))
							{
								SelectedNames.emplace_back(Name, SysStringLen(Name));
								SelectedIds.push_back(AccessibleClientRuntime(Id));
							}
							SysFreeString(Name);
							if (Id)
								SafeArrayDestroy(Id);
						}
					}
					if (SUCCEEDED(Code) && Command == 4)
					{
						TargetRuntime_.clear();
						ComPtr<IUIAutomationElement> Target;
						Code = Automation->ElementFromHandle(TargetWindow_, &Target);
						SAFEARRAY* Runtime = nullptr;
						if (SUCCEEDED(Code))
							Code = Target->GetRuntimeId(&Runtime);
						if (SUCCEEDED(Code))
							TargetRuntime_ = AccessibleClientRuntime(Runtime);
						if (Runtime)
							SafeArrayDestroy(Runtime);
					}
					if (SUCCEEDED(Code) && Command == 5)
					{
						CurrentFocus = FALSE;
						PreviousFocus = FALSE;
						PreviousFocusRead = false;
						CurrentFocusCode = E_PENDING;
						PreviousFocusCode = E_PENDING;
						ComPtr<IUIAutomationElement> Focused;
						{
							std::lock_guard Lock(State_->Mutex);
							for (auto I = State_->FocusSenders.rbegin(); I != State_->FocusSenders.rend(); ++I)
								if (I->Runtime == FocusRuntime_)
								{
									Focused = I->Element;
									break;
								}
						}
						Code = CurrentFocusCode = Focused ? Focused->get_CurrentHasKeyboardFocus(&CurrentFocus) : E_UNEXPECTED;
						const auto SameRoot = [&](const auto& Runtime)
						{
							return Runtime.size() >= RootRuntime.size() && std::equal(RootRuntime.begin(), RootRuntime.end(), Runtime.begin());
						};
						if (SUCCEEDED(Code) && PreviousFocused && PreviousRuntime != FocusRuntime_ && SameRoot(PreviousRuntime) &&
							SameRoot(FocusRuntime_))
						{
							PreviousFocusRead = true;
							Code = PreviousFocusCode = PreviousFocused->get_CurrentHasKeyboardFocus(&PreviousFocus);
						}
						if (SUCCEEDED(CurrentFocusCode))
						{
							PreviousFocused = Focused;
							PreviousRuntime = FocusRuntime_;
						}
					}
					if (SUCCEEDED(Code) && Command == 6)
					{
						TargetRuntime_.clear();
						ComPtr<IUIAutomationTreeWalker> Walker;
						ComPtr<IUIAutomationElement> Child;
						Code = Automation->get_RawViewWalker(&Walker);
						LastPhase_.WalkerCode = Code;
						LastPhase_.Walker = Walker.Get();
						Child = Element;
						for (unsigned I = 0; I < TargetDepth_ && SUCCEEDED(Code); ++I)
						{
							ComPtr<IUIAutomationElement> Next;
							Code = Walker->GetFirstChildElement(Child.Get(), &Next);
							LastPhase_.ChildCode = Code;
							LastPhase_.Child = Next.Get();
							if (SUCCEEDED(Code) && !Next)
								Code = E_UNEXPECTED;
							Child = std::move(Next);
						}
						for (unsigned I = 0; I < TargetSibling_ && SUCCEEDED(Code); ++I)
						{
							ComPtr<IUIAutomationElement> Next;
							Code = Walker->GetNextSiblingElement(Child.Get(), &Next);
							if (SUCCEEDED(Code) && !Next)
								Code = E_UNEXPECTED;
							Child = std::move(Next);
						}
						SAFEARRAY* Runtime = nullptr;
						if (SUCCEEDED(Code))
							Code = Child->GetRuntimeId(&Runtime);
						LastPhase_.RuntimeCode = Code;
						LastPhase_.Array = Runtime;
						if (Runtime)
						{
							LastPhase_.Dimensions = SafeArrayGetDim(Runtime);
							LastPhase_.LowCode = SafeArrayGetLBound(Runtime, 1, &LastPhase_.Low);
							LastPhase_.HighCode = SafeArrayGetUBound(Runtime, 1, &LastPhase_.High);
						}
						if (SUCCEEDED(Code))
							TargetRuntime_ = AccessibleClientRuntime(Runtime);
						LastPhase_.Decoded = TargetRuntime_.size();
						if (Runtime)
							SafeArrayDestroy(Runtime);
					}
					if (SUCCEEDED(Code) && Command == 7)
					{
						TargetRuntime_.clear();
						ComPtr<IUIAutomationSelectionPattern> Selection;
						ComPtr<IUIAutomationElementArray> Items;
						ComPtr<IUIAutomationElement> Row, Editor;
						ComPtr<IUIAutomationTreeWalker> Walker;
						Code = Element->GetCurrentPatternAs(UIA_SelectionPatternId, IID_PPV_ARGS(&Selection));
						if (SUCCEEDED(Code))
							Code = Selection->GetCurrentSelection(&Items);
						if (SUCCEEDED(Code))
							Code = Items->GetElement(0, &Row);
						if (SUCCEEDED(Code))
							Code = Automation->get_RawViewWalker(&Walker);
						if (SUCCEEDED(Code))
							Code = Walker->GetFirstChildElement(Row.Get(), &Editor);
						if (SUCCEEDED(Code) && !Editor)
							Code = E_POINTER;
						SAFEARRAY* Runtime = nullptr;
						if (SUCCEEDED(Code))
							Code = Editor->GetRuntimeId(&Runtime);
						if (SUCCEEDED(Code))
							TargetRuntime_ = AccessibleClientRuntime(Runtime);
						if (Runtime)
							SafeArrayDestroy(Runtime);
					}
					if (SUCCEEDED(Code) && Command == 8)
					{
						ComPtr<IUIAutomationTreeWalker> Walker;
						ComPtr<IUIAutomationElement> Child;
						ComPtr<IUIAutomationExpandCollapsePattern> Pattern;
						Code = Automation->get_RawViewWalker(&Walker);
						if (SUCCEEDED(Code))
							Code = Walker->GetFirstChildElement(Element.Get(), &Child);
						if (SUCCEEDED(Code) && !Child)
							Code = E_UNEXPECTED;
						if (SUCCEEDED(Code))
							Code = Child->GetCurrentPatternAs(UIA_ExpandCollapsePatternId, IID_PPV_ARGS(&Pattern));
						if (SUCCEEDED(Code))
							Code = Pattern->get_CurrentExpandCollapseState(&Expansion);
						if (SUCCEEDED(Code) && ExpansionRequest_ == 1)
							Code = Pattern->Expand();
						if (SUCCEEDED(Code) && ExpansionRequest_ == 2)
							Code = Pattern->Collapse();
					}
					if (SUCCEEDED(Code) && (Command == 9 || Command == 10))
					{
						if (!HeldRange)
							Code = Element->GetCurrentPatternAs(UIA_RangeValuePatternId, IID_PPV_ARGS(&HeldRange));
						if (SUCCEEDED(Code) && Command == 10)
							Code = HeldRange->SetValue(RangeRequest_);
						if (SUCCEEDED(Code) && Command == 9)
						{
							Code = HeldRange->get_CurrentValue(&RangeValue);
							if (SUCCEEDED(Code))
								Code = HeldRange->get_CurrentMinimum(&RangeMinimum);
							if (SUCCEEDED(Code))
								Code = HeldRange->get_CurrentMaximum(&RangeMaximum);
							if (SUCCEEDED(Code))
								Code = HeldRange->get_CurrentSmallChange(&RangeSmallChange);
							if (SUCCEEDED(Code))
								Code = HeldRange->get_CurrentLargeChange(&RangeLargeChange);
							if (SUCCEEDED(Code))
								Code = HeldRange->get_CurrentIsReadOnly(&RangeReadOnly);
						}
					}
					if (SUCCEEDED(Code) && Command == 11)
					{
						if (!HeldInvoke)
							Code = Element->GetCurrentPatternAs(UIA_InvokePatternId, IID_PPV_ARGS(&HeldInvoke));
						if (SUCCEEDED(Code))
							Code = HeldInvoke->Invoke();
					}
					if (SUCCEEDED(Code) && Command == 12)
					{
						if (!HeldValue)
							Code = Element->GetCurrentPatternAs(UIA_ValuePatternId, IID_PPV_ARGS(&HeldValue));
						BSTR Text = nullptr;
						if (SUCCEEDED(Code))
							Code = HeldValue->get_CurrentValue(&Text);
						if (SUCCEEDED(Code))
							ValueText.assign(Text, SysStringLen(Text));
						SysFreeString(Text);
						if (SUCCEEDED(Code))
							Code = HeldValue->get_CurrentIsReadOnly(&ValueReadOnly);
					}
					if (SUCCEEDED(Code) && Command == 13)
						Code = Element->get_CurrentIsKeyboardFocusable(&KeyboardFocusable);
					LastPhase_.Completed = TargetRuntime_.size();
					SetEvent(Done_);
				}
			}
			if (SUCCEEDED(Initialized))
			{
				CoUninitialize();
				if (Shutdown_)
					Shutdown_->ComUninitialized = true;
			}
		}

		HWND Window_;

		struct TPhaseEvidence
		{
			unsigned Command = 0;
			DWORD Thread = 0;
			HRESULT WalkerCode = E_PENDING, ChildCode = E_PENDING, RuntimeCode = E_PENDING, LowCode = E_PENDING, HighCode = E_PENDING;
			const void* Walker = nullptr;
			const void* Child = nullptr;
			const void* Array = nullptr;
			UINT Dimensions = 0;
			LONG Low = 0, High = -1;
			std::size_t Decoded = 0, Completed = 0;
		} LastPhase_;

		unsigned RequestedCommand_ = 0;
		DWORD RequestThread_ = 0;
		bool FocusEvents_;
		TAccessibleClientShutdown* Shutdown_;
		const TFocusPolicy FocusPolicy_;
		HWND TargetWindow_ = nullptr;
		std::vector<int> TargetRuntime_;
		double RangeRequest_ = 0;
		unsigned TargetDepth_ = 1, TargetSibling_ = 0, ExpansionRequest_ = 0;
		std::vector<int> FocusRuntime_;
		std::vector<EVENTID> AdditionalEvents_;
		std::vector<PROPERTYID> AdditionalProperties_;
		std::shared_ptr<TAccessibleClientEventState> State_ = std::make_shared<TAccessibleClientEventState>();
		HANDLE Request_ = CreateEventW(nullptr, FALSE, FALSE, nullptr), Done_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		std::atomic<unsigned> Command_{ 0 };
		std::thread Worker_;
	};

	struct TAccessibleClientExpectedEvent
	{
		int Id = 0;
		std::vector<int> Runtime;
		bool operator==(const TAccessibleClientExpectedEvent&) const = default;
	};

	inline bool AccessibleClientSequenceMatches(const std::vector<TAccessibleClientEvent>& Arrivals, EVENTID Registration,
		const std::vector<TAccessibleClientExpectedEvent>& Server, bool Report = false,
		std::optional<TAccessibleClientEvent::TKind> ExpectedKind = {})
	{
		struct TStream
		{
			DWORD Thread;
			std::vector<TAccessibleClientExpectedEvent> Values;
		};

		std::vector<TStream> Streams;
		bool EveryArrivalRaised = true;
		const auto First = std::ranges::find_if(Arrivals,
			[&](const auto& E)
			{
				return E.RequestedId == Registration;
			});
		for (const auto& E : Arrivals)
			if (E.RequestedId == Registration)
			{
				const TAccessibleClientExpectedEvent Value{ E.Id, E.Runtime };
				const auto Kind = ExpectedKind.value_or(Registration == UIA_StructureChangedEventId ? TAccessibleClientEvent::TKind::Structure
																									: TAccessibleClientEvent::TKind::Automation);
				EveryArrivalRaised &= E.Kind == Kind && E.Code == S_OK && std::ranges::find(Server, Value) != Server.end() &&
					E.Scope == First->Scope && E.RegisteredRuntime == First->RegisteredRuntime && E.Handler == First->Handler;
				auto Stream = std::ranges::find_if(Streams,
					[&](const auto& S)
					{
						return S.Thread == E.CallbackThread;
					});
				if (Stream == Streams.end())
				{
					Streams.push_back({ E.CallbackThread, {} });
					Stream = std::prev(Streams.end());
				}
				Stream->Values.push_back(Value);
			}
		unsigned Full = 0;
		bool Ordered = true;
		for (const auto& Stream : Streams)
		{
			if (Stream.Values == Server)
			{
				++Full;
				continue;
			}
			std::size_t Next = 0;
			for (const auto& E : Stream.Values)
			{
				while (Next < Server.size() && !(Server[Next] == E))
					++Next;
				if (Next == Server.size())
				{
					Ordered = false;
					break;
				}
				++Next;
			}
		}
		// One subscription can produce duplicate deliveries. UIA can split
		// even a complete delivery across callback threads. Preserve order
		// within each stream, never infer an order between workers.
		const auto CompleteDeliveries = [&]() -> std::size_t
		{
			if (Server.empty())
				return 0;
			std::size_t Total = 0;
			for (const auto& Stream : Streams)
				Total += Stream.Values.size();
			if (Total % Server.size())
				return 0;
			const auto Copies = Total / Server.size();
			for (const auto& Expected : Server)
			{
				std::size_t Received = 0;
				for (const auto& Stream : Streams)
					Received += std::ranges::count(Stream.Values, Expected);
				if (Received != Copies * std::ranges::count(Server, Expected))
					return 0;
			}
			return Copies;
		};
		const auto Split = Full ? 0 : CompleteDeliveries();
		const bool Matches = EveryArrivalRaised && Ordered && (Server.empty() ? Streams.empty() : Full || Split);
		if (Report)
		{
			std::printf(
				"ACCESSIBILITY_CLIENT_SEQUENCE registration=%d raises=%zu streams=%zu full=%u split=%zu ordered=%d every_arrival_raised=%d matches=%d\n",
				Registration, Server.size(), Streams.size(), Full, Split, Ordered, EveryArrivalRaised, Matches);
			if (First != Arrivals.end())
			{
				std::printf("ACCESSIBILITY_CLIENT_SEQUENCE_SCOPE scope=%d element_runtime=", static_cast<int>(First->Scope));
				for (const auto N : First->RegisteredRuntime)
					std::printf("%d,", N);
				std::puts("");
			}
			const auto Print = [](const char* Label, DWORD Thread, const auto& Values)
			{
				for (std::size_t I = 0; I < Values.size(); ++I)
				{
					std::printf("ACCESSIBILITY_CLIENT_SEQUENCE_ENTRY source=%s thread=%lu index=%zu id=%d runtime=", Label, Thread, I, Values[I].Id);
					for (const auto N : Values[I].Runtime)
						std::printf("%d,", N);
					std::puts("");
				}
			};
			Print("server", 0, Server);
			for (const auto& Stream : Streams)
				Print("client", Stream.Thread, Stream.Values);
		}
		return Matches;
	}

}
