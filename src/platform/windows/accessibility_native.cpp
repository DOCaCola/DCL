#include "accessibility_native.hpp"
#include "control_access.hpp"
#include "owned_forms_access.hpp"
#include "graphic_access.hpp"
#include "scrolling_access.hpp"
#include "child_viewport.hpp"
#include "callback_failure.hpp"
#include "native_thread.hpp"
#include "../../core/accessibility_access.hpp"
#include "../../core/container_capacity.hpp"
#include <wrl/client.h>
#include <array>
#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <limits>
#include <system_error>
#include <type_traits>
#include <utility>
#include <unordered_map>
#include <unordered_set>

namespace Dcl::Detail
{
	namespace
	{
		using Microsoft::WRL::ComPtr;
		using TObservation = TNativeAccessibilityTestAccess::TObservation;
		std::atomic<TNativeAccessibilityTestAccess::TObserver> Observer{ nullptr };
		std::atomic<unsigned> LiveNativeProviders{ 0 };
		thread_local TNativeAccessibilityTestAccess::TNotificationFault NotificationFault = TNativeAccessibilityTestAccess::TNotificationFault::None;
		thread_local int NotificationFaultAfter = 0;
		thread_local HWND ProjectionFaultWindow = nullptr;
		thread_local TAccessiblePartId ProjectionFaultPart = 0;
		thread_local int ProjectionFaultAfter = 0;

		TControl* AccessibleControl(const TComponentRef<TComponent>& Owner)
		{
			auto* Component = Owner.Get();
			return Component && Component->GetClassIdentity().IsA(TControl::StaticIdentity()) ? static_cast<TControl*>(Component) : nullptr;
		}

		TWinControl* AccessibleWindow(const TComponentRef<TComponent>& Owner)
		{
			auto* Control = AccessibleControl(Owner);
			return Control ? TControlAccess::Window(*Control) : nullptr;
		}

		void FailProjectionAt(HWND Window, TAccessiblePartId Part)
		{
			if (Window != ProjectionFaultWindow || Part != ProjectionFaultPart || ProjectionFaultAfter-- > 0)
				return;
			ProjectionFaultWindow = nullptr;
			throw std::bad_alloc();
		}

		void FailNotificationAt(TNativeAccessibilityTestAccess::TNotificationFault Stage)
		{
			if (NotificationFault != Stage || NotificationFaultAfter-- > 0)
				return;
			NotificationFault = TNativeAccessibilityTestAccess::TNotificationFault::None;
			if (Stage == TNativeAccessibilityTestAccess::TNotificationFault::SnapshotRead)
				throw std::bad_alloc();
			throw std::system_error(static_cast<int>(E_FAIL), std::system_category(), "Injected accessible event raise failure");
		}

		void Observe(const TObservation& Value) noexcept
		{
			if (const auto Function = Observer.load(std::memory_order_acquire))
				Function(Value);
		}

		using TUnavailable = TNativeAccessibleUnavailable;

		struct TProtocolFailure
		{
			HRESULT Code;
		};
#ifdef DCL_RUNTIME_INSTRUMENTED
		thread_local HRESULT DisconnectionFailure = S_OK;
#endif
		thread_local unsigned AccessibleDisconnectDepth = 0;

		struct TDisconnectFrame
		{
			TDisconnectFrame()
			{
				++AccessibleDisconnectDepth;
			}

			~TDisconnectFrame()
			{
				--AccessibleDisconnectDepth;
			}
		};

		thread_local unsigned AccessibleComDepth = 0;

		struct TComFrame
		{
			std::weak_ptr<TNativeSession> Session;

			explicit TComFrame(std::weak_ptr<TNativeSession> Value)
				: Session(std::move(Value))
			{
				++AccessibleComDepth;
			}

			~TComFrame()
			{
				if (!--AccessibleComDepth)
					TNativeAccessibilityAccess::WakeCommands(Session);
			}
		};

		std::atomic<std::uint64_t> NextPresentation{ 1 };

		std::uint64_t AllocatePresentation()
		{
			auto Value = NextPresentation.load(std::memory_order_relaxed);
			do
			{
				if (Value == std::numeric_limits<std::uint64_t>::max())
					throw std::overflow_error("Accessible presentation identity exhausted.");
			}
			while (!NextPresentation.compare_exchange_weak(Value, Value + 1, std::memory_order_relaxed));
			return Value;
		}

		HRESULT AccessibleFailure(bool Msaa, bool Fragment = false) noexcept
		{
			try
			{
				throw;
			}
			catch (const TUnavailable&)
			{
				return Msaa ? CO_E_OBJNOTCONNECTED : UIA_E_ELEMENTNOTAVAILABLE;
			}
			catch (const TProtocolFailure& Error)
			{
				return Error.Code;
			}
			catch (const std::bad_alloc&)
			{
				return E_OUTOFMEMORY;
			}
			catch (const std::invalid_argument&)
			{
				return E_INVALIDARG;
			}
			catch (const std::out_of_range&)
			{
				return Fragment ? (Msaa ? CO_E_OBJNOTCONNECTED : UIA_E_ELEMENTNOTAVAILABLE) : E_INVALIDARG;
			}
			catch (...)
			{
				return E_FAIL;
			}
		}

		void CheckProtocol(HRESULT Result, const char* Operation)
		{
			if (FAILED(Result))
				throw std::system_error(static_cast<int>(Result), std::system_category(), Operation);
		}

		VARIANT AccessibleSelf()
		{
			VARIANT Value{};
			Value.vt = VT_I4;
			Value.lVal = CHILDID_SELF;
			return Value;
		}

		HRESULT CopyAccessibleText(std::wstring_view Text, BSTR* Out)
		{
			if (Text.size() > std::numeric_limits<UINT>::max())
				return E_INVALIDARG;
			*Out = SysAllocStringLen(Text.data(), static_cast<UINT>(Text.size()));
			return *Out ? S_OK : E_OUTOFMEMORY;
		}

		HRESULT LegacyResult(HRESULT Value)
		{
			return Value == CO_E_OBJNOTCONNECTED ? UIA_E_ELEMENTNOTAVAILABLE : Value;
		}

		struct TVariantValue
		{
			VARIANT Value{};

			~TVariantValue()
			{
				VariantClear(&Value);
			}
		};
		class TNativeBinding;
		struct TNativeSemanticGraph;
		bool CapturedContains(const TNativeSemanticGraph&, TAccessiblePartId);
		std::shared_ptr<TNativeAccessiblePresentationSource> NativeSource(TWinControl&, bool* UseProxy = nullptr);
		std::shared_ptr<TNativeBinding> EnsureDomain(const std::shared_ptr<const TNativeAccessiblePresentationSource>&,
			const TNativeSemanticGraph* Captured = nullptr, TNativeAccessiblePreparationPhase = TNativeAccessiblePreparationPhase::BeforeChange);
		void DetachSource(const std::shared_ptr<const TNativeAccessiblePresentationSource>&, bool) noexcept;
	}

	struct TNativeAccessiblePresentationSource::TState
	{
		std::weak_ptr<TNativeBinding> Root;
		std::vector<std::shared_ptr<TNativeAccessiblePresentationSource>> Children;
		bool Retired = false;
		bool GridPart = false;
	};

	namespace
	{
		struct TNativeSemanticGraph;

		struct TNativeSemanticDifference
		{
			TAccessiblePartId Part;
			std::uint64_t Keys = 0;
		};

		struct TNativeDomainPublication
		{
			std::shared_ptr<TNativeBinding> Domain;
		};

		class TFrozenNativeDomains
		{
		public:
			explicit TFrozenNativeDomains(const std::vector<std::shared_ptr<TNativeBinding>>& Domains)
			{
				if (Domains.size() == 1)
					Single_.Domain = Domains.front();
				else
				{
					Multiple_.reserve(Domains.size());
					for (const auto& Domain : Domains)
						Multiple_.push_back({ Domain });
				}
			}

			std::span<TNativeDomainPublication> Entries()
			{
				return Multiple_.empty() ? std::span<TNativeDomainPublication>(&Single_, Single_.Domain ? 1u : 0u) : Multiple_;
			}

		private:
			TNativeDomainPublication Single_;
			std::vector<TNativeDomainPublication> Multiple_;
		};

		class TNativeCoordinator final : public TAccessibleBinding
		{
		public:
			explicit TNativeCoordinator(TComponent& C)
				: Owner(C)
			{
			}

			void Compare(std::span<const TAccessibleChange>) noexcept override;
			void NotificationFailed(std::exception_ptr) noexcept override;
			void CollectDisconnection() noexcept;
			void Disconnect() noexcept override;
			void Attach(const std::shared_ptr<TNativeBinding>&, bool Primary);
			void Detach(const std::shared_ptr<TNativeBinding>&, bool RevokeIdentity = false) noexcept;

			bool Empty() const noexcept
			{
				return Domains_.empty();
			}

			std::size_t Count() const noexcept
			{
				return Domains_.size();
			}

			std::shared_ptr<TNativeBinding> Primary() const
			{
				return Primary_.lock();
			}

			std::shared_ptr<TNativeBinding> Presentation(std::uint64_t) const;
			std::shared_ptr<TNativeSemanticGraph> Capture(std::span<const TNativeDomainPublication>, std::uint64_t, bool IncludeOwner = true);
			bool Current(std::uint64_t) const;
			void AdoptInitial(const std::shared_ptr<const TNativeSemanticGraph>&);
			static void ReleaseGridChildren(const TNativeAccessiblePresentationSource&, const TNativeBinding&);
			template<class TRemoved>
			void RetireParts(bool RevokeIdentity, const TRemoved& Removed) noexcept;
			TComponentRef<TComponent> Owner;

		private:
			std::vector<std::shared_ptr<TNativeBinding>> Domains_;
			std::weak_ptr<TNativeBinding> Primary_;
			std::shared_ptr<const TNativeSemanticGraph> Last_;
			std::vector<TNativeSemanticDifference> Differences_;
		};

#include "accessibility_native_selection_enumerator.inc"
		struct TDisconnectionScope;

		class TNativeProvider final
			: public IRawElementProviderSimple
			, public IRawElementProviderFragment
			, public IRawElementProviderFragmentRoot
			, public IAccessible
			, public ILegacyIAccessibleProvider
			, public IInvokeProvider
			, public IValueProvider
			, public IScrollProvider
			, public ISelectionProvider
			, public ISelectionItemProvider
			, public IScrollItemProvider
			, public IMultipleViewProvider
			, public IExpandCollapseProvider
			, public IGridProvider
			, public IGridItemProvider
			, public ITableProvider
			, public ITableItemProvider
			, public IItemContainerProvider
			, public IVirtualizedItemProvider
			, public IToggleProvider
		{
			class TRangeValue final : public IRangeValueProvider
			{
			public:
				explicit TRangeValue(TNativeProvider& Provider)
					: Provider_(Provider)
				{
				}

				HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override;
				ULONG STDMETHODCALLTYPE AddRef() override;
				ULONG STDMETHODCALLTYPE Release() override;
				HRESULT STDMETHODCALLTYPE SetValue(double) override;

				HRESULT STDMETHODCALLTYPE get_Value(double* Out) override
				{
					return ReadNumber(Out, UIA_RangeValueValuePropertyId);
				}

				HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL*) override;

				HRESULT STDMETHODCALLTYPE get_Maximum(double* Out) override
				{
					return ReadNumber(Out, UIA_RangeValueMaximumPropertyId);
				}

				HRESULT STDMETHODCALLTYPE get_Minimum(double* Out) override
				{
					return ReadNumber(Out, UIA_RangeValueMinimumPropertyId);
				}

				HRESULT STDMETHODCALLTYPE get_LargeChange(double* Out) override
				{
					return ReadNumber(Out, UIA_RangeValueLargeChangePropertyId);
				}

				HRESULT STDMETHODCALLTYPE get_SmallChange(double* Out) override
				{
					return ReadNumber(Out, UIA_RangeValueSmallChangePropertyId);
				}

			private:
				HRESULT ReadNumber(double*, PROPERTYID);
				TNativeProvider& Provider_;
			};

		public:
			TNativeProvider(const std::shared_ptr<TNativeBinding>& Binding, HWND Window, std::shared_ptr<TNativeAccessibleWindowLifetime> Lifetime,
				std::uint64_t Presentation, TAccessiblePartId Part, TNativeAccessibleProviderPolicy Policy, bool OwnsFocus,
				IRawElementProviderFragmentRoot* RootIdentity = nullptr);

			~TNativeProvider()
			{
				--LiveNativeProviders;
			}

			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override;

			ULONG STDMETHODCALLTYPE AddRef() override
			{
				return ++References_;
			}

			ULONG STDMETHODCALLTYPE Release() override
			{
				const auto Value = --References_;
				if (!Value)
					delete this;
				return Value;
			}

			HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions*) override;
			HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID, IUnknown**) override;
			HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID, VARIANT*) override;
			HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple**) override;
			HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection, IRawElementProviderFragment**) override;
			HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY**) override;
			HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect*) override;
			HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY**) override;
			HRESULT STDMETHODCALLTYPE SetFocus() override;
			HRESULT STDMETHODCALLTYPE get_CurrentView(int*) override;
			HRESULT STDMETHODCALLTYPE GetSupportedViews(SAFEARRAY**) override;
			HRESULT STDMETHODCALLTYPE GetViewName(int, BSTR*) override;
			HRESULT STDMETHODCALLTYPE SetCurrentView(int) override;
			HRESULT STDMETHODCALLTYPE Toggle() override;
			HRESULT STDMETHODCALLTYPE get_ToggleState(ToggleState*) override;
			HRESULT STDMETHODCALLTYPE Expand() override;
			HRESULT STDMETHODCALLTYPE Collapse() override;
			HRESULT STDMETHODCALLTYPE get_ExpandCollapseState(ExpandCollapseState*) override;
			HRESULT STDMETHODCALLTYPE FindItemByProperty(IRawElementProviderSimple*, PROPERTYID, VARIANT, IRawElementProviderSimple**) override;
			HRESULT STDMETHODCALLTYPE Realize() override;
			HRESULT STDMETHODCALLTYPE GetItem(int, int, IRawElementProviderSimple**) override;

			HRESULT STDMETHODCALLTYPE get_RowCount(int* Out) override
			{
				return ReadGridInteger(Out, UIA_GridRowCountPropertyId);
			}

			HRESULT STDMETHODCALLTYPE get_ColumnCount(int* Out) override
			{
				return ReadGridInteger(Out, UIA_GridColumnCountPropertyId);
			}

			HRESULT STDMETHODCALLTYPE get_Row(int* Out) override
			{
				return ReadGridInteger(Out, UIA_GridItemRowPropertyId);
			}

			HRESULT STDMETHODCALLTYPE get_Column(int* Out) override
			{
				return ReadGridInteger(Out, UIA_GridItemColumnPropertyId);
			}

			HRESULT STDMETHODCALLTYPE get_RowSpan(int* Out) override
			{
				return ReadGridInteger(Out, UIA_GridItemRowSpanPropertyId);
			}

			HRESULT STDMETHODCALLTYPE get_ColumnSpan(int* Out) override
			{
				return ReadGridInteger(Out, UIA_GridItemColumnSpanPropertyId);
			}

			HRESULT STDMETHODCALLTYPE get_ContainingGrid(IRawElementProviderSimple**) override;
			HRESULT STDMETHODCALLTYPE get_RowOrColumnMajor(RowOrColumnMajor*) override;

			HRESULT STDMETHODCALLTYPE GetRowHeaders(SAFEARRAY** Out) override
			{
				return ReadTableHeaders(Out, false, false);
			}

			HRESULT STDMETHODCALLTYPE GetColumnHeaders(SAFEARRAY** Out) override
			{
				return ReadTableHeaders(Out, false, true);
			}

			HRESULT STDMETHODCALLTYPE GetRowHeaderItems(SAFEARRAY** Out) override
			{
				return ReadTableHeaders(Out, true, false);
			}

			HRESULT STDMETHODCALLTYPE GetColumnHeaderItems(SAFEARRAY** Out) override
			{
				return ReadTableHeaders(Out, true, true);
			}

			HRESULT ReadGridInteger(int*, PROPERTYID);
			HRESULT ReadTableHeaders(SAFEARRAY**, bool Item, bool Columns);
			HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot**) override;
			HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double, double, IRawElementProviderFragment**) override;
			HRESULT STDMETHODCALLTYPE GetFocus(IRawElementProviderFragment**) override;
			HRESULT STDMETHODCALLTYPE GetTypeInfoCount(UINT*) override;
			HRESULT STDMETHODCALLTYPE GetTypeInfo(UINT, LCID, ITypeInfo**) override;
			HRESULT STDMETHODCALLTYPE GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) override;
			HRESULT STDMETHODCALLTYPE Invoke(DISPID, REFIID, LCID, WORD, DISPPARAMS*, VARIANT*, EXCEPINFO*, UINT*) override;
			HRESULT STDMETHODCALLTYPE get_accParent(IDispatch**) override;
			HRESULT STDMETHODCALLTYPE get_accChildCount(long*) override;
			HRESULT STDMETHODCALLTYPE get_accChild(VARIANT, IDispatch**) override;
			HRESULT STDMETHODCALLTYPE get_accName(VARIANT, BSTR*) override;
			HRESULT STDMETHODCALLTYPE get_accValue(VARIANT, BSTR*) override;
			HRESULT STDMETHODCALLTYPE get_accDescription(VARIANT, BSTR*) override;
			HRESULT STDMETHODCALLTYPE get_accRole(VARIANT, VARIANT*) override;
			HRESULT STDMETHODCALLTYPE get_accState(VARIANT, VARIANT*) override;
			HRESULT STDMETHODCALLTYPE get_accHelp(VARIANT, BSTR*) override;
			HRESULT STDMETHODCALLTYPE get_accHelpTopic(BSTR*, VARIANT, long*) override;
			HRESULT STDMETHODCALLTYPE get_accKeyboardShortcut(VARIANT, BSTR*) override;
			HRESULT STDMETHODCALLTYPE get_accFocus(VARIANT*) override;
			HRESULT STDMETHODCALLTYPE get_accSelection(VARIANT*) override;
			HRESULT STDMETHODCALLTYPE get_accDefaultAction(VARIANT, BSTR*) override;
			HRESULT STDMETHODCALLTYPE accSelect(long, VARIANT) override;
			HRESULT STDMETHODCALLTYPE accLocation(long*, long*, long*, long*, VARIANT) override;
			HRESULT STDMETHODCALLTYPE accNavigate(long, VARIANT, VARIANT*) override;
			HRESULT STDMETHODCALLTYPE accHitTest(long, long, VARIANT*) override;
			HRESULT STDMETHODCALLTYPE accDoDefaultAction(VARIANT) override;
			HRESULT STDMETHODCALLTYPE put_accName(VARIANT, BSTR) override;
			HRESULT STDMETHODCALLTYPE put_accValue(VARIANT, BSTR) override;

			HRESULT STDMETHODCALLTYPE Select(long Flags) override
			{
				return LegacyResult(accSelect(Flags, AccessibleSelf()));
			}

			HRESULT STDMETHODCALLTYPE DoDefaultAction() override
			{
				return LegacyResult(accDoDefaultAction(AccessibleSelf()));
			}

			HRESULT STDMETHODCALLTYPE SetValue(LPCWSTR Value) override;
			HRESULT STDMETHODCALLTYPE GetIAccessible(IAccessible**) override;
			HRESULT STDMETHODCALLTYPE get_ChildId(int*) override;

			HRESULT STDMETHODCALLTYPE get_Name(BSTR* Out) override
			{
				return LegacyResult(get_accName(AccessibleSelf(), Out));
			}

			HRESULT STDMETHODCALLTYPE get_Value(BSTR* Out) override
			{
				return LegacyResult(get_accValue(AccessibleSelf(), Out));
			}

			HRESULT STDMETHODCALLTYPE get_Description(BSTR* Out) override
			{
				return LegacyResult(get_accDescription(AccessibleSelf(), Out));
			}

			HRESULT STDMETHODCALLTYPE get_Role(DWORD*) override;
			HRESULT STDMETHODCALLTYPE get_State(DWORD*) override;

			HRESULT STDMETHODCALLTYPE get_Help(BSTR* Out) override
			{
				return LegacyResult(get_accHelp(AccessibleSelf(), Out));
			}

			HRESULT STDMETHODCALLTYPE get_KeyboardShortcut(BSTR* Out) override
			{
				return LegacyResult(get_accKeyboardShortcut(AccessibleSelf(), Out));
			}

			HRESULT STDMETHODCALLTYPE GetSelection(SAFEARRAY**) override;

			HRESULT STDMETHODCALLTYPE get_DefaultAction(BSTR* Out) override
			{
				return LegacyResult(get_accDefaultAction(AccessibleSelf(), Out));
			}

			HRESULT STDMETHODCALLTYPE Invoke() override;
			HRESULT STDMETHODCALLTYPE get_CanSelectMultiple(BOOL*) override;
			HRESULT STDMETHODCALLTYPE get_IsSelectionRequired(BOOL*) override;
			HRESULT STDMETHODCALLTYPE Select() override;
			HRESULT STDMETHODCALLTYPE AddToSelection() override;
			HRESULT STDMETHODCALLTYPE RemoveFromSelection() override;
			HRESULT STDMETHODCALLTYPE get_IsSelected(BOOL*) override;
			HRESULT STDMETHODCALLTYPE get_SelectionContainer(IRawElementProviderSimple**) override;
			HRESULT STDMETHODCALLTYPE ScrollIntoView() override;
			HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL*) override;
			HRESULT STDMETHODCALLTYPE Scroll(ScrollAmount, ScrollAmount) override;
			HRESULT STDMETHODCALLTYPE SetScrollPercent(double, double) override;

			HRESULT STDMETHODCALLTYPE get_HorizontalScrollPercent(double* Out) override
			{
				return ReadScroll(Out, &TAccessibleScroll::HorizontalPercent);
			}

			HRESULT STDMETHODCALLTYPE get_VerticalScrollPercent(double* Out) override
			{
				return ReadScroll(Out, &TAccessibleScroll::VerticalPercent);
			}

			HRESULT STDMETHODCALLTYPE get_HorizontalViewSize(double* Out) override
			{
				return ReadScroll(Out, &TAccessibleScroll::HorizontalViewSize);
			}

			HRESULT STDMETHODCALLTYPE get_VerticalViewSize(double* Out) override
			{
				return ReadScroll(Out, &TAccessibleScroll::VerticalViewSize);
			}

			HRESULT STDMETHODCALLTYPE get_HorizontallyScrollable(BOOL* Out) override
			{
				return ReadScroll(Out, &TAccessibleScroll::HorizontalScrollable);
			}

			HRESULT STDMETHODCALLTYPE get_VerticallyScrollable(BOOL* Out) override
			{
				return ReadScroll(Out, &TAccessibleScroll::VerticalScrollable);
			}

			bool Exposable() const noexcept
			{
				return !DestructionOwned_;
			}

			void QueueDisconnect(const std::weak_ptr<TNativeSession>&, HWND, std::uint64_t, bool) noexcept;
#ifdef DCL_RUNTIME_INSTRUMENTED
			void ObserveAnswer(const char*, HRESULT, const TNativeProvider*) const noexcept;
#endif
		private:
			template<class F>
			HRESULT Call(bool, F&&) noexcept;
			__declspec(noinline) HRESULT CallCore(bool, void*, HRESULT (*)(void*, TNativeBinding&)) noexcept;
			void ObserveLifecycle(const char*, HRESULT = S_OK, LRESULT = 0, std::uint64_t = 0, std::uint64_t = 0, std::uint64_t = 0,
				std::uint64_t = 0, const VARIANT* = nullptr, const VARIANT* = nullptr) const noexcept;
			bool WindowDestructionCompleted() const noexcept;

			// UI Automation reads the immutable identity while disconnecting a removed part.
			bool IdentityRevoked() const noexcept
			{
				return !AccessibleDisconnectDepth && IdentityRevoked_.load(std::memory_order_acquire);
			}

			bool DestructionPending() const noexcept
			{
				return DestructionOwned_ && Disconnection_ != TNativeDisconnectionPhase::Calling &&
					Disconnection_ != TNativeDisconnectionPhase::Finished;
			}
			template<class O, class V>
			HRESULT ReadScroll(O*, V TAccessibleScroll::*);
			HRESULT DispatchCommand(TNativeBinding&, TAccessibleOperation, TAccessibleArgument = {});
			HRESULT WriteValue(std::wstring_view);
			HRESULT SelectItem(TAccessibleOperation);
			HRESULT ChangeExpansion(bool);
			HRESULT TakeFocus();
			bool ClaimSelectionEvent(std::uint64_t Owner, std::uint64_t Epoch, EVENTID Event) noexcept;
			TAccessibleSnapshot Snapshot();
			struct TMsaaTarget;
			TMsaaTarget Target(TNativeBinding&, VARIANT);
			static TMsaaTarget ReferenceTarget(TNativeBinding&, const TAccessibleReference&);
			template<class F>
			HRESULT CallChild(VARIANT, F&&);
			HRESULT Text(VARIANT, BSTR*, std::wstring TAccessibleSnapshot::*, HRESULT (STDMETHODCALLTYPE IAccessible::*)(VARIANT, BSTR*));
			friend struct TDisconnectQueue;
			friend struct TDisconnectionScope;
			friend class TNativeBinding;
			friend struct TNativeAccessibilityAccess;
			friend struct TNativeAccessibilityTestAccess;
			friend class TNativeAccessibleSourceAdapter;
			TRangeValue RangeValue_{ *this };
			std::atomic<ULONG> References_{ 1 };
			const std::weak_ptr<TNativeBinding> Binding_;
			const TComponentRef<TComponent> SemanticOwner_;
			const std::shared_ptr<const TAccessibleDisconnectionIdentity> BackendIdentity_;
			const bool OwnedWindow_;
			const HWND IdentityWindow_;
			const std::shared_ptr<TNativeAccessibleWindowLifetime> WindowLifetime_;
			const TAccessiblePartId Part_;
			const TNativeAccessibleProviderPolicy Policy_;
			const bool OwnsSetFocus_;
			const ComPtr<IRawElementProviderFragmentRoot> IdentityRoot_;
			ComPtr<IRawElementProviderSimple> DestructionHost_;
			const std::array<LONG, 5> Runtime_;

			struct TSelectionEvent
			{
				std::uint64_t Owner = 0, Epoch = 0;
			};

			std::array<TSelectionEvent, 4> SelectionEvents_{};
			TNativeProvider* NextRetired_ = nullptr;
			TDisconnectionScope* Selection_ = nullptr;
			std::size_t SelectionOrder_ = 0;
			TNativeDisconnectionPhase Disconnection_ = TNativeDisconnectionPhase::Unclaimed;
			const void* DisconnectionOwner_ = nullptr;
			std::atomic<bool> IdentityRevoked_ = false;
			bool DestructionOwned_ = false;
			bool SelectedNative_ = false;
			std::weak_ptr<TNativeSession> RetiredSession_;
			bool Queued_ = false;
			bool Disconnected_ = false;
			HWND RetiredWindow_ = nullptr;
			std::uint64_t RetiredPresentation_ = 0;
			bool ReturnedToUia_ = false;
		};

		struct TDisconnectQueue
		{
			TNativeProvider* First = nullptr;
			TNativeProvider* Last = nullptr;

			unsigned Count() const noexcept
			{
				unsigned Result = 0;
				for (auto* P = First; P; P = P->NextRetired_)
					++Result;
				return Result;
			}

			~TDisconnectQueue()
			{
				while (First)
				{
					auto* P = First;
					if (P->DestructionPending())
						NativeCleanupFailure();
					First = P->NextRetired_;
					P->Release();
				}
			}

			void Drain() noexcept;
			void Append(TNativeProvider*) noexcept;
			void Drop(TNativeProvider*) noexcept;
			bool Disconnect(TNativeProvider*, bool) noexcept;
			void DestroyWindow(HWND, const std::shared_ptr<TNativeAccessibleWindowLifetime>&, TDisconnectionScope&) noexcept;
		};

		struct TDisconnectionScope
		{
			std::size_t NextOrder = 0;
			~TDisconnectionScope();
			void Select(TNativeProvider*, std::size_t) noexcept;
			void Lifetime(const std::shared_ptr<TNativeAccessibleWindowLifetime>&) noexcept;
			void Owner(const TComponent&, const std::shared_ptr<const TAccessibleDisconnectionIdentity>&) noexcept;
			void Drain() noexcept;
			void Parts(const std::shared_ptr<TNativeAccessibleWindowLifetime>&, bool) noexcept;
		};

		thread_local TDisconnectQueue DisconnectQueue;

		std::shared_ptr<TNativeAccessibleWindowLifetime> WindowLifetimeFor(TWinControl& C)
		{
			auto& Lifetime = TNativeAccessibilityAccess::WindowState(C);
			if (!Lifetime)
				Lifetime = std::make_shared<TNativeAccessibleWindowLifetime>();
			return Lifetime;
		}

		struct TNativeCapturedPart
		{
			TAccessiblePartId Part = 0;
			TAccessibleSnapshot State;
			std::vector<TAccessibleReference> Children, Selection;
			std::vector<ComPtr<TNativeProvider>> SelectedProviders;
			std::weak_ptr<TNativeBinding> Node;
			std::uint64_t SelectionEpoch = 0;
		};

		struct TNativeCapturedPresentation
		{
			std::vector<TNativeCapturedPart> Parts;
			std::optional<TNativeAccessiblePresentationReference> Focus;

			const TNativeCapturedPart* Find(TAccessiblePartId Id) const
			{
				const auto I = std::find_if(Parts.begin(), Parts.end(),
					[&](const auto& P)
					{
						return P.Part == Id;
					});
				return I == Parts.end() ? nullptr : &*I;
			}
		};

		class TNativeBinding final : public std::enable_shared_from_this<TNativeBinding>
		{
		public:
			TNativeBinding(
				const std::shared_ptr<TNativeCoordinator>& Coordinator, const std::shared_ptr<const TNativeAccessiblePresentationSource>& Source)
				: Owner(Source->Owner)
				, Input(Source->Input)
				, Window(Source->Window)
				, NativeGeneration(Source->NativeGeneration)
				, Presentation(AllocatePresentation())
				, Part(Source->NativePart)
				, SemanticPart(Source->RootPart)
				, DomainRoot(true)
				, Thread(GetCurrentThreadId())
				, Session(Source->Session)
				, WindowLifetime(Source->WindowLifetime)
				, Coordinator_(Coordinator)
				, Source_(Source)
			{
			}

			TNativeBinding(TComponent& C, const std::shared_ptr<TNativeBinding>& Root, TAccessiblePartId Id)
				: Owner(C)
				, Input(Root->Input)
				, Window(Root->Window)
				, NativeGeneration(Root->NativeGeneration)
				, Presentation(Root->Presentation)
				, Part(Id)
				, SemanticPart(Id)
				, DomainRoot(false)
				, Thread(Root->Thread)
				, Session(Root->Session)
				, WindowLifetime(Root->WindowLifetime)
				, Root_(Root)
				, Coordinator_(Root->Coordinator_)
				, Source_(Root->Source_)
			{
			}

			void Initialize(const TNativeSemanticGraph*, TNativeAccessiblePreparationPhase);
			bool Current() const;
			bool SourceCurrent() const;
			TAccessiblePatternSet Patterns();
			TAccessibleSnapshot Read();
			TAccessibleSnapshot Read(TAccessiblePartId);
			TAccessibleSnapshot ReadSource(TAccessiblePartId);
			std::shared_ptr<TNativeCapturedPresentation> Capture(const TNativeSemanticGraph&, bool Listening);

			bool HasProviderReferences() const
			{
				return Provider && Provider->References_.load(std::memory_order_acquire) > 1;
			}

			bool Unobserved(bool HasParts, const std::unordered_set<TNativeBinding*>& Parents)
			{
				return SemanticPart && Alive && !HasProviderReferences() && !PreparedForEvent && !HasParts && !Parents.contains(this);
			}

			std::vector<TAccessiblePartId> ObservedParts();
			void ForgetPart(TAccessiblePartId);
			void PrepareObservation(TAccessiblePartId);
			void PreparePartBaseline(const std::shared_ptr<TNativeBinding>&);
			ComPtr<TNativeProvider> SelectedProvider(const TAccessibleReference&, bool Listening, const TNativeSemanticGraph*);
			void PrepareSelectedProvider(const TAccessibleReference&, const ComPtr<TNativeProvider>&);
			std::shared_ptr<TNativeBinding> RootBinding();
			std::shared_ptr<TNativeBinding> Node(TAccessiblePartId);
			std::shared_ptr<TNativeBinding> NodeFromSnapshot(TAccessiblePartId);
			ComPtr<TNativeProvider> ProviderFromSnapshot(TAccessiblePartId);
			void Retire(bool RevokeIdentity = false) noexcept;
			void QueueForDisconnection() noexcept;
			std::vector<TAccessibleReference> References(bool FragmentOnly = false);
			std::vector<ComPtr<TNativeProvider>> WindowlessChildren();
			ComPtr<TNativeProvider> Parent();
			std::vector<TAccessibleReference> Selection();
			std::shared_ptr<TNativeBinding> SelectionContainer();
			std::shared_ptr<const TNativeAccessiblePresentationSource> Source() const;
			void Publish(const TNativeSemanticGraph&, std::uint64_t, bool Listening) noexcept;
			void ObservePublication(const char*, const void*) const noexcept;

			const void* Baseline() const noexcept
			{
				return Last_.get();
			}

			void NotificationFailed(std::exception_ptr Error) noexcept
			{
				ObservePublication("publication-failure", Last_.get());
				TNativeAccessibilityAccess::Report(Session, std::move(Error));
			}

			TComponentRef<TComponent> Owner;
			TComponentRef<TWinControl> Input;
			const HWND Window;
			const std::uint64_t NativeGeneration, Presentation;
			const TAccessiblePartId Part, SemanticPart;
			const bool DomainRoot;
			const DWORD Thread;
			const std::weak_ptr<TNativeSession> Session;
			const std::shared_ptr<TNativeAccessibleWindowLifetime> WindowLifetime;
			std::atomic<bool> Alive{ false };
			unsigned PropertyChanges = 0;
			bool ReturnedToUia = false;
			bool PreparedForEvent = false;
			ComPtr<TNativeProvider> Provider;
			std::unordered_map<TAccessiblePartId, std::shared_ptr<TNativeBinding>> Parts;

		private:
			friend class TNativeCoordinator;
			friend std::shared_ptr<TNativeBinding> EnsureDomain(
				const std::shared_ptr<const TNativeAccessiblePresentationSource>&, const TNativeSemanticGraph*, TNativeAccessiblePreparationPhase);
			bool PreparedSource() const;
			std::shared_ptr<const TNativeCapturedPresentation> Last_;
			std::optional<TNativeCapturedPart> Discovery_;
			std::optional<TAccessiblePartId> ObservedParent_;
			std::weak_ptr<TNativeBinding> StructuralParentDomain_;
			std::vector<TNativeSemanticDifference> Pending_;
			std::vector<TNativeSemanticDifference> PreparedPending_;
			std::weak_ptr<TNativeBinding> Root_;
			std::weak_ptr<TNativeCoordinator> Coordinator_;
			std::weak_ptr<const TNativeAccessiblePresentationSource> Source_;
		};

		TNativeProvider::TNativeProvider(const std::shared_ptr<TNativeBinding>& Binding, HWND Window,
			std::shared_ptr<TNativeAccessibleWindowLifetime> Lifetime, std::uint64_t Presentation, TAccessiblePartId Part,
			TNativeAccessibleProviderPolicy Policy, bool OwnsFocus, IRawElementProviderFragmentRoot* RootIdentity)
			: Binding_(Binding)
			, SemanticOwner_(Binding->Owner)
			, BackendIdentity_(TAccessibilityAccess::DisconnectionIdentity(Binding->Owner.Get()->GetContext()))
			, OwnedWindow_(Binding->Source()->Kind == TNativeAccessibleSourceKind::OwnedWindow)
			, IdentityWindow_(Window)
			, WindowLifetime_(std::move(Lifetime))
			, Part_(Part)
			, Policy_(Policy)
			, OwnsSetFocus_(OwnsFocus)
			, IdentityRoot_(RootIdentity)
			, Runtime_{ UiaAppendRuntimeId, std::bit_cast<LONG>(static_cast<std::uint32_t>(Presentation)),
				std::bit_cast<LONG>(static_cast<std::uint32_t>(Presentation >> 32)), std::bit_cast<LONG>(static_cast<std::uint32_t>(Part)),
				std::bit_cast<LONG>(static_cast<std::uint32_t>(Part >> 32)) }
		{
			WindowLifetime_->HasProviders = true;
			++LiveNativeProviders;
			TObservation O{ "provider-created" };
			O.Window = IdentityWindow_;
			O.Canonical = this;
			O.Part = Part_;
			O.Presentation = Binding->Presentation;
			Observe(O);
		}

		void TNativeCoordinator::ReleaseGridChildren(const TNativeAccessiblePresentationSource& Parent, const TNativeBinding& Root)
		{
			const auto Coordinator = Root.Coordinator_.lock();
			if (!Coordinator)
				throw TUnavailable{};
			auto& Children = Parent.State->Children;
			const auto Focus = Root.Last_ && Root.Last_->Focus ? Root.Last_->Focus->Source.lock() : nullptr;
			std::unordered_set<TNativeBinding*> Parents;
			for (const auto& Domain : Coordinator->Domains_)
				if (auto Ancestor = Domain->StructuralParentDomain_.lock())
					Parents.insert(Ancestor.get());

			// A grid owns the part IDs independently of these transient sources.
			// Active resolutions, the focus snapshot and queued commands pin a source.
			std::erase_if(Children,
				[&](const auto& Child)
				{
					if (!Child->State->GridPart || Child == Focus || Child.use_count() != 1 || !Child->State->Children.empty())
						return false;
					if (const auto Domain = Child->State->Root.lock())
					{
						// The coordinator and this lock are the only owners outside a publication.
						if (Domain.use_count() != 2 || !Domain->Unobserved(!Domain->Parts.empty(), Parents))
							return false;
						// The cache holds the sole COM reference. There is no client to
						// disconnect, and no reason to keep the provider on the disconnect queue.
						std::erase(Coordinator->Domains_, Domain);
					}
					Child->Retire();
					return true;
				});
		}

		void TNativeCoordinator::Attach(const std::shared_ptr<TNativeBinding>& Domain, bool Primary)
		{
			Domains_.push_back(Domain);
			if (Primary)
				Primary_ = Domain;
		}

		void TNativeCoordinator::Detach(const std::shared_ptr<TNativeBinding>& Domain, bool RevokeIdentity) noexcept
		{
			if (Primary() == Domain)
				Primary_.reset();
			if (const auto Source = Domain->Source_.lock(); Source && Source->State->Root.lock() == Domain)
				Source->State->Root.reset();
			std::erase(Domains_, Domain);
			Domain->Retire(RevokeIdentity);
		}

		std::shared_ptr<TNativeBinding> TNativeCoordinator::Presentation(std::uint64_t Id) const
		{
			const auto Found = std::find_if(Domains_.begin(), Domains_.end(),
				[&](const auto& Domain)
				{
					return Domain->Presentation == Id;
				});
			return Found == Domains_.end() ? nullptr : *Found;
		}

		template<class TRemoved>
		void TNativeCoordinator::RetireParts(bool RevokeIdentity, const TRemoved& Removed) noexcept
		{
			for (std::size_t Index = 0; Index < Domains_.size();)
			{
				const auto Domain = Domains_[Index];
				if (Domain->SemanticPart && Removed(Domain->SemanticPart))
				{
					if (const auto Source = Domain->Source_.lock())
					{
						Source->Retire();
						for (const auto& Child : Source->State->Children)
							DetachSource(Child, true);
					}
					Detach(Domain, RevokeIdentity);
					if (Empty())
					{
						if (auto* C = Owner.Get(); C && TAccessibilityAccess::Binding(*C).get() == this)
							TAccessibilityAccess::Retire(*C);
						return;
					}
					continue;
				}
				for (auto I = Domain->Parts.begin(); I != Domain->Parts.end();)
				{
					if (Removed(I->first))
					{
						I->second->Retire(RevokeIdentity);
						I = Domain->Parts.erase(I);
					}
					else
						++I;
				}
				std::erase_if(Domain->Pending_,
					[&](const auto& Difference)
					{
						return Difference.Part != Domain->SemanticPart && Removed(Difference.Part);
					});
				std::erase_if(Domain->PreparedPending_,
					[&](const auto& Difference)
					{
						return Difference.Part != Domain->SemanticPart && Removed(Difference.Part);
					});
				++Index;
			}
		}

		void TNativeCoordinator::NotificationFailed(std::exception_ptr Error) noexcept
		{
			if (const auto Domain = Primary())
				Domain->NotificationFailed(std::move(Error));
			else if (!Domains_.empty())
				Domains_.front()->NotificationFailed(std::move(Error));
		}

		void TNativeCoordinator::Disconnect() noexcept
		{
			auto Domains = std::move(Domains_);
			Primary_.reset();
			for (const auto& Domain : Domains)
			{
				if (const auto Source = Domain->Source_.lock())
				{
					for (const auto& Child : Source->State->Children)
						DetachSource(Child, false);
					Source->State->Root.reset();
				}
				Domain->Retire();
			}
			DisconnectQueue.Drain();
		}

		void TNativeProvider::ObserveLifecycle(const char* Event, HRESULT Code, LRESULT Notification, std::uint64_t PreviousLength,
			std::uint64_t NextLength, std::uint64_t SemanticOwner, std::uint64_t SelectionEpoch, const VARIANT* PreviousValue,
			const VARIANT* NextValue) const noexcept
		{
			const auto B = Binding_.lock();
			TObservation O{ Event };
			O.Code = Code;
			O.Window = IdentityWindow_;
			O.Canonical = static_cast<const IRawElementProviderSimple*>(this);
			O.Presentation = B ? B->Presentation : RetiredPresentation_;
			O.Alive = B && B->Alive.load(std::memory_order_acquire);
			O.Part = Part_;
			O.Result = Notification;
			O.PreviousTextLength = PreviousLength;
			O.NextTextLength = NextLength;
			O.PreviousValue = PreviousValue;
			O.NextValue = NextValue;
			O.OwnerIdentity = SemanticOwner;
			O.SelectionEpoch = SelectionEpoch;
			O.Tick = GetTickCount64();
			O.Thread = GetCurrentThreadId();
			O.Sync = InSendMessageEx(nullptr);
			O.Depth = AccessibleComDepth;
			O.WindowValid = IsWindow(IdentityWindow_) != FALSE;
			Observe(O);
		}
#ifdef DCL_RUNTIME_INSTRUMENTED
		void TNativeProvider::ObserveAnswer(const char* Event, HRESULT Code, const TNativeProvider* Target) const noexcept
		{
			if (!Observer.load(std::memory_order_acquire))
				return;
			const auto B = Target ? Target->Binding_.lock() : nullptr;
			TObservation O{ Event };
			O.Code = Code;
			O.Canonical = this;
			O.Returned = Target;
			O.Window = Target ? Target->IdentityWindow_ : IdentityWindow_;
			O.Part = Target ? Target->Part_ : 0;
			O.Presentation = B ? B->Presentation : 0;
			O.Alive = B && B->Alive.load(std::memory_order_acquire);
			O.Ready = B && B->Current();
			O.Tick = GetTickCount64();
			O.Thread = GetCurrentThreadId();
			Observe(O);
		}
#endif
		void TNativeBinding::ObservePublication(const char* Event, const void* Before) const noexcept
		{
			TObservation O{ Event };
			O.Window = Window;
			O.Presentation = Presentation;
			O.Part = Part;
			O.BaselineBefore = Before;
			O.BaselineAfter = Last_.get();
			Observe(O);
		}

		bool TNativeProvider::WindowDestructionCompleted() const noexcept
		{
			return WindowLifetime_->DestroyNotificationCompleted.load(std::memory_order_acquire);
		}

		template<class F>
		HRESULT TNativeProvider::Call(bool Msaa, F&& Function) noexcept
		{
			return CallCore(Msaa, &Function,
				[](void* Data, TNativeBinding& Binding) -> HRESULT
				{
					return (*static_cast<std::remove_reference_t<F>*>(Data))(Binding);
				});
		}

		HRESULT TNativeProvider::CallCore(bool Msaa, void* Data, HRESULT (*Function)(void*, TNativeBinding&)) noexcept
		{
			const HRESULT Unavailable = Msaa ? CO_E_OBJNOTCONNECTED : UIA_E_ELEMENTNOTAVAILABLE;
			const auto Binding = Binding_.lock();
			if (!Binding || !Binding->Alive.load(std::memory_order_acquire))
				return Unavailable;
			if (GetCurrentThreadId() != Binding->Thread)
				return RPC_E_WRONG_THREAD;
			try
			{
				TComFrame Com(Binding->Session);
				auto* Owner = Binding->Owner.Get();
				if (!Owner)
					return Unavailable;
				TDispatchScope Dispatch(Owner->GetContext());
				if (!Binding->Current())
					return Unavailable;
				return Function(Data, *Binding);
			}
			catch (...)
			{
				return Binding->Alive.load(std::memory_order_acquire) ? AccessibleFailure(Msaa, Part_ != 0) : Unavailable;
			}
		}

		TAccessibleSnapshot TNativeProvider::Snapshot()
		{
			const auto Binding = Binding_.lock();
			if (!Binding)
				throw TUnavailable{};
			return Binding->Read();
		}

		bool TNativeBinding::Current() const
		{
			if (!Alive.load(std::memory_order_acquire))
				return false;
			if (!DomainRoot)
			{
				const auto Root = Root_.lock();
				return Root && Root->Current();
			}
			if (!SourceCurrent())
				return false;
			const auto View = Source_.lock();
			if (const auto Anchor = View->Anchor.lock())
			{
				const auto Root = Anchor->State->Root.lock();
				return Root && Root->Current();
			}
			return true;
		}

		bool TNativeBinding::SourceCurrent() const
		{
			if (!DomainRoot)
			{
				const auto Root = Root_.lock();
				return Root && Root->SourceCurrent();
			}
			const auto* C = Owner.Get();
			const auto Source = Source_.lock();
			const auto Coordinator = Coordinator_.lock();
			return C && Source && Source->Current() && Source->State->Root.lock().get() == this && Coordinator && Coordinator->Owner.Get() == C &&
				TAccessibilityAccess::Binding(*Owner.Get()) == Coordinator;
		}

		bool TNativeBinding::PreparedSource() const
		{
			return SourceCurrent() && Provider;
		}

		std::shared_ptr<const TNativeAccessiblePresentationSource> TNativeBinding::Source() const
		{
			const auto Value = Source_.lock();
			if (!Value || !Value->Current())
				throw TUnavailable{};
			return Value;
		}

		TAccessiblePatternSet TNativeBinding::Patterns()
		{
			const auto View = Source();
			TAccessiblePatternSet Result;
			try
			{
				Result = TAccessibilityAccess::Peer(*Owner.Get())->GetPatterns(SemanticPart);
			}
			catch (const std::out_of_range&)
			{
				if (SemanticPart)
					throw TUnavailable{};
				throw;
			}
			if (!Current())
				throw TUnavailable{};
			return View->ProjectPatterns(SemanticPart, Result);
		}

		TAccessibleSnapshot TNativeBinding::Read()
		{
			return Read(SemanticPart);
		}

		TAccessibleSnapshot TNativeBinding::Read(TAccessiblePartId Id)
		{
			if (!Current())
				throw TUnavailable{};
			auto Result = ReadSource(Id);
			if (!Current())
				throw TUnavailable{};
			return Result;
		}

		TAccessibleSnapshot TNativeBinding::ReadSource(TAccessiblePartId Id)
		{
			if (!SourceCurrent())
				throw TUnavailable{};
			auto& C = *Owner.Get();
			TObservation O{ "source-read" };
			O.Window = Window;
			O.Presentation = Presentation;
			O.Part = Id;
			O.OwnerIdentity = Owner.GetIdentity();
			Observe(O);
			TAccessibleSnapshot Result;
			try
			{
				Result = TAccessibilityAccess::Peer(C)->Read(Id);
			}
			catch (const std::out_of_range&)
			{
				if (Id)
					throw TUnavailable{};
				throw;
			}
			if (!SourceCurrent())
				throw TUnavailable{};
			Result = TAccessibilityAccess::Resolve(*Owner.Get(), Id, std::move(Result));
			const auto View = Source();
			Result = View->Project(Id, std::move(Result));
			if (!SourceCurrent())
				throw TUnavailable{};
			return Result;
		}

		std::shared_ptr<TNativeBinding> TNativeBinding::RootBinding()
		{
			if (DomainRoot)
				return shared_from_this();
			auto Root = Root_.lock();
			if (!Root || !Root->Current())
				throw TUnavailable{};
			return Root;
		}

		std::shared_ptr<TNativeBinding> TNativeBinding::Node(TAccessiblePartId Id)
		{
			if (!Current())
				throw TUnavailable{};
			if (Id == SemanticPart)
				return shared_from_this();
			if (const auto Found = Parts.find(Id); Found != Parts.end())
				return Found->second;
			const auto Meaning = TNativeAccessibilityAccess::Meaning(*Input.Get());
			(void)Read(Id);
			if (!Current() || TNativeAccessibilityAccess::Meaning(*Input.Get()) != Meaning)
				throw TUnavailable{};
			return NodeFromSnapshot(Id);
		}

		std::shared_ptr<TNativeBinding> TNativeBinding::NodeFromSnapshot(TAccessiblePartId Id)
		{
			if (const auto Found = Parts.find(Id); Found != Parts.end())
				return Found->second;
			if (AccessibleDisconnectDepth)
				throw TUnavailable{};
			auto& C = *Owner.Get();
			auto Next = std::make_shared<TNativeBinding>(C, shared_from_this(), Id);
			const auto SourceRoot = Source()->FragmentRoot.lock();
			const auto PhysicalRoot = SourceRoot ? SourceRoot->State->Root.lock() : shared_from_this();
			if (!PhysicalRoot || (SourceRoot && !PhysicalRoot->PreparedSource()))
				throw TUnavailable{};
			Next->Provider.Attach(new TNativeProvider(Next, Window, WindowLifetime, Presentation, Id,
				NativeAccessibleProviderPolicy(TNativeAccessibleSourceKind::Windowless), Source()->Adapter->OwnsSetFocus,
				static_cast<IRawElementProviderFragmentRoot*>(PhysicalRoot->Provider.Get())));
			if (!SourceCurrent())
				throw TUnavailable{};
			Next->Alive.store(true, std::memory_order_release);
			return Parts.emplace(Id, Next).first->second;
		}

		ComPtr<TNativeProvider> TNativeBinding::ProviderFromSnapshot(TAccessiblePartId Id)
		{
			if (!SourceCurrent() || !Alive.load(std::memory_order_acquire) || !Last_)
				throw TUnavailable{};
			const auto* Captured = Last_->Find(Id);
			if (!Captured)
				throw TUnavailable{};
			const auto Node = Captured->Node.lock();
			if (!Node)
				throw TUnavailable{};
			return Node->Provider;
		}

		void TNativeBinding::Retire(bool RevokeIdentity) noexcept
		{
			if (!Alive.exchange(false, std::memory_order_acq_rel))
				return;
			if (DomainRoot)
				TNativeAccessibilityAccess::RetireCommands(Session, Presentation);
			for (auto& Entry : Parts)
				Entry.second->Retire(RevokeIdentity);
			Parts.clear();
			Pending_.clear();
			PreparedPending_.clear();
			if (Provider)
			{
				if (RevokeIdentity)
					Provider->IdentityRevoked_.store(true, std::memory_order_release);
				Provider->ObserveLifecycle("retire");
				Provider->QueueDisconnect(Session, Window, Presentation, ReturnedToUia);
			}
		}

		void ObserveDisconnection(HWND Window, const char* Event) noexcept
		{
			TObservation O{ Event };
			O.Window = Window;
			Observe(O);
		}

		void TNativeBinding::QueueForDisconnection() noexcept
		{
			for (const auto& Entry : Parts)
				Entry.second->QueueForDisconnection();
			if (Provider)
				Provider->QueueDisconnect(Session, Window, Presentation, ReturnedToUia);
		}

		void TNativeProvider::QueueDisconnect(
			const std::weak_ptr<TNativeSession>& Session, HWND Window, std::uint64_t Presentation, bool ReturnedToUia) noexcept
		{
			if (Queued_)
				return;
			Queued_ = true;
			RetiredSession_ = Session;
			AddRef();
			RetiredWindow_ = Window;
			RetiredPresentation_ = Presentation;
			ReturnedToUia_ = ReturnedToUia;
			DisconnectQueue.Append(this);
			TNativeAccessibilityAccess::DrainAfterPublication(Session);
		}

#include "accessibility_native_disconnection.inc"

		void QueueSourceDisconnection(const std::shared_ptr<const TNativeAccessiblePresentationSource>& Source,
			const std::shared_ptr<TNativeAccessibleWindowLifetime>& Lifetime = {}) noexcept
		{
			if (!Source)
				return;
			for (const auto& Child : Source->State->Children)
				QueueSourceDisconnection(Child, Lifetime);
			if (!Lifetime || Source->WindowLifetime == Lifetime)
				if (const auto Binding = Source->State->Root.lock())
					Binding->QueueForDisconnection();
		}

		void TNativeCoordinator::CollectDisconnection() noexcept
		{
			for (const auto& Domain : Domains_)
				if (const auto Source = Domain->Source_.lock(); Source && Source->Kind == TNativeAccessibleSourceKind::OwnedWindow)
					QueueSourceDisconnection(Source);
			for (const auto& Domain : Domains_)
				if (const auto Source = Domain->Source_.lock(); Source && Source->Kind != TNativeAccessibleSourceKind::OwnedWindow)
					QueueSourceDisconnection(Source);
		}

		std::shared_ptr<TNativeBinding> NativeBinding(TComponent& C)
		{
			const auto Coordinator = std::dynamic_pointer_cast<TNativeCoordinator>(TAccessibilityAccess::Binding(C));
			return Coordinator ? Coordinator->Primary() : nullptr;
		}

		std::shared_ptr<TNativeAccessiblePresentationSource> NativeSource(TWinControl& C, bool* UseProxy)
		{
			auto& Current = TNativeAccessibilityAccess::SourceState(C);
			if (Current)
				return Current;
			if (AccessibleDisconnectDepth)
				throw TUnavailable{};
			const auto& Before = TNativeAccessibilityAccess::SourceConfiguration(C);
			auto* Owner = Before ? Before->Owner.Get() : &C;
			if (!Owner)
				return {};
			const TComponentRef<TComponent> Semantic(*Owner);
			const TComponentRef<TWinControl> Physical(C);
			const auto Window = C.GetHandle();
			const auto Generation = TNativeAccessibilityAccess::Generation(C);
			auto Coordinator = std::dynamic_pointer_cast<TNativeCoordinator>(TAccessibilityAccess::Binding(*Owner));
			const bool Preparing = !Coordinator;
			try
			{
				if (Preparing)
				{
					auto Peer = TAccessibilityAccess::Create(*Owner);
					if (!Physical || !Semantic || !TNativeAccessibilityAccess::Ready(*Physical.Get()) || Physical.Get()->GetHandle() != Window ||
						TNativeAccessibilityAccess::Generation(*Physical.Get()) != Generation || !TAccessibilityAccess::Ready(*Semantic.Get()))
						throw TUnavailable{};
					if (!Peer)
					{
						if (Semantic.Get() == &C)
						{
							TNativeAccessibilityAccess::UseSystemProxy(C);
							if (UseProxy)
								*UseProxy = true;
						}
						return {};
					}
					if (Semantic.Get() == &C && !TNativeAccessibilityAccess::DelegatesToSystemProxy(C))
						TNativeAccessibilityAccess::ClearAnnotations(C, Window);
					Coordinator = std::make_shared<TNativeCoordinator>(*Semantic.Get());
					TAccessibilityAccess::Attach(*Semantic.Get(), std::move(Peer), Coordinator);
				}
				const auto& Configuration = TNativeAccessibilityAccess::SourceConfiguration(*Physical.Get());
				if ((Configuration ? Configuration->Owner.Get() : Physical.Get()) != Semantic.Get())
					throw TUnavailable{};
				static const auto PrimaryAdapter = std::make_shared<const TNativeAccessibleSourceAdapter>();
				const auto Adapter = Configuration ? Configuration->Adapter : PrimaryAdapter;
				std::optional<std::weak_ptr<const TNativeAccessiblePresentationSource>> LogicalRoot;
				if (Configuration && Configuration->LogicalRoot.GetIdentity())
				{
					auto* Root = Configuration->LogicalRoot.Get();
					if (!Root)
						throw TUnavailable{};
					const auto RootSource = NativeSource(*Root);
					if (!RootSource || !RootSource->Current())
						throw TUnavailable{};
					LogicalRoot = RootSource;
				}
				auto Prepared = std::make_shared<TNativeAccessiblePresentationSource>(TComponentRef<TComponent>(*Owner), C, C.GetHandle(),
					TNativeAccessibilityAccess::Generation(C), Configuration ? Configuration->RootPart : 0, 0,
					Configuration ? Configuration->Kind : TNativeAccessibleSourceKind::WindowRoot, Adapter, WindowLifetimeFor(C),
					TNativeAccessibilityAccess::Session(C), std::weak_ptr<const TNativeAccessiblePresentationSource>{}, std::move(LogicalRoot));
				if (Configuration)
					for (const auto& Child : Configuration->Children)
					{
						auto Part = std::make_shared<TNativeAccessiblePresentationSource>(Child.Reference.Owner, C, Prepared->Window,
							Prepared->NativeGeneration, Child.Reference.Part, Child.NativePart, TNativeAccessibleSourceKind::Windowless,
							Child.Adapter, Prepared->WindowLifetime, Prepared->Session, Prepared);
						Prepared->State->Children.push_back(std::move(Part));
					}
				Current = std::move(Prepared);
				return Current;
			}
			catch (...)
			{
				if (Preparing && Coordinator && Coordinator->Empty())
					if (auto* Live = Semantic.Get(); Live && TAccessibilityAccess::Binding(*Live) == Coordinator)
						TAccessibilityAccess::Retire(*Live);
				throw;
			}
		}

		void DetachSource(const std::shared_ptr<const TNativeAccessiblePresentationSource>& Source, bool RetireLease) noexcept
		{
			if (RetireLease)
				Source->Retire();
			for (const auto& Child : Source->State->Children)
				DetachSource(Child, RetireLease);
			const auto Domain = Source->State->Root.lock();
			auto* Owner = Source->Owner.Get();
			if (!Owner || !Domain)
				return;
			const auto Coordinator = std::dynamic_pointer_cast<TNativeCoordinator>(TAccessibilityAccess::Binding(*Owner));
			if (!Coordinator)
				return;
			Coordinator->Detach(Domain);
			if (Coordinator->Empty())
				TAccessibilityAccess::Retire(*Owner);
		}

		std::shared_ptr<TNativeBinding> EnsureDomain(const std::shared_ptr<const TNativeAccessiblePresentationSource>& Source,
			const TNativeSemanticGraph* Captured, TNativeAccessiblePreparationPhase Phase)
		{
			if (!Source->Current())
				throw TUnavailable{};
			if (const auto Existing = Source->State->Root.lock())
			{
				if (!Existing->Current())
					throw TUnavailable{};
				return Existing;
			}
			if (AccessibleDisconnectDepth)
				throw TUnavailable{};
			const auto EnsurePrerequisite = [](const std::shared_ptr<const TNativeAccessiblePresentationSource>& Parent)
			{
				if (const auto Existing = Parent->State->Root.lock())
				{
					if (!Existing->PreparedSource())
						throw TUnavailable{};
				}
				else
					(void)EnsureDomain(Parent);
			};
			if (const auto Anchor = Source->Anchor.lock())
				EnsurePrerequisite(Anchor);
			if (NativeAccessibleRootDomainKind(Source->Kind))
				if (const auto Root = Source->FragmentRoot.lock())
					EnsurePrerequisite(Root);
			auto* Owner = Source->Owner.Get();
			auto Coordinator = std::dynamic_pointer_cast<TNativeCoordinator>(TAccessibilityAccess::Binding(*Owner));
			std::shared_ptr<TNativeBinding> Created;
			try
			{
				if (!Coordinator)
				{
					auto Peer = TAccessibilityAccess::Create(*Owner);
					if (!Peer)
						return {};
					if (!Source->Current())
						throw TUnavailable{};
					Coordinator = std::make_shared<TNativeCoordinator>(*Owner);
					TAccessibilityAccess::Attach(*Owner, std::move(Peer), Coordinator);
				}
				if (!Source->Current())
					throw TUnavailable{};
				Created = std::make_shared<TNativeBinding>(Coordinator, Source);
				Coordinator->Attach(Created, Source->Owner.Get() == Source->Input.Get() && NativeAccessibleRootDomainKind(Source->Kind));
				Source->State->Root = Created;
				Created->Initialize(Captured, Phase);
				return Created;
			}
			catch (...)
			{
				for (const auto& Child : Source->State->Children)
					DetachSource(Child, false);
				if (Created)
					Coordinator->Detach(Created);
				if (Coordinator)
					if (auto* CurrentOwner = Coordinator->Owner.Get();
						CurrentOwner && Coordinator->Empty() && TAccessibilityAccess::Binding(*CurrentOwner) == Coordinator)
						TAccessibilityAccess::Retire(*CurrentOwner);
				throw;
			}
		}
		enum class TNativeReferenceUse
		{
			Protocol,
			Capture,
			Existing
		};

		ComPtr<TNativeProvider> ExposedRoute(const TNativeAccessiblePresentationReference& Route, const TNativeBinding& From,
			TNativeReferenceUse Use = TNativeReferenceUse::Protocol, const TNativeSemanticGraph* Captured = nullptr,
			TNativeAccessiblePreparationPhase Phase = TNativeAccessiblePreparationPhase::BeforeChange)
		{
			const auto Source = From.Source();
			const auto Target = Route.Source.lock();
			if (!Target || !Target->Current())
				throw TUnavailable{};
			auto Binding = Target->State->Root.lock();
			if (Use == TNativeReferenceUse::Existing)
			{
				if (!Binding || !Binding->Current())
					return {};
				if (Route.Part == Binding->SemanticPart)
					return Binding->Provider;
				const auto Found = Binding->Parts.find(Route.Part);
				return Found != Binding->Parts.end() && Found->second->Current() ? Found->second->Provider : ComPtr<TNativeProvider>{};
			}
			if (!Binding && !NativeAccessibleRootDomainKind(Target->Kind))
			{
				const auto Applicable = Captured && Target->Owner.Get() == From.Owner.Get() && CapturedContains(*Captured, Target->RootPart);
				Binding = EnsureDomain(Target, Applicable ? Captured : nullptr, Phase);
			}
			if (!Binding)
			{
				const auto InputSource = NativeSource(*Target->Input.Get());
				if (!InputSource || !InputSource->Current() || !Target->Current())
					throw TUnavailable{};
#ifdef DCL_RUNTIME_INSTRUMENTED
				TObservation Direct{ "direct-root-enter" };
				Direct.Window = Target->Window;
				Direct.Object = static_cast<LONG>(Target->Kind);
				Direct.Part = Target->RootPart;
				Observe(Direct);
#endif
				Binding = EnsureDomain(Target);
#ifdef DCL_RUNTIME_INSTRUMENTED
				Direct.Event = "direct-root-complete";
				Observe(Direct);
#endif
				if (!InputSource->Current() || !Target->Current())
					throw TUnavailable{};
			}
			if (!Binding)
				throw std::logic_error("The child class has no owned accessible presentation.");
			if (!Binding->Current())
			{
				// An initial host snapshot can retain a complete child candidate;
				// protocol calls still require the published physical anchor.
				if (Use == TNativeReferenceUse::Capture && Source->Kind != TNativeAccessibleSourceKind::Windowless && From.DomainRoot &&
					!From.Alive.load(std::memory_order_acquire) && From.SourceCurrent() && Target->Anchor.lock() == Source)
					return Binding->ProviderFromSnapshot(Route.Part);
				throw TUnavailable{};
			}
			const auto Node = Binding->Node(Route.Part);
			if (Use == TNativeReferenceUse::Protocol)
				Binding->PrepareObservation(Route.Part);
			return Node->Provider;
		}

		ComPtr<TNativeProvider> ExposedReference(const TAccessibleReference& Ref, const TNativeBinding& From,
			TNativeReferenceUse Use = TNativeReferenceUse::Protocol, const TNativeSemanticGraph* Captured = nullptr,
			TNativeAccessiblePreparationPhase Phase = TNativeAccessiblePreparationPhase::BeforeChange)
		{
			if (Use == TNativeReferenceUse::Existing)
			{
				auto* Owner = Ref.Owner.Get();
				if (!Owner || !TAccessibilityAccess::Binding(*Owner))
					return {};
			}
			const auto Source = From.Source();
			return ExposedRoute(Source->Adapter->Resolve(*Source, Ref), From, Use, Captured, Phase);
		}

		std::vector<TAccessibleReference> TNativeBinding::References(bool FragmentOnly)
		{
			if (!Current())
				throw TUnavailable{};
			auto Refs = TAccessibilityAccess::Peer(*Owner.Get())->Children(SemanticPart);
			if (FragmentOnly)
			{
				const auto View = Source();
				std::erase_if(Refs,
					[&](const auto& Ref)
					{
						return !View->Adapter->FragmentMember(*View, Ref);
					});
			}
			if (!Current())
				throw TUnavailable{};
			return Refs;
		}

		std::vector<ComPtr<TNativeProvider>> TNativeBinding::WindowlessChildren()
		{
			auto Refs = References(true);
			std::vector<ComPtr<TNativeProvider>> Result;
			Result.reserve(Refs.size());
			const auto View = Source();
			for (const auto& Ref : Refs)
			{
				const auto Route = View->Adapter->Resolve(*View, Ref);
				const auto Target = Route.Source.lock();
				if (!Target)
					throw TUnavailable{};
				Result.push_back(ExposedRoute(Route, *this));
			}
			if (!Current())
				throw TUnavailable{};
			return Result;
		}

		ComPtr<TNativeProvider> TNativeBinding::Parent()
		{
			if (!Current())
				throw TUnavailable{};
			const auto Semantic = TAccessibilityAccess::Peer(*Owner.Get())->Parent(SemanticPart);
			const auto View = Source();
			const auto Ref = View->Adapter->Parent(*View, SemanticPart, Semantic);
			if (!Current())
				throw TUnavailable{};
			auto Result = Ref ? ExposedReference(*Ref, *this) : ComPtr<TNativeProvider>{};
			if (!Current())
				throw TUnavailable{};
			return Result;
		}

		std::vector<TAccessibleReference> TNativeBinding::Selection()
		{
			if (!Current())
				throw TUnavailable{};
			auto Result = TAccessibilityAccess::Peer(*Owner.Get())->Selection(SemanticPart);
			if (!Current())
				throw TUnavailable{};
			return Result;
		}

		std::shared_ptr<TNativeBinding> TNativeBinding::SelectionContainer()
		{
			auto Next = Parent();
			while (Next)
			{
				auto Binding = Next->Binding_.lock();
				if (!Binding || !Binding->Current())
					throw TUnavailable{};
				if (Binding->Patterns().Contains(TAccessiblePattern::Selection))
					return Binding;
				Next = Binding->Parent();
			}
			throw std::logic_error("The accessible item has no selection container.");
		}

		bool SelectionEligible(TNativeBinding& B, const TAccessibleSnapshot& S, TAccessibleOperation Operation)
		{
			if (Operation == TAccessibleOperation::Select)
				return true;
			const auto Container = B.SelectionContainer();
			const auto Policy = Container->Read().SelectionPolicy;
			if (Operation == TAccessibleOperation::AddToSelection)
				return S.Selected || Policy.Multiple || Container->Selection().empty();
			if (Operation == TAccessibleOperation::RemoveFromSelection)
				return !S.Selected || !Policy.Required || Container->Selection().size() > 1;
			return false;
		}

		bool TNativeProvider::ClaimSelectionEvent(std::uint64_t Owner, std::uint64_t Epoch, EVENTID Event) noexcept
		{
			const auto Index = Event == UIA_SelectionItem_ElementSelectedEventId ? 0u
				: Event == UIA_SelectionItem_ElementAddedToSelectionEventId      ? 1u
				: Event == UIA_SelectionItem_ElementRemovedFromSelectionEventId  ? 2u
																				 : 3u;
			auto& Previous = SelectionEvents_[Index];
			if (Previous.Owner == Owner && Epoch <= Previous.Epoch)
				return false;
			Previous = { Owner, Epoch };
			return true;
		}

		class TNativeMsaaWindow
		{
		public:
			TNativeMsaaWindow(TNativeBinding& B, HWND Window, TWinControl* Control = nullptr)
				: Window_(Window)
				, Parent_(GetParent(Window))
				, Control_(Control ? TComponentRef<TWinControl>(*Control) : TComponentRef<TWinControl>{})
				, Generation_(Control ? TNativeAccessibilityAccess::Generation(*Control) : 0)
				, Lifetime_(Control ? WindowLifetimeFor(*Control) : nullptr)
			{
				Check(B);
				const auto Code = AccessibleObjectFromWindow(Window, static_cast<DWORD>(OBJID_WINDOW), IID_PPV_ARGS(&Object_));
				Check(B);
				if (FAILED(Code))
					throw TProtocolFailure{ Code };
			}

			void Check(TNativeBinding& B) const
			{
				if (!B.Current() || !IsWindow(Window_) || GetParent(Window_) != Parent_)
					throw TUnavailable{};
				if (Control_.GetIdentity())
				{
					const auto* C = Control_.Get();
					if (!C || C->GetHandle() != Window_ || TNativeAccessibilityAccess::Generation(*C) != Generation_ ||
						TNativeAccessibilityAccess::WindowState(*Control_.Get()) != Lifetime_ ||
						(Lifetime_ && Lifetime_->DestroyNotificationCompleted.load(std::memory_order_acquire)))
						throw TUnavailable{};
				}
			}

			template<class F>
			HRESULT Forward(TNativeBinding& B, F&& Function) const
			{
				Check(B);
				const auto Code = Function(*Object_.Get());
				Check(B);
				return Code;
			}

			template<class F>
			HRESULT ReadText(TNativeBinding& B, BSTR* Out, F&& Function) const
			{
				TVariantValue Value;
				Value.Value.vt = VT_BSTR;
				const auto Code = Forward(B,
					[&](IAccessible& Object)
					{
						return Function(Object, &Value.Value.bstrVal);
					});
				if (SUCCEEDED(Code))
					*Out = std::exchange(Value.Value.bstrVal, nullptr);
				return Code;
			}

			template<class F>
			HRESULT ReadVariant(TNativeBinding& B, VARIANT* Out, F&& Function) const
			{
				TVariantValue Value;
				const auto Code = Forward(B,
					[&](IAccessible& Object)
					{
						return Function(Object, &Value.Value);
					});
				if (SUCCEEDED(Code))
					*Out = std::exchange(Value.Value, VARIANT{});
				return Code;
			}

			HRESULT CopyTo(TNativeBinding& B, IDispatch** Out) const
			{
				ComPtr<IDispatch> Value;
				const auto Code = Forward(B,
					[&](IAccessible& Object)
					{
						return Object.QueryInterface(IID_PPV_ARGS(&Value));
					});
				if (SUCCEEDED(Code))
					*Out = Value.Detach();
				return Code;
			}

		private:
			HWND Window_, Parent_;
			TComponentRef<TWinControl> Control_;
			std::uint64_t Generation_;
			std::shared_ptr<TNativeAccessibleWindowLifetime> Lifetime_;
			ComPtr<IAccessible> Object_;
		};

		struct TNativeProvider::TMsaaTarget
		{
			ComPtr<TNativeProvider> Provider;
			std::optional<TNativeMsaaWindow> Window;

			TNativeProvider* operator->() const
			{
				return Provider.Get();
			}

			HRESULT CopyTo(TNativeBinding& B, IDispatch** Out) const
			{
				if (Window)
					return Window->CopyTo(B, Out);
				ComPtr<IDispatch> Value;
				const auto Code = Provider.CopyTo(Value.GetAddressOf());
				const auto Binding = Provider->Binding_.lock();
				if (!B.Current() || !Binding || !Binding->Current())
					throw TUnavailable{};
				if (SUCCEEDED(Code))
					*Out = Value.Detach();
				return Code;
			}
		};

		TNativeProvider::TMsaaTarget TNativeProvider::Target(TNativeBinding& B, VARIANT Child)
		{
			if (Child.vt != VT_I4 || Child.lVal < 0)
				return {};
			if (Child.lVal == CHILDID_SELF)
				return { ComPtr<TNativeProvider>(this), {} };
			const auto View = B.Source();
			const auto Native = View->Adapter->NativeChild(B.SemanticPart, Child.lVal);
			if (Native.Supported)
				return Native.Target ? ReferenceTarget(B, *Native.Target) : TMsaaTarget{};
			const auto Children = B.References();
			const auto Index = static_cast<std::size_t>(Child.lVal - 1);
			return Index < Children.size() ? ReferenceTarget(B, Children[Index]) : TMsaaTarget{};
		}

		TNativeProvider::TMsaaTarget TNativeProvider::ReferenceTarget(TNativeBinding& B, const TAccessibleReference& Reference)
		{
			const auto View = B.Source();
			if (View->Adapter->FragmentMember(*View, Reference))
				return { ExposedReference(Reference, B), {} };
			auto* Control = AccessibleWindow(Reference.Owner);
			if (!Control || !Control->GetHandle())
				throw TUnavailable{};
			return { {}, TNativeMsaaWindow(B, Control->GetHandle(), Control) };
		}

		template<class F>
		HRESULT TNativeProvider::CallChild(VARIANT Child, F&& Function)
		{
			return Call(true,
				[&](TNativeBinding& B) -> HRESULT
				{
					const auto Member = Target(B, Child);
					return Member.Provider || Member.Window ? Function(B, Member) : E_INVALIDARG;
				});
		}

		HRESULT TNativeProvider::QueryInterface(REFIID Id, void** Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			if (Id == IID_IUnknown || Id == __uuidof(IRawElementProviderSimple))
				*Out = static_cast<IRawElementProviderSimple*>(this);
			else if (Id == IID_IAccessible || Id == IID_IDispatch)
				*Out = static_cast<IAccessible*>(this);
			else if (Id == __uuidof(IRawElementProviderFragment))
				*Out = static_cast<IRawElementProviderFragment*>(this);
			else if (Id == __uuidof(IRawElementProviderFragmentRoot) && Policy_.FragmentRoot)
				*Out = static_cast<IRawElementProviderFragmentRoot*>(this);
			else if (Id == __uuidof(ILegacyIAccessibleProvider))
				*Out = static_cast<ILegacyIAccessibleProvider*>(this);
			else if (Id == __uuidof(IInvokeProvider))
				*Out = static_cast<IInvokeProvider*>(this);
			else if (Id == __uuidof(IValueProvider))
				*Out = static_cast<IValueProvider*>(this);
			else if (Id == __uuidof(IRangeValueProvider))
				*Out = static_cast<IRangeValueProvider*>(&RangeValue_);
			else if (Id == __uuidof(IScrollProvider))
				*Out = static_cast<IScrollProvider*>(this);
			else if (Id == __uuidof(ISelectionProvider))
				*Out = static_cast<ISelectionProvider*>(this);
			else if (Id == __uuidof(ISelectionItemProvider))
				*Out = static_cast<ISelectionItemProvider*>(this);
			else if (Id == __uuidof(IScrollItemProvider))
				*Out = static_cast<IScrollItemProvider*>(this);
			else if (Id == __uuidof(IMultipleViewProvider))
				*Out = static_cast<IMultipleViewProvider*>(this);
			else if (Id == __uuidof(IExpandCollapseProvider))
				*Out = static_cast<IExpandCollapseProvider*>(this);
			else if (Id == __uuidof(IToggleProvider))
				*Out = static_cast<IToggleProvider*>(this);
			else if (Id == __uuidof(IGridProvider))
				*Out = static_cast<IGridProvider*>(this);
			else if (Id == __uuidof(IGridItemProvider))
				*Out = static_cast<IGridItemProvider*>(this);
			else if (Id == __uuidof(ITableProvider))
				*Out = static_cast<ITableProvider*>(this);
			else if (Id == __uuidof(IItemContainerProvider))
				*Out = static_cast<IItemContainerProvider*>(this);
			else if (Id == __uuidof(IVirtualizedItemProvider))
				*Out = static_cast<IVirtualizedItemProvider*>(this);
			else if (Id == __uuidof(ITableItemProvider))
				*Out = static_cast<ITableItemProvider*>(this);
			else
			{
				TObservation O{ "qi" };
				O.Interface = Id;
				O.Code = E_NOINTERFACE;
				O.Canonical = static_cast<IRawElementProviderSimple*>(this);
				O.Accessible = static_cast<IAccessible*>(this);
				Observe(O);
				return E_NOINTERFACE;
			}
			TObservation O{ "qi" };
			O.Interface = Id;
			O.Returned = *Out;
			O.Canonical = static_cast<IRawElementProviderSimple*>(this);
			O.Accessible = static_cast<IAccessible*>(this);
			Observe(O);
			AddRef();
			return S_OK;
		}

		HRESULT TNativeProvider::get_ProviderOptions(ProviderOptions* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			if (IdentityRevoked())
			{
				*Out = static_cast<ProviderOptions>(0);
				return UIA_E_ELEMENTNOTAVAILABLE;
			}
			*Out = static_cast<ProviderOptions>(
				ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading | ProviderOptions_HasNativeIAccessible);
			if (OwnsSetFocus_)
				*Out = static_cast<ProviderOptions>(*Out | ProviderOptions_ProviderOwnsSetFocus);
			return S_OK;
		}

		HRESULT TNativeProvider::GetPatternProvider(PATTERNID Id, IUnknown** Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			return Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					const auto Pattern = AccessiblePatternFromProtocol(Id);
					if (!Pattern || !B.Patterns().Contains(*Pattern))
						return S_OK;
					if (*Pattern == TAccessiblePattern::Legacy)
					{
						*Out = static_cast<ILegacyIAccessibleProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::Invoke)
					{
						*Out = static_cast<IInvokeProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::Value)
					{
						*Out = static_cast<IValueProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::RangeValue)
					{
						*Out = static_cast<IRangeValueProvider*>(&RangeValue_);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::Scroll)
					{
						*Out = static_cast<IScrollProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::Selection)
					{
						*Out = static_cast<ISelectionProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::SelectionItem)
					{
						*Out = static_cast<ISelectionItemProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::ScrollItem)
					{
						*Out = static_cast<IScrollItemProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::MultipleView)
					{
						*Out = static_cast<IMultipleViewProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::Toggle)
					{
						*Out = static_cast<IToggleProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::ExpandCollapse)
					{
						*Out = static_cast<IExpandCollapseProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::ItemContainer)
					{
						*Out = static_cast<IItemContainerProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::VirtualizedItem)
					{
						*Out = static_cast<IVirtualizedItemProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::Grid)
					{
						*Out = static_cast<IGridProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::GridItem)
					{
						*Out = static_cast<IGridItemProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::Table)
					{
						*Out = static_cast<ITableProvider*>(this);
						AddRef();
						return S_OK;
					}
					if (*Pattern == TAccessiblePattern::TableItem)
					{
						*Out = static_cast<ITableItemProvider*>(this);
						AddRef();
						return S_OK;
					}
					return UIA_E_NOTSUPPORTED;
				});
		}

		HRESULT TNativeProvider::GetPropertyValue(PROPERTYID Id, VARIANT* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			VariantInit(Out);
			if (IdentityRevoked())
				return UIA_E_ELEMENTNOTAVAILABLE;
			if (!Policy_.NativeHandle && Id == UIA_NativeWindowHandlePropertyId)
			{
				Out->vt = VT_I4;
				Out->lVal = 0;
				return S_OK;
			}
			return Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					if (const auto Pattern = AccessiblePatternFromAvailability(Id))
					{
						const auto Supported = B.Patterns().Contains(*Pattern);
						Out->vt = VT_BOOL;
						Out->boolVal = Supported ? VARIANT_TRUE : VARIANT_FALSE;
						return S_OK;
					}
					const auto S = B.Read();
					if (ReadAccessibleProperty(S, Id, *Out))
						return S_OK;
					switch (Id)
					{
						case UIA_FrameworkIdPropertyId:
							Out->vt = VT_BSTR;
							return CopyAccessibleText(L"DCL", &Out->bstrVal);
						case UIA_AutomationIdPropertyId:
						{
							if (!S.AutomationId.empty())
							{
								Out->vt = VT_BSTR;
								return CopyAccessibleText(S.AutomationId, &Out->bstrVal);
							}
							const auto Name = B.DomainRoot ? B.Owner.Get()->GetName() : std::string_view{};
							const std::wstring Wide(Name.begin(), Name.end());
							Out->vt = VT_BSTR;
							return CopyAccessibleText(Wide, &Out->bstrVal);
						}
						case UIA_NativeWindowHandlePropertyId:
							Out->vt = VT_I4;
							Out->lVal = Policy_.NativeHandle ? HandleToLong(B.Window) : 0;
							break;
						default:
							break;
					}
					return S_OK;
				});
		}

		HRESULT TNativeProvider::get_HostRawElementProvider(IRawElementProviderSimple** Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			if (IdentityRevoked())
				return UIA_E_ELEMENTNOTAVAILABLE;
			if (!Policy_.NativeIdentity)
				return S_OK;
			const bool Destroyed = WindowLifetime_->DestroyNotificationCompleted.load(std::memory_order_acquire);
			const auto Code = Destroyed
				? (DestructionOwned_ && AccessibleDisconnectDepth && DestructionHost_ ? DestructionHost_.CopyTo(Out) : UIA_E_ELEMENTNOTAVAILABLE)
				: UiaHostProviderFromHwnd(IdentityWindow_, Out);
			if (!Destroyed)
				ObserveLifecycle("host-lookup", Code);
			ObserveLifecycle("identity-host", Code);
			return Code;
		}

		HRESULT TNativeProvider::Navigate(NavigateDirection Direction, IRawElementProviderFragment** Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			if (IdentityRevoked())
				return UIA_E_ELEMENTNOTAVAILABLE;
			if (IdentityRoot_ && Direction == NavigateDirection_Parent)
			{
				const auto B = Binding_.lock();
				const auto Root = static_cast<const TNativeProvider*>(IdentityRoot_.Get())->Binding_.lock();
				if (!B || !B->Alive.load(std::memory_order_acquire) || !Root || !Root->Alive.load(std::memory_order_acquire))
				{
					return IdentityRoot_.CopyTo(Out);
				}
			}
			return Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					if (Direction < NavigateDirection_Parent || Direction > NavigateDirection_LastChild)
						return E_INVALIDARG;
					ComPtr<TNativeProvider> Target;
					if (Direction == NavigateDirection_PreviousSibling || Direction == NavigateDirection_NextSibling)
					{
						const auto Sibling = B.Source()->Adapter->Sibling(B.SemanticPart, Direction == NavigateDirection_NextSibling);
						if (Sibling.Supported)
						{
							if (Sibling.Target)
							{
								Target = ExposedReference(*Sibling.Target, B);
								*Out = static_cast<IRawElementProviderFragment*>(Target.Get());
								(*Out)->AddRef();
							}
							return S_OK;
						}
					}
					if (Direction == NavigateDirection_FirstChild || Direction == NavigateDirection_LastChild)
					{
						const auto Children = B.References(true);
						if (!Children.empty())
							Target = ExposedReference(Direction == NavigateDirection_FirstChild ? Children.front() : Children.back(), B);
					}
					else if (IdentityRoot_)
					{
						const auto Parent = B.Parent();
						if (Direction == NavigateDirection_Parent)
							Target = Parent;
						else if (Parent)
						{
							const auto ParentBinding = Parent->Binding_.lock();
							if (!ParentBinding)
								return UIA_E_ELEMENTNOTAVAILABLE;
							const auto Siblings = ParentBinding->References(true);
							const auto Found = std::find_if(Siblings.begin(), Siblings.end(),
								[&](const auto& Ref)
								{
									return Ref.Owner.GetIdentity() == B.Owner.GetIdentity() && Ref.Part == B.SemanticPart;
								});
							if (Found == Siblings.end())
								return UIA_E_ELEMENTNOTAVAILABLE;
							if (Direction == NavigateDirection_PreviousSibling && Found != Siblings.begin())
								Target = ExposedReference(*(Found - 1), *ParentBinding);
							if (Direction == NavigateDirection_NextSibling && Found + 1 != Siblings.end())
								Target = ExposedReference(*(Found + 1), *ParentBinding);
						}
					}
					if (Target)
					{
						*Out = static_cast<IRawElementProviderFragment*>(Target.Get());
						(*Out)->AddRef();
					}
					return S_OK;
				});
		}

		HRESULT TNativeProvider::GetRuntimeId(SAFEARRAY** Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			if (IdentityRevoked())
				return UIA_E_ELEMENTNOTAVAILABLE;
			if (!Policy_.NativeIdentity)
			{
				auto Array = SafeArrayCreateVector(VT_I4, 0, static_cast<ULONG>(Runtime_.size()));
				if (!Array)
					return E_OUTOFMEMORY;
				for (LONG I = 0; I < static_cast<LONG>(Runtime_.size()); ++I)
				{
					LONG Value = Runtime_[I];
					const auto Code = SafeArrayPutElement(Array, &I, &Value);
					if (FAILED(Code))
					{
						SafeArrayDestroy(Array);
						return Code;
					}
				}
				*Out = Array;
			}
			const auto Code = S_OK;
			TObservation O{ "identity-runtime" };
			O.Canonical = static_cast<IRawElementProviderSimple*>(this);
			O.Code = Code;
			Observe(O);
			return Code;
		}

		HRESULT TNativeProvider::get_BoundingRectangle(UiaRect* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = {};
			return Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					const auto Bounds = B.Read().Bounds;
					*Out = { Bounds.X, Bounds.Y, Bounds.Width, Bounds.Height };
					return S_OK;
				});
		}

		HRESULT TNativeProvider::GetEmbeddedFragmentRoots(SAFEARRAY** Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			return Call(false,
				[](TNativeBinding&) -> HRESULT
				{
					return S_OK;
				});
		}

		HRESULT TNativeProvider::TakeFocus()
		{
			const auto Code = Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					TNativeAccessibilityAccess::ObserveFocus("provider-focus-admission", *B.Input.Get(), B.Window, B.Part);
					const auto& Host = *B.Input.Get();
					if (Host.GetMode() == TCreationMode::Runtime && !TFormAccess::Input(Host))
						return UIA_E_INVALIDOPERATION;
					const auto S = B.Read();
					if (!S.Enabled)
						return UIA_E_ELEMENTNOTENABLED;
					const auto Source = B.Source();
					if (!S.Focusable || !Source->Adapter->FocusAllowed(*Source, B.SemanticPart))
						return UIA_E_INVALIDOPERATION;
					return DispatchCommand(B, TAccessibleOperation::FocusInternal);
				});
			ObserveLifecycle("provider-focus-result", Code);
			return Code;
		}

		HRESULT TNativeProvider::SetFocus()
		{
			return (!Policy_.NativeFocusOwner || OwnsSetFocus_)
				? TakeFocus()
				: Call(false,
					  [](TNativeBinding& B) -> HRESULT
					  {
						  const auto S = B.Read();
						  if (!S.Enabled)
							  return UIA_E_ELEMENTNOTENABLED;
						  if (!S.Focusable || !TNativeAccessibilityAccess::CanFocus(*B.Input.Get()))
							  return UIA_E_INVALIDOPERATION;
						  TNativeAccessibilityAccess::ObserveFocus("provider-focus-native-noop", *B.Input.Get(), B.Window);
						  return S_OK;
					  });
		}

		HRESULT TNativeProvider::get_FragmentRoot(IRawElementProviderFragmentRoot** Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			if (IdentityRevoked())
				return UIA_E_ELEMENTNOTAVAILABLE;
			if (IdentityRoot_)
				return IdentityRoot_.CopyTo(Out);
			return Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					const auto Root = B.RootBinding();
					*Out = static_cast<IRawElementProviderFragmentRoot*>(Root->Provider.Get());
					(*Out)->AddRef();
					return S_OK;
				});
		}

		bool ContainsPoint(const TAccessibleSnapshot& S, double X, double Y)
		{
			return S.Visible && !S.Offscreen && X >= S.Bounds.X && Y >= S.Bounds.Y && X < S.Bounds.X + S.Bounds.Width &&
				Y < S.Bounds.Y + S.Bounds.Height;
		}

		bool AccessibleFocusWithin(const TNativeAccessiblePresentationSource& Source)
		{
			const auto Focus = ::GetFocus();
			if (!Focus)
				return false;
			const auto Within = [&](HWND Window)
			{
				return Focus == Window || IsChild(Window, Focus) != FALSE;
			};
			return Within(Source.Window) || (Source.Kind == TNativeAccessibleSourceKind::OwnedWindow && Within(Source.Input.Get()->GetHandle()));
		}

		ComPtr<TNativeProvider> AccessibleMemberTarget(TNativeBinding& B, bool Focus, double X = 0, double Y = 0)
		{
			const auto Source = B.Source();
			const auto Target =
				Focus ? Source->Adapter->FocusTarget(*Source, B.SemanticPart) : Source->Adapter->HitTarget(*Source, B.SemanticPart, X, Y);
			if (!B.Current())
				throw TUnavailable{};
			if (!Target)
				return {};
			auto Provider = ExposedRoute(*Target, B);
			if (!B.Current())
				throw TUnavailable{};
			return Provider;
		}

		HRESULT TNativeProvider::ElementProviderFromPoint(double X, double Y, IRawElementProviderFragment** Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			if (!std::isfinite(X) || !std::isfinite(Y))
				return E_INVALIDARG;
			const auto Code = Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					if (ContainsPoint(B.Read(), X, Y))
					{
						if (const auto Hit = AccessibleMemberTarget(B, false, X, Y))
							return Hit.CopyTo(Out);
						*Out = static_cast<IRawElementProviderFragment*>(this);
						AddRef();
					}
					return S_OK;
				});
#ifdef DCL_RUNTIME_INSTRUMENTED
			ObserveAnswer("point-answer", Code, *Out ? static_cast<TNativeProvider*>(*Out) : nullptr);
#endif
			return Code;
		}

		HRESULT TNativeProvider::GetFocus(IRawElementProviderFragment** Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			const auto Code = Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					if (!AccessibleFocusWithin(*B.Source()))
						return S_OK;
					if (const auto Focused = AccessibleMemberTarget(B, true))
						return Focused.CopyTo(Out);
					if (B.Read().Focused)
					{
						*Out = static_cast<IRawElementProviderFragment*>(this);
						AddRef();
					}
					return S_OK;
				});
#ifdef DCL_RUNTIME_INSTRUMENTED
			ObserveAnswer("focus-answer", Code, *Out ? static_cast<TNativeProvider*>(*Out) : nullptr);
#endif
			return Code;
		}

		ComPtr<IAccessible> NativeReadObject(HWND Window)
		{
			ComPtr<IAccessible> Result;
			CheckProtocol(CreateStdAccessibleObject(Window, OBJID_CLIENT, IID_PPV_ARGS(&Result)), "CreateStdAccessibleObject reads");
			return Result;
		}

		HRESULT AccessibleWindowTarget(TNativeBinding& B, HWND Window, VARIANT* Out)
		{
			const auto Source = B.Source();
			const auto Member = Source->Adapter->OwnedWindow(*Source, Window);
			if (!B.Current())
				throw TUnavailable{};
			if (Member)
			{
				if (!Source->Adapter->FragmentMember(*Source, *Member))
					throw TUnavailable{};
				const auto Route = Source->Adapter->Resolve(*Source, *Member);
				const auto View = Route.Source.lock();
				const auto Root = Source->FragmentRoot.lock();
				if (!View || View->Window != Window || !View->Current() || View->FragmentRoot.lock() != (Root ? Root : Source) || !B.Current())
					throw TUnavailable{};
				const auto Provider = ExposedRoute(Route, B);
				Out->vt = VT_DISPATCH;
				Out->pdispVal = static_cast<IAccessible*>(Provider.Get());
				Provider->AddRef();
				return S_OK;
			}
			const TNativeMsaaWindow Target(B, Window);
			ComPtr<IDispatch> Object;
			const auto Code = Target.CopyTo(B, &Object);
			if (FAILED(Code))
				return Code;
			Out->vt = VT_DISPATCH;
			Out->pdispVal = Object.Detach();
			return S_OK;
		}

		bool AccessibleLogicalWindowMember(TNativeBinding& B, HWND Window)
		{
			const auto Source = B.Source();
			const auto Member = Source->Adapter->OwnedWindow(*Source, Window);
			if (!B.Current())
				throw TUnavailable{};
			if (!Member)
				return false;
			if (!Source->Adapter->FragmentMember(*Source, *Member))
				throw TUnavailable{};
			auto Route = Source->Adapter->Resolve(*Source, *Member).Source.lock();
			if (!Route || !Route->Current() || Route->Window != Window || !B.Current())
				throw TUnavailable{};
			for (; Route; Route = Route->Anchor.lock())
				if (Route->Kind == TNativeAccessibleSourceKind::LogicalWindow)
					return true;
			return false;
		}

		HWND AccessibleChildWindowAt(HWND Root, long X, long Y)
		{
			auto Window = Root;
			for (;;)
			{
				POINT Point{ X, Y };
				if (!ScreenToClient(Window, &Point))
					throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "ScreenToClient accessible child");
				const auto Child = ChildWindowFromPointEx(Window, Point, CWP_SKIPINVISIBLE);
				if (!Child || Child == Window)
					return Window == Root ? nullptr : Window;
				Window = Child;
			}
		}

		HRESULT TNativeProvider::GetTypeInfoCount(UINT* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = 0;
			return Call(true,
				[&](TNativeBinding&) -> HRESULT
				{
					*Out = 1;
					return S_OK;
				});
		}

		HRESULT TNativeProvider::GetTypeInfo(UINT Index, LCID Locale, ITypeInfo** Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			return Call(true,
				[&](TNativeBinding& B) -> HRESULT
				{
					if (Index)
						return DISP_E_BADINDEX;
					return NativeReadObject(B.Window)->GetTypeInfo(0, Locale, Out);
				});
		}

		HRESULT TNativeProvider::GetIDsOfNames(REFIID Id, LPOLESTR* Names, UINT Count, LCID Locale, DISPID* Out)
		{
			if (Id != IID_NULL)
				return DISP_E_UNKNOWNINTERFACE;
			if (!Names || !Out || !Count || Count > 16384)
				return E_INVALIDARG;
			return Call(true,
				[&](TNativeBinding& B) -> HRESULT
				{
					ComPtr<ITypeInfo> Type;
					CheckProtocol(NativeReadObject(B.Window)->GetTypeInfo(0, Locale, &Type), "Accessible type information");
					return Type->GetIDsOfNames(Names, Count, Out);
				});
		}

		HRESULT TNativeProvider::Invoke(
			DISPID Id, REFIID Interface, LCID Locale, WORD Flags, DISPPARAMS* Parameters, VARIANT* Result, EXCEPINFO* Exception, UINT* Argument)
		{
			if (Interface != IID_NULL)
				return DISP_E_UNKNOWNINTERFACE;
			if (!Parameters)
				return E_INVALIDARG;
			return Call(true,
				[&](TNativeBinding& B) -> HRESULT
				{
					ComPtr<ITypeInfo> Type;
					CheckProtocol(NativeReadObject(B.Window)->GetTypeInfo(0, Locale, &Type), "Accessible dispatch type information");
					return DispInvoke(static_cast<IAccessible*>(this), Type.Get(), Id, Flags, Parameters, Result, Exception, Argument);
				});
		}

		HRESULT TNativeProvider::get_accParent(IDispatch** Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			return Call(true,
				[&](TNativeBinding& B) -> HRESULT
				{
					if (const auto Address = B.Source()->Adapter->NativeChildAddress(B.SemanticPart))
						return ReferenceTarget(B, { B.Owner, Address->Container }).CopyTo(B, Out);
					if (auto Parent = B.Parent())
						return Parent.CopyTo(Out);
					// The client-area root's containing window belongs to the platform.
					return NativeReadObject(B.Window)->get_accParent(Out);
				});
		}

		HRESULT TNativeProvider::get_accChildCount(long* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = 0;
			return Call(true,
				[&](TNativeBinding& B) -> HRESULT
				{
					const auto Count = B.Source()->Adapter->NativeChildCount(B.SemanticPart);
					*Out = Count ? *Count : static_cast<long>(B.References().size());
					return S_OK;
				});
		}

		HRESULT TNativeProvider::get_accChild(VARIANT Child, IDispatch** Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			return CallChild(Child,
				[&](TNativeBinding& B, const TMsaaTarget& Member) -> HRESULT
				{
					return Child.lVal == CHILDID_SELF ? S_FALSE : Member.CopyTo(B, Out);
				});
		}

		HRESULT TNativeProvider::Text(
			VARIANT Child, BSTR* Out, std::wstring TAccessibleSnapshot::* Member, HRESULT (STDMETHODCALLTYPE IAccessible::*Read)(VARIANT, BSTR*))
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			return CallChild(Child,
				[&](TNativeBinding& B, const TMsaaTarget& Target) -> HRESULT
				{
					if (Target.Window)
						return Target.Window->ReadText(B, Out,
							[&](IAccessible& Object, BSTR* Value)
							{
								return (Object.*Read)(AccessibleSelf(), Value);
							});
					const auto S = Target->Snapshot();
					return CopyAccessibleText(S.*Member, Out);
				});
		}

		HRESULT TNativeProvider::get_accName(VARIANT Child, BSTR* Out)
		{
			return Text(Child, Out, &TAccessibleSnapshot::Name, &IAccessible::get_accName);
		}

		HRESULT TNativeProvider::get_accValue(VARIANT Child, BSTR* Out)
		{
			return Text(Child, Out, &TAccessibleSnapshot::Value, &IAccessible::get_accValue);
		}

		HRESULT TNativeProvider::get_accDescription(VARIANT Child, BSTR* Out)
		{
			return Text(Child, Out, &TAccessibleSnapshot::Description, &IAccessible::get_accDescription);
		}

		HRESULT TNativeProvider::get_accRole(VARIANT Child, VARIANT* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			VariantInit(Out);
			return CallChild(Child,
				[&](TNativeBinding& B, const TMsaaTarget& Target) -> HRESULT
				{
					if (Target.Window)
						return Target.Window->ReadVariant(B, Out,
							[&](IAccessible& Object, VARIANT* Value)
							{
								return Object.get_accRole(AccessibleSelf(), Value);
							});
					const auto S = Target->Snapshot();
					Out->vt = VT_I4;
					Out->lVal = AccessibleLegacyRole(S.Role);
					return S_OK;
				});
		}

		HRESULT TNativeProvider::get_accState(VARIANT Child, VARIANT* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			VariantInit(Out);
			return CallChild(Child,
				[&](TNativeBinding& B, const TMsaaTarget& Target) -> HRESULT
				{
					if (Target.Window)
						return Target.Window->ReadVariant(B, Out,
							[&](IAccessible& Object, VARIANT* Value)
							{
								return Object.get_accState(AccessibleSelf(), Value);
							});
					const auto S = Target->Snapshot();
					Out->vt = VT_I4;
					Out->lVal = AccessibleLegacyState(S);
					return S_OK;
				});
		}

		HRESULT TNativeProvider::get_accHelp(VARIANT Child, BSTR* Out)
		{
			return Text(Child, Out, &TAccessibleSnapshot::HelpText, &IAccessible::get_accHelp);
		}

		HRESULT TNativeProvider::get_accHelpTopic(BSTR* File, VARIANT Child, long* Topic)
		{
			if (!File || !Topic)
				return E_INVALIDARG;
			*File = nullptr;
			*Topic = 0;
			return CallChild(Child,
				[&](TNativeBinding& B, const TMsaaTarget& Target) -> HRESULT
				{
					if (Target.Window)
					{
						long Value = 0;
						const auto Code = Target.Window->ReadText(B, File,
							[&](IAccessible& Object, BSTR* Name)
							{
								return Object.get_accHelpTopic(Name, AccessibleSelf(), &Value);
							});
						if (SUCCEEDED(Code))
							*Topic = Value;
						return Code;
					}
					(void)Target->Snapshot();
					return S_FALSE;
				});
		}

		HRESULT TNativeProvider::get_accKeyboardShortcut(VARIANT Child, BSTR* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			return CallChild(Child,
				[&](TNativeBinding& B, const TMsaaTarget& Target) -> HRESULT
				{
					if (Target.Window)
						return Target.Window->ReadText(B, Out,
							[&](IAccessible& Object, BSTR* Value)
							{
								return Object.get_accKeyboardShortcut(AccessibleSelf(), Value);
							});
					const auto S = Target->Snapshot();
					const auto& Key = S.AccessKey.empty() ? S.KeyboardShortcut : S.AccessKey;
					return Key.empty() ? S_FALSE : CopyAccessibleText(Key, Out);
				});
		}

		HRESULT TNativeProvider::get_accFocus(VARIANT* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			VariantInit(Out);
			return Call(true,
				[&](TNativeBinding& B) -> HRESULT
				{
					const auto Source = B.Source();
					if (!AccessibleFocusWithin(*Source))
						return S_OK;
					const auto Focus = ::GetFocus();
					if (B.SemanticPart == Source->RootPart && Source->Kind != TNativeAccessibleSourceKind::Windowless &&
						IsChild(Source->Window, Focus))
					{
						if (Source->Kind != TNativeAccessibleSourceKind::WindowRoot || !AccessibleLogicalWindowMember(B, Focus))
							return AccessibleWindowTarget(B, Focus, Out);
					}
					if (const auto Member = AccessibleMemberTarget(B, true))
					{
						if (Member.Get() == this)
						{
							Out->vt = VT_I4;
							Out->lVal = CHILDID_SELF;
							return S_OK;
						}
						Out->vt = VT_DISPATCH;
						Out->pdispVal = static_cast<IAccessible*>(Member.Get());
						Member->AddRef();
						return S_OK;
					}
					if (B.Read().Focused)
					{
						Out->vt = VT_I4;
						Out->lVal = CHILDID_SELF;
					}
					return S_OK;
				});
		}

		HRESULT TNativeProvider::get_accSelection(VARIANT* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			VariantInit(Out);
			return Call(true,
				[&](TNativeBinding& B) -> HRESULT
				{
					const auto Selected = B.Selection();
					if (Selected.empty())
						return S_OK;
					std::vector<ComPtr<IDispatch>> Items;
					Items.reserve(Selected.size());
					for (const auto& Ref : Selected)
					{
						const auto Provider = ExposedReference(Ref, B);
						ComPtr<IDispatch> Item;
						CheckProtocol(Provider.As(&Item), "Accessible selected dispatch");
						Items.push_back(std::move(Item));
					}
					if (Items.size() == 1)
					{
						Out->vt = VT_DISPATCH;
						Out->pdispVal = Items.front().Detach();
					}
					else
					{
						Out->vt = VT_UNKNOWN;
						Out->punkVal = new TSelectionEnumerator(std::move(Items));
					}
					return S_OK;
				});
		}

		HRESULT TNativeProvider::get_accDefaultAction(VARIANT Child, BSTR* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			return CallChild(Child,
				[&](TNativeBinding& B, const TMsaaTarget& Target) -> HRESULT
				{
					if (Target.Window)
						return Target.Window->ReadText(B, Out,
							[&](IAccessible& Object, BSTR* Value)
							{
								return Object.get_accDefaultAction(AccessibleSelf(), Value);
							});
					const auto S = Target->Snapshot();
					const auto Action = S.Patterns.Contains(TAccessiblePattern::Invoke) ? L"Invoke"
						: S.Patterns.Contains(TAccessiblePattern::SelectionItem)        ? L"Select"
						: S.Patterns.Contains(TAccessiblePattern::ExpandCollapse)
						? (S.Expand == TAccessibleExpandState::Expanded ? L"Collapse" : L"Expand")
						: L"";
					return CopyAccessibleText(Action, Out);
				});
		}

		HRESULT TNativeProvider::accSelect(long Flags, VARIANT Child)
		{
			return CallChild(Child,
				[&](TNativeBinding& B, const TMsaaTarget& Provider) -> HRESULT
				{
					if (Provider.Window)
						return Provider.Window->Forward(B,
							[&](IAccessible& Object)
							{
								return Object.accSelect(Flags, AccessibleSelf());
							});
					(void)Provider->Snapshot();
					if (!Flags ||
						(Flags &
							~(SELFLAG_TAKEFOCUS | SELFLAG_TAKESELECTION | SELFLAG_EXTENDSELECTION | SELFLAG_ADDSELECTION | SELFLAG_REMOVESELECTION)))
						return E_INVALIDARG;
					std::optional<TAccessibleOperation> Operation;
					if (Flags == SELFLAG_TAKESELECTION)
						Operation = TAccessibleOperation::Select;
					if (Flags == SELFLAG_ADDSELECTION)
						Operation = TAccessibleOperation::AddToSelection;
					if (Flags == SELFLAG_REMOVESELECTION)
						Operation = TAccessibleOperation::RemoveFromSelection;
					if (Operation)
					{
						const auto Result = Provider->SelectItem(*Operation);
						return Result == UIA_E_ELEMENTNOTAVAILABLE ? CO_E_OBJNOTCONNECTED : Result;
					}
					if (Flags == SELFLAG_TAKEFOCUS)
					{
						const auto Result = Provider->TakeFocus();
						return Result == UIA_E_ELEMENTNOTAVAILABLE ? CO_E_OBJNOTCONNECTED : Result;
					}
					return UIA_E_NOTSUPPORTED;
				});
		}

		HRESULT TNativeProvider::accLocation(long* X, long* Y, long* Width, long* Height, VARIANT Child)
		{
			if (!X || !Y || !Width || !Height)
				return E_INVALIDARG;
			*X = *Y = *Width = *Height = 0;
			return CallChild(Child,
				[&](TNativeBinding& B, const TMsaaTarget& Target) -> HRESULT
				{
					if (Target.Window)
					{
						std::array<long, 4> Value{};
						const auto Code = Target.Window->Forward(B,
							[&](IAccessible& Object)
							{
								return Object.accLocation(&Value[0], &Value[1], &Value[2], &Value[3], AccessibleSelf());
							});
						if (SUCCEEDED(Code))
						{
							*X = Value[0];
							*Y = Value[1];
							*Width = Value[2];
							*Height = Value[3];
						}
						return Code;
					}
					const auto R = Target->Snapshot().Bounds;
					*X = static_cast<long>(R.X);
					*Y = static_cast<long>(R.Y);
					*Width = static_cast<long>(R.Width);
					*Height = static_cast<long>(R.Height);
					return S_OK;
				});
		}

		HRESULT TNativeProvider::accNavigate(long Direction, VARIANT Start, VARIANT* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			VariantInit(Out);
			return CallChild(Start,
				[&](TNativeBinding& B, const TMsaaTarget& Source) -> HRESULT
				{
					if (Source.Window)
						return Source.Window->ReadVariant(B, Out,
							[&](IAccessible& Object, VARIANT* Value)
							{
								return Object.accNavigate(Direction, AccessibleSelf(), Value);
							});
					const auto Binding = Source->Binding_.lock();
					if (!Binding || !Binding->Current())
						throw TUnavailable{};
					ComPtr<IDispatch> Destination;
					const auto Native = Binding->Source()->Adapter->NavigateNativeChildren(Binding->SemanticPart, Direction);
					if (Native.Supported)
					{
						if (Native.Target)
						{
							const auto Code = ReferenceTarget(*Binding, *Native.Target).CopyTo(*Binding, &Destination);
							if (FAILED(Code))
								return Code;
						}
					}
					else if (Direction == NAVDIR_FIRSTCHILD || Direction == NAVDIR_LASTCHILD)
					{
						const auto Children = Binding->References();
						if (!Children.empty())
						{
							const auto& Ref = Direction == NAVDIR_FIRSTCHILD ? Children.front() : Children.back();
							const auto Code = ReferenceTarget(*Binding, Ref).CopyTo(*Binding, &Destination);
							if (FAILED(Code))
								return Code;
						}
					}
					else if (Direction == NAVDIR_NEXT || Direction == NAVDIR_PREVIOUS)
					{
						if (auto Parent = Binding->Parent())
						{
							const auto P = Parent->Binding_.lock();
							if (!P || !P->Current())
								throw TUnavailable{};
							const auto Siblings = P->References();
							for (std::size_t I = 0; I < Siblings.size(); ++I)
								if (Siblings[I].Owner.GetIdentity() == Binding->Owner.GetIdentity() && Siblings[I].Part == Binding->SemanticPart)
								{
									if ((Direction == NAVDIR_NEXT && I + 1 < Siblings.size()) || (Direction == NAVDIR_PREVIOUS && I))
									{
										const auto& Ref = Siblings[Direction == NAVDIR_NEXT ? I + 1 : I - 1];
										const auto Code = ReferenceTarget(*P, Ref).CopyTo(*P, &Destination);
										if (FAILED(Code))
											return Code;
									}
									break;
								}
						}
					}
					else if (Direction != NAVDIR_UP && Direction != NAVDIR_DOWN && Direction != NAVDIR_LEFT && Direction != NAVDIR_RIGHT)
						return E_INVALIDARG;
					if (!B.Current() || !Binding->Current())
						throw TUnavailable{};
					if (!Destination)
						return S_FALSE;
					Out->vt = VT_DISPATCH;
					Out->pdispVal = Destination.Detach();
					return S_OK;
				});
		}

		HRESULT TNativeProvider::accHitTest(long X, long Y, VARIANT* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			VariantInit(Out);
			return Call(true,
				[&](TNativeBinding& B) -> HRESULT
				{
					if (!ContainsPoint(B.Read(), X, Y))
						return S_FALSE;
					const auto Source = B.Source();
					if (B.SemanticPart == Source->RootPart && Source->Kind != TNativeAccessibleSourceKind::Windowless)
						if (const auto Child = AccessibleChildWindowAt(Source->Window, X, Y))
						{
							if (Source->Kind != TNativeAccessibleSourceKind::WindowRoot || !AccessibleLogicalWindowMember(B, Child))
								return AccessibleWindowTarget(B, Child, Out);
						}
					if (const auto Member = AccessibleMemberTarget(B, false, X, Y))
					{
						if (Member.Get() == this)
						{
							Out->vt = VT_I4;
							Out->lVal = CHILDID_SELF;
							return S_OK;
						}
						Out->vt = VT_DISPATCH;
						Out->pdispVal = static_cast<IAccessible*>(Member.Get());
						Member->AddRef();
						return S_OK;
					}
					Out->vt = VT_I4;
					Out->lVal = CHILDID_SELF;
					return S_OK;
				});
		}

		HRESULT TNativeProvider::accDoDefaultAction(VARIANT Child)
		{
			return CallChild(Child,
				[&](TNativeBinding& B, const TMsaaTarget& Provider) -> HRESULT
				{
					if (Provider.Window)
						return Provider.Window->Forward(B,
							[&](IAccessible& Object)
							{
								return Object.accDoDefaultAction(AccessibleSelf());
							});
					const auto S = Provider->Snapshot();
					const auto Result = S.Patterns.Contains(TAccessiblePattern::Invoke) ? Provider->Invoke()
						: S.Patterns.Contains(TAccessiblePattern::SelectionItem)        ? Provider->Select()
						: S.Patterns.Contains(TAccessiblePattern::ExpandCollapse)
						? Provider->ChangeExpansion(S.Expand != TAccessibleExpandState::Expanded)
						: UIA_E_NOTSUPPORTED;
					return Result == UIA_E_ELEMENTNOTAVAILABLE ? CO_E_OBJNOTCONNECTED : Result;
				});
		}

		HRESULT TNativeProvider::get_ToggleState(ToggleState* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = ToggleState_Off;
			return Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					TVariantValue State;
					if (!ReadAccessibleProperty(B.Read(), UIA_ToggleToggleStatePropertyId, State.Value))
						return UIA_E_NOTSUPPORTED;
					*Out = static_cast<ToggleState>(State.Value.lVal);
					return S_OK;
				});
		}

		HRESULT TNativeProvider::Toggle()
		{
			return Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					const auto S = B.Read();
					if (!S.Patterns.Contains(TAccessiblePattern::Toggle) || !S.Toggle)
						return UIA_E_NOTSUPPORTED;
					if (!S.Enabled)
						return UIA_E_ELEMENTNOTENABLED;
					return DispatchCommand(B, TAccessibleOperation::Toggle);
				});
		}

		HRESULT TNativeProvider::get_ExpandCollapseState(ExpandCollapseState* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = ExpandCollapseState_Collapsed;
			return Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					TVariantValue State;
					if (!ReadAccessibleProperty(B.Read(), UIA_ExpandCollapseExpandCollapseStatePropertyId, State.Value))
						return UIA_E_NOTSUPPORTED;
					*Out = static_cast<ExpandCollapseState>(State.Value.lVal);
					return S_OK;
				});
		}

		HRESULT TNativeProvider::ChangeExpansion(bool Expanded)
		{
			return Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					const auto S = B.Read();
					if (!S.Patterns.Contains(TAccessiblePattern::ExpandCollapse) || !S.Expand)
						return UIA_E_NOTSUPPORTED;
					if (!S.Enabled)
						return UIA_E_ELEMENTNOTENABLED;
					if (S.Expand == TAccessibleExpandState::Leaf)
						return UIA_E_INVALIDOPERATION;
					const auto Target = Expanded ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed;
					if (S.Expand == Target)
						return S_OK;
					return DispatchCommand(B, Expanded ? TAccessibleOperation::Expand : TAccessibleOperation::Collapse);
				});
		}

		HRESULT TNativeProvider::Expand()
		{
			return ChangeExpansion(true);
		}

		HRESULT TNativeProvider::Collapse()
		{
			return ChangeExpansion(false);
		}

		HRESULT TNativeProvider::Invoke()
		{
			return Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					const auto S = B.Read();
					if (!S.Patterns.Contains(TAccessiblePattern::Invoke))
						return UIA_E_NOTSUPPORTED;
					if (!S.Enabled)
						return UIA_E_ELEMENTNOTENABLED;
					return DispatchCommand(B, TAccessibleOperation::Invoke);
				});
		}

		HRESULT TNativeProvider::put_accName(VARIANT Child, BSTR Value)
		{
			return CallChild(Child,
				[&](TNativeBinding& B, const TMsaaTarget& Target) -> HRESULT
				{
					if (Target.Window)
						return Target.Window->Forward(B,
							[&](IAccessible& Object)
							{
								return Object.put_accName(AccessibleSelf(), Value);
							});
					(void)Target->Snapshot();
					return Value ? E_NOTIMPL : E_INVALIDARG;
				});
		}

		HRESULT TNativeProvider::put_accValue(VARIANT Child, BSTR Value)
		{
			return CallChild(Child,
				[&](TNativeBinding& B, const TMsaaTarget& Target) -> HRESULT
				{
					if (Target.Window)
						return Target.Window->Forward(B,
							[&](IAccessible& Object)
							{
								return Object.put_accValue(AccessibleSelf(), Value);
							});
					if (!Value)
						return E_INVALIDARG;
					const auto Result = Target->WriteValue(std::wstring_view(Value, SysStringLen(Value)));
					return Result == UIA_E_ELEMENTNOTAVAILABLE ? CO_E_OBJNOTCONNECTED : Result;
				});
		}

		HRESULT TNativeProvider::SetValue(LPCWSTR Value)
		{
			if (!Value)
				return Call(false,
					[](TNativeBinding&) -> HRESULT
					{
						return E_INVALIDARG;
					});
			return WriteValue(Value);
		}

		HRESULT TNativeProvider::GetIAccessible(IAccessible** Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = nullptr;
			return Call(false,
				[&](TNativeBinding&) -> HRESULT
				{
					*Out = static_cast<IAccessible*>(this);
					AddRef();
					return S_OK;
				});
		}

		HRESULT TNativeProvider::get_ChildId(int* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = 0;
			return Call(false,
				[](TNativeBinding&) -> HRESULT
				{
					return S_OK;
				});
		}

		HRESULT TNativeProvider::get_Role(DWORD* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = 0;
			return Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					*Out = static_cast<DWORD>(AccessibleLegacyRole(B.Read().Role));
					return S_OK;
				});
		}

		HRESULT TNativeProvider::get_State(DWORD* Out)
		{
			if (!Out)
				return E_INVALIDARG;
			*Out = 0;
			return Call(false,
				[&](TNativeBinding& B) -> HRESULT
				{
					*Out = static_cast<DWORD>(AccessibleLegacyState(B.Read()));
					return S_OK;
				});
		}

#include "accessibility_native_selection.inc"
#include "accessibility_native_grid.inc"
#include "accessibility_native_value_scroll.inc"
#include "accessibility_native_range.inc"

		bool SameAccessibleNumber(double A, double B)
		{
			return A == B || (std::isnan(A) && std::isnan(B));
		}

		bool SameProtocolValue(const VARIANT& A, const VARIANT& B)
		{
			if (A.vt != B.vt)
				return false;
			switch (A.vt)
			{
				case VT_EMPTY:
					return true;
				case VT_BOOL:
					return A.boolVal == B.boolVal;
				case VT_I4:
					return A.lVal == B.lVal;
				case VT_R8:
					return SameAccessibleNumber(A.dblVal, B.dblVal);
				case VT_BSTR:
					return std::wstring_view(A.bstrVal, SysStringLen(A.bstrVal)) == std::wstring_view(B.bstrVal, SysStringLen(B.bstrVal));
				case VT_ARRAY | VT_R8:
					for (LONG I = 0; I < 4; ++I)
					{
						double Left = 0, Right = 0;
						CheckProtocol(SafeArrayGetElement(A.parray, &I, &Left), "Accessible old bounds");
						CheckProtocol(SafeArrayGetElement(B.parray, &I, &Right), "Accessible new bounds");
						if (Left != Right)
							return false;
					}
					return true;
				default:
					throw std::logic_error("Unsupported scalar accessible comparison.");
			}
		}

#include "accessibility_native_publication.inc"
	}

	TNativeAccessibleObservedReference TNativeAccessibilityAccess::PrepareObservedReference(
		TWinControl& Physical, const TAccessibleReference& Reference, bool Listening, TNativeAccessiblePreparationPhase Phase)
	{
		if (!Listening || AccessibleDisconnectDepth)
			return {};
		const auto Source = NativeSource(Physical);
		if (!Source || !Source->Current())
			throw TUnavailable{};
		const auto Root = EnsureDomain(Source, nullptr, Phase);
		if (!Root)
			throw TUnavailable{};
		const auto Provider = ExposedReference(Reference, *Root, TNativeReferenceUse::Protocol, nullptr, Phase);
		const auto Binding = Provider->Binding_.lock();
		if (!Binding || !Binding->Current() || !Root->Current())
			throw TUnavailable{};
		Binding->RootBinding()->PreparedForEvent = true;
		if (Phase == TNativeAccessiblePreparationPhase::BeforeChange)
			Root->PrepareSelectedProvider(Reference, Provider);
		return { { Binding->Source(), Binding->SemanticPart }, Binding->Presentation };
	}

	TNativeAccessibleObservedReference TNativeAccessibilityAccess::PrepareInvocationReference(
		TWinControl& Physical, const TAccessibleReference& Reference, bool Listening)
	{
		if (!Listening || AccessibleDisconnectDepth)
			return {};
		try
		{
			const auto Source = SourceState(Physical);
			if (!Source || !Source->Current())
				return {};
			const auto Root = Source->State->Root.lock();
			if (!Root || !Root->Current())
				return {};
			const auto Provider = ExposedReference(Reference, *Root, TNativeReferenceUse::Existing);
			if (!Provider)
				return {};
			const auto Binding = Provider->Binding_.lock();
			if (!Binding || !Binding->Current() || !Root->Current())
				return {};
			return { { Binding->Source(), Binding->SemanticPart }, Binding->Presentation };
		}
		catch (const TUnavailable&)
		{
			return {};
		}
	}

	void TNativeAccessibilityAccess::CompleteInvocation(const TNativeAccessibleObservedReference& Observed) noexcept
	{
		if (AccessibleDisconnectDepth)
			return;
		const auto Source = Observed.Reference.Source.lock();
		if (!Source)
			return;
		try
		{
			const auto Root = Source->State->Root.lock();
			if (!Root || Root->Presentation != Observed.Presentation || !Root->Current())
				return;
			const auto Binding = Observed.Reference.Part == Root->SemanticPart
				? Root
				: (Root->Parts.contains(Observed.Reference.Part) ? Root->Parts.at(Observed.Reference.Part) : nullptr);
			if (!Binding || !Binding->Current())
				return;
			const auto Coordinator = TAccessibilityAccess::Binding(*Source->Owner.Get());
			if (!Coordinator)
				return;
			const auto Sequence = Coordinator->PublicationSequence();
			const auto Current = [&]
			{
				return !AccessibleDisconnectDepth && Binding->Current() && Coordinator->PublicationSequence() == Sequence;
			};
			const auto Provider = Binding->Provider;
			Provider->ObserveLifecycle("automation-raise", S_OK, UIA_Invoke_InvokedEventId);
			if (!Current())
				return;
			FailNotificationAt(TNativeAccessibilityTestAccess::TNotificationFault::EventRaise);
			const auto Code = UiaRaiseAutomationEvent(Provider.Get(), UIA_Invoke_InvokedEventId);
			Provider->ObserveLifecycle("automation-raised", Code, UIA_Invoke_InvokedEventId);
			if (Current())
				CheckProtocol(Code, "UiaRaiseAutomationEvent invocation");
		}
		catch (const TUnavailable&)
		{
		}
		catch (...)
		{
			Report(Source->Session, std::current_exception());
		}
	}

	TNativeAccessibleObservedReference TNativeAccessibilityTestAccess::PrepareObservedReference(
		TWinControl& Physical, const TAccessibleReference& Reference, bool Listening, TNativeAccessiblePreparationPhase Phase)
	{
		return TNativeAccessibilityAccess::PrepareObservedReference(Physical, Reference, Listening, Phase);
	}

	void TNativeAccessibilityTestAccess::CompleteInvocation(const TNativeAccessibleObservedReference& Observed) noexcept
	{
		TNativeAccessibilityAccess::CompleteInvocation(Observed);
	}

	TNativeAccessiblePresentationSource::TNativeAccessiblePresentationSource(TComponentRef<TComponent> Semantic, TWinControl& Physical, HWND Native,
		std::uint64_t Generation, TAccessiblePartId SourcePart, TAccessiblePartId NativeKey, TNativeAccessibleSourceKind SourceKind,
		std::shared_ptr<const TNativeAccessibleSourceAdapter> ViewAdapter, std::shared_ptr<TNativeAccessibleWindowLifetime> Lifetime,
		std::weak_ptr<TNativeSession> NativeSession, std::weak_ptr<const TNativeAccessiblePresentationSource> PhysicalAnchor,
		std::optional<std::weak_ptr<const TNativeAccessiblePresentationSource>> LogicalRoot,
		std::shared_ptr<const TNativeAccessibleOwnedWindow> OwnedWindow)
		: Owner(std::move(Semantic))
		, Input(Physical)
		, Window(Native)
		, NativeGeneration(Generation)
		, RootPart(SourcePart)
		, NativePart(NativeKey)
		, Kind(SourceKind)
		, Adapter(std::move(ViewAdapter))
		, WindowLifetime(std::move(Lifetime))
		, Session(std::move(NativeSession))
		, Anchor(PhysicalAnchor)
		, FragmentRoot(LogicalRoot ? std::move(*LogicalRoot) : std::move(PhysicalAnchor))
		, Owned(std::move(OwnedWindow))
		, OwnedRevision(Owned ? Owned->Revision : 0)
		, State(std::make_unique<TState>())
	{
	}

	TNativeAccessiblePresentationSource::~TNativeAccessiblePresentationSource() = default;

	std::shared_ptr<const TNativeAccessiblePresentationSource> TNativeAccessiblePresentationSource::FragmentRootSource() const
	{
		// An unset link denotes a root; an expired link still belongs to a member.
		const std::weak_ptr<const TNativeAccessiblePresentationSource> Unset;
		if (!FragmentRoot.owner_before(Unset) && !Unset.owner_before(FragmentRoot))
			return shared_from_this();
		return FragmentRoot.lock();
	}

	bool TNativeAccessiblePresentationSource::Current() const
	{
		auto* Semantic = Owner.Get();
		auto* Physical = Input.Get();
		return !State->Retired && Semantic && TAccessibilityAccess::Ready(*Semantic) && Physical && TNativeAccessibilityAccess::Ready(*Physical) &&
			TNativeAccessibilityAccess::Generation(*Physical) == NativeGeneration && Adapter->Current(*this);
	}

	void TNativeAccessiblePresentationSource::Retire() const noexcept
	{
		State->Retired = true;
	}

	TAccessibleSnapshot TNativeAccessiblePresentationSource::Project(TAccessiblePartId Part, TAccessibleSnapshot Value) const
	{
		Value.Patterns = ProjectPatterns(Part, Value.Patterns);
		Value = Adapter->Project(*this, Part, std::move(Value));
		Value.Focusable = Value.Focusable && Value.Visible && Value.Enabled && TNativeAccessibilityAccess::CanFocus(*Input.Get());
		return Value;
	}

	TNativeAccessibleSourceAdapter::~TNativeAccessibleSourceAdapter() = default;

	bool TNativeAccessibleSourceAdapter::LocalMember(const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const
	{
		return Reference.Owner.GetIdentity() == Source.Owner.GetIdentity();
	}

	bool TNativeAccessibleSourceAdapter::Current(const TNativeAccessiblePresentationSource& Source) const
	{
		if (Source.Kind == TNativeAccessibleSourceKind::OwnedWindow)
		{
			const auto Anchor = Source.Anchor.lock();
			return Anchor && Anchor->Current() && Source.Owned && Source.Owned->Presented && Source.Owned->Revision == Source.OwnedRevision &&
				Source.Owned->Window == Source.Window && Source.Owned->Lifetime == Source.WindowLifetime;
		}
		if (Source.Kind == TNativeAccessibleSourceKind::Windowless)
		{
			const auto Root = Source.Anchor.lock();
			return Root && Root->Current() && Root->Window == Source.Window && Root->WindowLifetime == Source.WindowLifetime;
		}
		auto& Physical = *Source.Input.Get();
		return Physical.GetHandle() == Source.Window && TNativeAccessibilityAccess::SourceState(Physical).get() == &Source;
	}

	TAccessibleSnapshot TNativeAccessibleSourceAdapter::Project(
		const TNativeAccessiblePresentationSource&, TAccessiblePartId, TAccessibleSnapshot Value) const
	{
		return Value;
	}

	TAccessiblePatternSet TNativeAccessiblePresentationSource::ProjectPatterns(TAccessiblePartId Part, TAccessiblePatternSet Value) const
	{
		if (Kind != TNativeAccessibleSourceKind::OwnedWindow && Part == RootPart)
			if (const auto* Control = AccessibleControl(Owner); Control && Control->GetMode() == TCreationMode::Runtime &&
				(TScrollingAccess::HasScrollableAncestor(*Control) || TChildViewport::HasAncestor(*Control)))
				Value.Add(TAccessiblePattern::ScrollItem);
		return Value;
	}

	TAccessibleLookup TNativeAccessibleSourceAdapter::NavigateNativeChildren(TAccessiblePartId Part, long Direction) const
	{
		if (Direction == NAVDIR_FIRSTCHILD || Direction == NAVDIR_LASTCHILD)
		{
			const auto Count = NativeChildCount(Part);
			if (Count)
				return NativeChild(Part, Direction == NAVDIR_FIRSTCHILD ? 1 : *Count);
		}
		else if (Direction == NAVDIR_NEXT || Direction == NAVDIR_PREVIOUS)
		{
			if (const auto Address = NativeChildAddress(Part))
			{
				if (Direction == NAVDIR_NEXT && Address->Id == LONG_MAX)
					return { true, {} };
				return NativeChild(Address->Container, Address->Id + (Direction == NAVDIR_NEXT ? 1 : -1));
			}
		}
		return {};
	}

	std::optional<TAccessibleReference> TNativeAccessibleSourceAdapter::Parent(
		const TNativeAccessiblePresentationSource&, TAccessiblePartId, std::optional<TAccessibleReference> Semantic) const
	{
		return Semantic;
	}

	bool TNativeAccessibleSourceAdapter::FragmentMember(
		const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const
	{
		if (Reference.Owner.GetIdentity() == Source.Owner.GetIdentity() || !AccessibleWindow(Reference.Owner))
			return true;
		return std::any_of(Source.State->Children.begin(), Source.State->Children.end(),
			[&](const auto& Child)
			{
				return Child->Owner.GetIdentity() == Reference.Owner.GetIdentity() && Child->RootPart == Reference.Part;
			});
	}

	namespace
	{
		class TGraphicSourceAdapter final : public TNativeAccessibleSourceAdapter
		{
		public:
			explicit TGraphicSourceAdapter(TGraphicControl& C)
				: Owner_(C)
				, Parent_(TGraphicAccess::ParentGeneration(C))
			{
			}

			bool Current(const TNativeAccessiblePresentationSource& Source) const override
			{
				auto* C = Owner_.Get();
				return C && C->GetParent() == Source.Input.Get() && TGraphicAccess::Available(*C) &&
					TGraphicAccess::AccessibleAdapter(*C).get() == this && TGraphicAccess::ParentGeneration(*C) == Parent_ &&
					TNativeAccessibleSourceAdapter::Current(Source);
			}

			bool FocusAllowed(const TNativeAccessiblePresentationSource&, TAccessiblePartId) const override
			{
				return false;
			}

		private:
			TComponentRef<TGraphicControl> Owner_;
			std::uint64_t Parent_;
		};
	}

	TNativeAccessiblePresentationReference TNativeAccessibleSourceAdapter::Resolve(
		const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const
	{
		auto* Component = Reference.Owner.Get();
		if (Component && Reference.Owner.GetIdentity() != Source.Owner.GetIdentity() &&
			Component->GetClassIdentity().IsA(TGraphicControl::StaticIdentity()))
		{
			auto* Graphic = static_cast<TGraphicControl*>(Component);
			if (Reference.Part || Graphic->GetParent() != Source.Input.Get() || !TGraphicAccess::Available(*Graphic))
				throw TUnavailable{};
			auto& Adapter = TGraphicAccess::AccessibleAdapter(*Graphic);
			if (!Adapter)
				Adapter = std::make_shared<const TGraphicSourceAdapter>(*Graphic);
			const auto Target = TNativeAccessibilityAccess::ChildSource(Source, Reference, TGraphicAccess::AccessiblePart(*Graphic), Adapter);
			return { Target, 0 };
		}
		for (const auto& Child : Source.State->Children)
			if (Child->Owner.GetIdentity() == Reference.Owner.GetIdentity() && Child->RootPart == Reference.Part)
				return { Child, Reference.Part };
		if (Reference.Owner.GetIdentity() == Source.Owner.GetIdentity())
			return { Source.shared_from_this(), Reference.Part };
		auto* Physical = AccessibleWindow(Reference.Owner);
		if (!Physical || !TNativeAccessibilityAccess::Ready(*Physical))
			throw TUnavailable{};
		const auto Target = NativeSource(*Physical);
		if (!Target || !Target->Current())
			throw TUnavailable{};
		return { Target, Reference.Part };
	}

	std::optional<TAccessibleReference> TNativeAccessibleSourceAdapter::OwnedWindow(const TNativeAccessiblePresentationSource&, HWND) const
	{
		return {};
	}

	TAccessibleOperation TNativeAccessibleSourceAdapter::SelectionOperation(TAccessibleOperation Operation) const
	{
		return Operation;
	}

	TComponent& TNativeAccessibleSourceAdapter::InputOwner(const TNativeAccessiblePresentationSource& Source) const
	{
		return *Source.Owner.Get();
	}

	bool TNativeAccessibleSourceAdapter::FocusAllowed(const TNativeAccessiblePresentationSource& Source, TAccessiblePartId) const
	{
		return TNativeAccessibilityAccess::CanFocus(*Source.Input.Get());
	}

	std::optional<TNativeAccessiblePresentationReference> TNativeAccessibleSourceAdapter::FocusTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part) const
	{
		const auto Root = Source.State->Root.lock();
		if (!Root || !Root->SourceCurrent())
			throw TUnavailable{};
		const auto Direct = TAccessibilityAccess::Peer(*Source.Owner.Get())->FocusedPart(Part);
		if (!Source.Current())
			throw TUnavailable{};
		if (Direct.Supported)
			return Direct.Target ? std::optional{ Resolve(Source, *Direct.Target) } : std::nullopt;
		const auto Children = TAccessibilityAccess::Peer(*Source.Owner.Get())->Children(Part);
		if (!Source.Current())
			throw TUnavailable{};
		for (const auto& Child : Children)
		{
			if (!FragmentMember(Source, Child))
				continue;
			const auto Route = Resolve(Source, Child);
			const auto View = Route.Source.lock();
			if (!View || !View->Current())
				throw TUnavailable{};
			if (Route.Part == View->RootPart && View->Kind != TNativeAccessibleSourceKind::Windowless)
				continue;
			auto Member = View->State->Root.lock();
			if (!Member)
				Member = EnsureDomain(View);
			if (!Member || !Member->SourceCurrent())
				throw TUnavailable{};
			const auto Target = View->Adapter->FocusTarget(*View, Route.Part);
			if (!Source.Current() || !Member->SourceCurrent())
				throw TUnavailable{};
			if (Target)
				return Target;
			const auto State = Member->ReadSource(Route.Part);
			if (!Source.Current() || !Member->SourceCurrent())
				throw TUnavailable{};
			if (State.Focused)
				return Route;
		}
		return {};
	}

	std::optional<TNativeAccessiblePresentationReference> TNativeAccessibleSourceAdapter::HitTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, double X, double Y) const
	{
		const auto Root = Source.State->Root.lock();
		if (!Root || !Root->Current())
			throw TUnavailable{};
		const auto Binding = Root->Node(Part);
		if (Source.Owner.Get() == Source.Input.Get() && TGraphicAccess::HasChildren(*Source.Input.Get()))
		{
			if (!std::isfinite(X) || !std::isfinite(Y) || X < std::numeric_limits<LONG>::min() || X > std::numeric_limits<LONG>::max() ||
				Y < std::numeric_limits<LONG>::min() || Y > std::numeric_limits<LONG>::max())
				return {};
			POINT Point{ static_cast<LONG>(std::floor(X)), static_cast<LONG>(std::floor(Y)) };
			if (!ScreenToClient(Source.Window, &Point))
				throw TUnavailable{};
			if (auto Target = TGraphicAccess::HitTest(*Source.Input.Get(), { Point.x, Point.y }, false))
			{
				const auto Route = Resolve(Source, { TComponentRef<TComponent>(*Target.Get()), 0 });
				const auto View = Route.Source.lock();
				if (!View || !View->Current())
					throw TUnavailable{};
				const auto Member = EnsureDomain(View);
				if (!Member || !Member->SourceCurrent())
					throw TUnavailable{};
				if (ContainsPoint(Member->ReadSource(Route.Part), X, Y))
					return Route;
			}
			return {};
		}
		for (const auto& Child : Binding->WindowlessChildren())
		{
			const auto Member = Child->Binding_.lock();
			if (!Member || !Member->Current())
				throw TUnavailable{};
			if (!ContainsPoint(Member->Read(), X, Y))
				continue;
			const auto View = Member->Source();
			const auto Target = View->Adapter->HitTarget(*View, Member->SemanticPart, X, Y);
			if (!Binding->Current() || !Member->Current())
				throw TUnavailable{};
			return Target ? Target : std::optional<TNativeAccessiblePresentationReference>{ { View, Member->SemanticPart } };
		}
		return {};
	}

	std::optional<TNativeAccessiblePresentationReference> TNativeAccessibleSourceAdapter::GridTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, int Row, int Column) const
	{
		const auto Cell = TAccessibilityAccess::Peer(*Source.Owner.Get())->GridCell(Part, Row, Column);
		if (!Source.Current())
			throw TUnavailable{};
		if (!Cell.Supported)
			throw TProtocolFailure{ E_NOTIMPL };
		return Cell.Target ? std::optional{ Resolve(Source, *Cell.Target) } : std::nullopt;
	}

	void TNativeAccessibleSourceAdapter::ValidateRequest(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& Request) const
	{
		if (Request.Part == Source.RootPart && Source.Kind != TNativeAccessibleSourceKind::OwnedWindow &&
			(Request.Operation == TAccessibleOperation::Scroll || Request.Operation == TAccessibleOperation::SetScrollPercent))
		{
			if (auto* Window = AccessibleWindow(Source.Owner))
			{
				if (const auto Scroll = TScrollingAccess::State(*Window))
					TScrollingAccess::ValidateAccessible(*Scroll->Self.Get(), Request);
				else if (auto* Viewport = TChildViewport::Get(Window))
					Viewport->ValidateScroll(Request);
			}
		}
		if (Request.Operation == TAccessibleOperation::ScrollIntoView && Request.Part == Source.RootPart &&
			Source.Kind != TNativeAccessibleSourceKind::OwnedWindow)
			if (const auto* Control = AccessibleControl(Source.Owner); Control &&
				(TScrollingAccess::HasScrollableAncestor(*Control) || TChildViewport::HasAncestor(*Control)) &&
				!std::holds_alternative<std::monostate>(Request.Argument))
				throw std::invalid_argument("ScrollItem requires no argument.");
	}

	void TNativeAccessibleSourceAdapter::Execute(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& Request) const
	{
		if (Request.Operation == TAccessibleOperation::ScrollIntoView && Request.Part == Source.RootPart &&
			Source.Kind != TNativeAccessibleSourceKind::OwnedWindow)
		{
			if (auto* Control = AccessibleControl(Source.Owner);
				Control && (TScrollingAccess::HasScrollableAncestor(*Control) || TChildViewport::HasAncestor(*Control)))
			{
				if (!std::holds_alternative<std::monostate>(Request.Argument))
					throw std::invalid_argument("ScrollItem requires no argument.");
				// A virtual item can scroll inside its own control as well as an outer viewport.
				auto& Peer = *TAccessibilityAccess::Peer(*Source.Owner.Get());
				if (Peer.GetPatterns(Request.Part).Contains(TAccessiblePattern::ScrollItem))
				{
					Peer.Execute(Request);
					if (!Source.Current())
						throw TUnavailable{};
				}
				const TComponentRef<TControl> Target(*Control);
				TChildViewport::RevealAncestors(*Control);
				if (!Target)
					throw TUnavailable{};
				TScrollingAccess::RevealAncestors(*Target.Get());
				return;
			}
		}
		if (Request.Operation == TAccessibleOperation::FocusInternal)
		{
			if (GetFocus() != Source.Window)
			{
				const auto Binding = Source.State->Root.lock()->Node(Request.Part);
				TNativeAccessibilityAccess::FocusNative(*Source.Input.Get(), Source.Window);
				if (!Binding->Current() || GetFocus() != Source.Window)
					return;
			}
			if (Request.Part == Source.RootPart && Source.Kind != TNativeAccessibleSourceKind::Windowless)
			{
				TScrollingAccess::RevealAncestors(*Source.Input.Get());
				return;
			}
		}
		TAccessibilityAccess::Peer(*Source.Owner.Get())->Execute(Request);
		if (Request.Operation == TAccessibleOperation::ScrollIntoView)
		{
			if (!Source.Current())
				throw TUnavailable{};
			TScrollingAccess::RevealAncestors(*Source.Input.Get());
		}
	}

	TNativeAccessibleOwnedWindow::TNativeAccessibleOwnedWindow(HWND Native, bool Visible)
		: Window(Native)
		, Lifetime(std::make_shared<TNativeAccessibleWindowLifetime>())
		, Presented(Visible)
	{
	}

	std::shared_ptr<const TNativeAccessiblePresentationSource> TNativeAccessibilityAccess::GridChildSource(
		const TNativeAccessiblePresentationSource& Parent, const TAccessibleReference& Reference)
	{
		const auto Source = ChildSource(Parent, Reference, Reference.Part, Parent.Adapter);
		if (!std::exchange(Source->State->GridPart, true))
		{
			if (const auto Root = Parent.State->Root.lock())
				TNativeCoordinator::ReleaseGridChildren(Parent, *Root);
		}
		return Source;
	}

	std::shared_ptr<const TNativeAccessiblePresentationSource> TNativeAccessibilityAccess::FindChildSource(
		const TNativeAccessiblePresentationSource& Parent, const TAccessibleReference& Reference)
	{
		if (!Parent.Current())
			throw TUnavailable{};
		for (const auto& Child : Parent.State->Children)
			if (Child->Owner.GetIdentity() == Reference.Owner.GetIdentity() && Child->RootPart == Reference.Part && Child->Current())
				return Child;
		return {};
	}

	std::shared_ptr<const TNativeAccessiblePresentationSource> TNativeAccessibilityAccess::ChildSource(
		const TNativeAccessiblePresentationSource& Parent, const TAccessibleReference& Reference, TAccessiblePartId NativePart,
		std::shared_ptr<const TNativeAccessibleSourceAdapter> Adapter, std::shared_ptr<const TNativeAccessibleOwnedWindow> Owned,
		std::optional<std::weak_ptr<const TNativeAccessiblePresentationSource>> FragmentRoot)
	{
		if (const auto Existing = FindChildSource(Parent, Reference))
			return Existing;
		if (AccessibleDisconnectDepth)
			throw TUnavailable{};
		auto& Children = Parent.State->Children;
		const auto Window = Owned ? Owned->Window : Parent.Window;
		const auto Lifetime = Owned ? Owned->Lifetime : Parent.WindowLifetime;
		const auto Kind = Owned ? TNativeAccessibleSourceKind::OwnedWindow : TNativeAccessibleSourceKind::Windowless;
		auto Prepared = std::make_shared<TNativeAccessiblePresentationSource>(Reference.Owner, *Parent.Input.Get(), Window, Parent.NativeGeneration,
			Reference.Part, NativePart, Kind, std::move(Adapter), Lifetime, Parent.Session, Parent.shared_from_this(), std::move(FragmentRoot),
			std::move(Owned));
		ReserveAppendCapacity(Children);
		if (!Parent.Current())
			throw TUnavailable{};
		for (auto I = Children.begin(); I != Children.end();)
		{
			if (!(*I)->Current())
			{
				DetachSource(*I, true);
				I = Children.erase(I);
			}
			else
				++I;
		}
		Children.push_back(Prepared);
		return Prepared;
	}

	void TNativeAccessibilityAccess::PresentOwned(TWinControl& C, const std::shared_ptr<TNativeAccessibleOwnedWindow>& Owned, bool Presented)
	{
		if (Owned->Presented == Presented)
			return;
		if (Owned->Revision == UINT64_MAX)
			throw std::overflow_error("Accessible owned-window view generation exhausted.");
		TAccessiblePublicationBatch Publication(C.GetContext());
		++Owned->Revision;
		Owned->Presented = Presented;
		const auto Parent = SourceState(C);
		if (Parent)
		{
			auto& Children = Parent->State->Children;
			for (auto I = Children.begin(); I != Children.end();)
			{
				if (!(*I)->Current())
				{
					DetachSource(*I, true);
					I = Children.erase(I);
				}
				else
					++I;
			}
		}
		TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
	}

	void TNativeAccessibilityAccess::RetireChildSource(TWinControl& C, TAccessiblePartId Part) noexcept
	{
		const auto Parent = SourceState(C);
		if (!Parent)
			return;
		auto& Children = Parent->State->Children;
		for (auto I = Children.begin(); I != Children.end();)
		{
			if ((*I)->Owner.Get() == &C && (*I)->RootPart == Part)
			{
				DetachSource(*I, true);
				I = Children.erase(I);
			}
			else
				++I;
		}
	}

	void TNativeAccessibilityAccess::RetireChildSource(TWinControl& C, const TAccessibleReference& Reference) noexcept
	{
		const auto Parent = SourceState(C);
		if (!Parent)
			return;
		auto& Children = Parent->State->Children;
		for (auto I = Children.begin(); I != Children.end();)
		{
			if ((*I)->Owner.GetIdentity() == Reference.Owner.GetIdentity() && (*I)->RootPart == Reference.Part)
			{
				DetachSource(*I, true);
				I = Children.erase(I);
			}
			else
				++I;
		}
	}

	void TNativeAccessibilityAccess::DestroyingOwned(TWinControl& C, const std::shared_ptr<TNativeAccessibleOwnedWindow>& Owned) noexcept
	{
		const auto Reporting = Session(C).lock();
		TDisconnectionScope Scope;
		QueueSourceDisconnection(SourceState(C), Owned->Lifetime);
		Scope.Lifetime(Owned->Lifetime);
		DisconnectQueue.DestroyWindow(Owned->Window, Owned->Lifetime, Scope);
	}

	void TNativeAccessibilityAccess::DestroyedOwned(const std::shared_ptr<TNativeAccessibleOwnedWindow>& Owned) noexcept
	{
		Owned->Lifetime->DestroyNotificationCompleted.store(true, std::memory_order_release);
		TObservation O{ "destroy-complete" };
		O.Window = Owned->Window;
		Observe(O);
	}

	void TNativeAccessibilityAccess::ObserveFocus(const char* Event, const TWinControl& C, HWND Window, TAccessiblePartId Part)
	{
		TObservation O{ Event };
		O.Window = Window;
		O.Part = Part;
		O.Thread = GetCurrentThreadId();
		O.Depth = AccessibleComDepth;
		O.InputPermitted = InputAllowed(C);
		Observe(O);
	}

	struct TNativeAccessibilityQueue::TState
	{
		struct TEntry
		{
			std::weak_ptr<TNativeBinding> Binding;
			std::uint64_t Presentation;
			TNativeAccessibleSource Source;
			TNativeAccessibleOwnerClaim Owner;
			TAccessibleRequest Request;
			std::uint64_t FocusGeneration = 0;
			HWND ActiveWindow = nullptr;
			bool Posted = false;
			std::shared_ptr<const TNativeAccessiblePresentationSource> GridSource;
		};

		std::weak_ptr<TNativeSession> Session;
		std::vector<TEntry> Pending;

		explicit TState(std::weak_ptr<TNativeSession> Value)
			: Session(std::move(Value))
		{
		}
	};

	TNativeAccessibilityQueue::TNativeAccessibilityQueue(std::weak_ptr<TNativeSession> Session)
		: State_(std::make_unique<TState>(std::move(Session)))
	{
	}

	TNativeAccessibilityQueue::~TNativeAccessibilityQueue() = default;

	static bool ActivateFocusTarget(
		TNativeBinding& Binding, const TNativeAccessibleSource& Source, const TNativeAccessibleOwnerClaim& Owner, const TAccessibleRequest& Request)
	{
		if (Request.Operation != TAccessibleOperation::FocusInternal)
			return true;
		const auto Form = GetAncestor(Source.Window, GA_ROOT);
		if (GetActiveWindow() == Form)
			return true;
		SetActiveWindow(Form);
		const auto Current = [&]
		{
			return GetActiveWindow() == Form && Binding.Current() && TNativeAccessibilityAccess::SourceCurrent(Source) &&
				TNativeAccessibilityAccess::OwnerCurrent(Owner);
		};
		return Current() && CommandEligible(Binding, Binding.Read(), Request) && Current();
	}

	void TNativeAccessibilityQueue::Dispatch(TComponent& C, std::uint64_t Presentation, TAccessibleRequest Request)
	{
		const auto Coordinator = std::dynamic_pointer_cast<TNativeCoordinator>(TAccessibilityAccess::Binding(C));
		const auto Root = Coordinator ? Coordinator->Presentation(Presentation) : nullptr;
		if (!Root || !Root->Current())
			throw TUnavailable{};
		const auto Binding = Root->Node(Request.Part);
		auto& Physical = *Root->Input.Get();
		const auto View = Binding->Source();
		auto Owner = TNativeAccessibilityAccess::CaptureOwner(View->Adapter->InputOwner(*View), Physical);
		auto Source = TNativeAccessibilityAccess::CaptureSource(Physical);
		if (!Binding->Current() || !TNativeAccessibilityAccess::OwnerCurrent(Owner) || !TNativeAccessibilityAccess::SourceCurrent(Source))
			throw TUnavailable{};
		const auto Focus = Request.Operation == TAccessibleOperation::FocusInternal;
		View->Adapter->ValidateRequest(*View, Request);
		if (!Binding->Current() || !TNativeAccessibilityAccess::OwnerCurrent(Owner) || !TNativeAccessibilityAccess::SourceCurrent(Source))
			throw TUnavailable{};
		if (Focus && !View->Adapter->FocusAllowed(*View, Binding->SemanticPart))
			throw TUnavailable{};
		if (Request.Operation != TAccessibleOperation::Invoke && !TAccessibilityAccess::IsStock(*TAccessibilityAccess::Peer(C)))
		{
			TAccessiblePublicationBatch Publication(C.GetContext());
			if (!ActivateFocusTarget(*Binding, Source, Owner, Request))
				throw std::logic_error("The accessible focus target cannot be activated.");
			View->Adapter->Execute(*View, Request);
			return;
		}
		const auto FocusGeneration = Focus ? TNativeAccessibilityAccess::WindowState(Physical)->FocusGeneration : 0;
		State_->Pending.push_back({ Binding, Presentation, std::move(Source), std::move(Owner), std::move(Request), FocusGeneration,
			Focus ? GetActiveWindow() : nullptr, false, View->State->GridPart ? View : nullptr });
		auto& Entry = State_->Pending.back();
		if (!PostMessageW(Entry.Source.Window, AccessibilityCommandMessage, 0, 0))
		{
			const auto Error = GetLastError();
			State_->Pending.pop_back();
			throw std::system_error(static_cast<int>(Error), std::system_category(), "PostMessageW accessibility command");
		}
		Entry.Posted = true;
	}

	void TNativeAccessibilityQueue::Wake() noexcept
	{
		for (auto& Entry : State_->Pending)
			if (!Entry.Posted)
			{
				const auto Binding = Entry.Binding.lock();
				if (!Binding || !Binding->Current())
					continue;
				if (!PostMessageW(Entry.Source.Window, AccessibilityCommandMessage, 0, 0))
				{
					const auto Error = GetLastError();
					try
					{
						throw std::system_error(static_cast<int>(Error), std::system_category(), "PostMessageW accessibility command wake");
					}
					catch (...)
					{
						TNativeAccessibilityAccess::Report(State_->Session, std::current_exception());
					}
				}
				Entry.Posted = true;
			}
	}

	void TNativeAccessibilityQueue::Drain() noexcept
	{
		for (auto& Entry : State_->Pending)
			Entry.Posted = false;
		if (AccessibleComDepth || InSendMessageEx(nullptr) != ISMEX_NOSEND)
			return;
		std::vector<TState::TEntry> Pending;
		Pending.swap(State_->Pending);
		for (auto& Entry : Pending)
		{
			TApplicationFailureScope ApplicationOrigin;
			try
			{
				const auto Binding = Entry.Binding.lock();
				const auto Current = [&]
				{
					return Binding && Binding->Current() && TNativeAccessibilityAccess::OwnerCurrent(Entry.Owner) &&
						TNativeAccessibilityAccess::SourceCurrent(Entry.Source) &&
						(Entry.Request.Operation != TAccessibleOperation::FocusInternal ||
							(GetActiveWindow() == Entry.ActiveWindow &&
								TNativeAccessibilityAccess::WindowState(*Binding->Input.Get())->FocusGeneration == Entry.FocusGeneration &&
								Binding->Source()->Adapter->FocusAllowed(*Binding->Source(), Binding->SemanticPart)));
				};
				if (!Current())
					continue;
				const auto S = Binding->Read();
				if (!CommandEligible(*Binding, S, Entry.Request) || !Current())
					continue;
				auto& C = *Binding->Owner.Get();
				TAccessiblePublicationBatch Publication(C.GetContext());
				if (!ActivateFocusTarget(*Binding, Entry.Source, Entry.Owner, Entry.Request))
					continue;
				const auto Source = Binding->Source();
				Source->Adapter->Execute(*Source, Entry.Request);
			}
			catch (const TUnavailable&)
			{
			}
			catch (...)
			{
				TNativeAccessibilityAccess::Report(State_->Session, std::current_exception());
			}
		}
	}

	std::size_t TNativeAccessibilityQueue::PendingCount() const noexcept
	{
		return State_->Pending.size();
	}

	std::size_t TNativeAccessibilityTestAccess::PendingCommands(const TWinControl& C)
	{
		const auto& Commands = TNativeAccessibilityAccess::Queue(C);
		return Commands ? Commands->PendingCount() : 0;
	}

	void TNativeAccessibilityQueue::Retire(std::uint64_t Presentation) noexcept
	{
		std::erase_if(State_->Pending,
			[&](const auto& Entry)
			{
				return Entry.Presentation == Presentation;
			});
	}

	void TNativeAccessibilityAccess::RetireMissingParts(TWinControl& C, std::span<const TAccessiblePartId> Published) noexcept
	{
		const auto Coordinator = std::dynamic_pointer_cast<TNativeCoordinator>(TAccessibilityAccess::Binding(C));
		if (Coordinator)
			Coordinator->RetireParts(false,
				[&](TAccessiblePartId Id)
				{
					return std::find(Published.begin(), Published.end(), Id) == Published.end();
				});
	}

	void TNativeAccessibilityAccess::RetirePartRange(TWinControl& C, TAccessiblePartId First, TAccessiblePartId End) noexcept
	{
		const auto Coordinator = std::dynamic_pointer_cast<TNativeCoordinator>(TAccessibilityAccess::Binding(C));
		if (Coordinator)
			Coordinator->RetireParts(true,
				[=](TAccessiblePartId Id)
				{
					return First <= Id && Id < End;
				});
	}

	void TNativeAccessibilityAccess::Projecting(TWinControl& C) noexcept
	{
		const auto B = NativeBinding(C);
		if (!B)
			return;
		TObservation O{ "projection" };
		O.Window = B->Window;
		O.Presentation = B->Presentation;
		O.Alive = B->Alive.load(std::memory_order_acquire);
		Observe(O);
	}

	void TNativeAccessibilityAccess::SourceChanged(TWinControl& C, TAccessibleChangeKind Kind)
	{
		const auto Source = SourceState(C);
		if (Source)
		{
			if (Source->Current())
				TAccessibilityAccess::Changed(*Source->Owner.Get(), std::array{ TAccessibleChange{ Source->RootPart, Kind } });
		}
		else
			TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, Kind } });
	}

	void TNativeAccessibilityAccess::PhysicalChanged(TWinControl& C, TAccessibleChangeKind Kind)
	{
		const auto Source = SourceState(C);
		if (Source)
		{
			if (Source->Current())
				TAccessibilityAccess::Changed(*Source->Owner.Get(), std::array{ TAccessibleChange{ Source->RootPart, Kind } });
			for (const auto& Child : Source->State->Children)
				if (Child->Current())
					TAccessibilityAccess::Changed(*Child->Owner.Get(), std::array{ TAccessibleChange{ Child->RootPart, Kind } });
		}
		else
			TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, Kind } });
	}

	namespace
	{
		std::shared_ptr<TNativeBinding> WindowClientBinding(TWinControl& C, HWND Window,
			std::shared_ptr<const TNativeAccessiblePresentationSource>& Source, const TObservation& Entry, bool& Unhandled)
		{
			if (!TNativeAccessibilityAccess::Ready(C))
				return {};
			Source = NativeSource(C, &Unhandled);
			if (!Source || !Source->Current())
				return {};
			if (C.GetHandle() != Window)
			{
				if (!Source->State->Root.lock())
					(void)EnsureDomain(Source);
				const auto Reference = Source->Adapter->OwnedWindow(*Source, Window);
				if (!Reference)
					return {};
				const auto Route = Source->Adapter->Resolve(*Source, *Reference);
				Source = Route.Source.lock();
				if (!Source || Source->Window != Window || Source->Kind != TNativeAccessibleSourceKind::OwnedWindow || !Source->Current())
					return {};
			}
			auto Binding = Source->State->Root.lock();
			if (!Binding)
			{
				auto Created = Entry;
				Created.Event = "create";
				Observe(Created);
				Binding = EnsureDomain(Source);
				if (!Binding)
				{
					Unhandled = true;
					return {};
				}
			}
			if (!Binding->Current() || !Binding->Provider->Exposable())
				return {};
			return Binding;
		}
	}

	std::optional<LRESULT> TNativeAccessibilityAccess::Expose(TWinControl& C, HWND Window, WPARAM W, LPARAM L) noexcept
	{
		const auto Object = static_cast<DWORD>(L);
		TObservation Entry{ "request" };
		Entry.Window = Window;
		Entry.Object = static_cast<LONG>(Object);
		Entry.Ready = Ready(C);
		Entry.Generation = Generation(C);
		Observe(Entry);
		const auto Reporting = Session(C);
		std::shared_ptr<const TNativeAccessiblePresentationSource> Source;
		try
		{
			const auto Stamp = Generation(C);
			bool Unhandled = false;
			const auto Binding = WindowClientBinding(C, Window, Source, Entry, Unhandled);
			if (!Binding)
				return Unhandled ? std::optional<LRESULT>{} : std::optional<LRESULT>{ 0 };
			TObservation O{ "return" };
			O.Window = Window;
			O.Object = static_cast<LONG>(Object);
			O.Ready = Ready(C);
			O.Generation = Stamp;
			O.Presentation = Binding->Presentation;
			O.Canonical = static_cast<IRawElementProviderSimple*>(Binding->Provider.Get());
			O.Accessible = static_cast<IAccessible*>(Binding->Provider.Get());
			if (Object == static_cast<DWORD>(OBJID_CLIENT))
			{
				O.Result = LresultFromObject(IID_IAccessible, W, static_cast<IAccessible*>(Binding->Provider.Get()));
				Observe(O);
				return O.Result;
			}
			Binding->ReturnedToUia = true;
			O.Result = UiaReturnRawElementProvider(Window, W, L, static_cast<IRawElementProviderSimple*>(Binding->Provider.Get()));
			Observe(O);
			return O.Result ? std::optional<LRESULT>{ O.Result } : std::nullopt;
		}
		catch (const TUnavailable&)
		{
			return LRESULT{ 0 };
		}
		catch (...)
		{
			const auto Error = std::current_exception();
			const auto Remaining = Source ? Source->State->Root.lock() : nullptr;
			TObservation O{ "setup-failure" };
			O.Window = Window;
			O.Object = static_cast<LONG>(Object);
			O.Code = AccessibleFailure(false);
			O.Result = 0;
			O.Canonical = Remaining.get();
			O.BaselineAfter = Remaining ? Remaining->Baseline() : nullptr;
			Observe(O);
			Report(Reporting, Error);
			return LRESULT{ 0 };
		}
	}

	void TNativeAccessibilityAccess::Retire(TWinControl& C) noexcept
	{
		const auto Source = SourceState(C);
		if (!Source)
			return;
		TAccessiblePublicationBatch Retirement(C.GetContext());
		DetachSource(Source, true);
	}

	namespace
	{
		void CollectNativeSource(TDisconnectionScope& Scope, const std::shared_ptr<const TNativeAccessiblePresentationSource>& Source) noexcept
		{
			if (!Source)
				return;
			for (const auto& Child : Source->State->Children)
				CollectNativeSource(Scope, Child);
			if (const auto Binding = Source->State->Root.lock())
				Binding->QueueForDisconnection();
			Scope.Lifetime(Source->WindowLifetime);
		}

		void CollectNativeSubtree(TDisconnectionScope& Scope, TWinControl& C) noexcept
		{
			CollectNativeSource(Scope, TNativeAccessibilityAccess::SourceState(C));
			// A retired source may already be detached from this still-live realization.
			if (const auto& Lifetime = TNativeAccessibilityAccess::WindowState(C))
				Scope.Lifetime(Lifetime);
			for (std::size_t I = 0; I < C.GetControlCount(); ++I)
				if (auto* Child = TControlAccess::Window(C.GetControl(I)))
					CollectNativeSubtree(Scope, *Child);
		}
	}

	void TNativeAccessibilityAccess::DisconnectForDestruction(TWinControl& C) noexcept
	{
		const auto Reporting = Session(C).lock();
		TDisconnectionScope Scope;
		CollectNativeSubtree(Scope, C);
		Scope.Drain();
	}

	void TNativeAccessibilityAccess::DisconnectSubtree(
		TComponent& C, const std::shared_ptr<const TAccessibleDisconnectionIdentity>& Identity) noexcept
	{
		const auto Reporting = SessionForContext(C.GetContext());
		TDisconnectionScope Scope;
		const auto Collect = [&](auto&& Self, TComponent& Node) -> void
		{
			if (const auto Binding = std::dynamic_pointer_cast<TNativeCoordinator>(TAccessibilityAccess::Binding(Node)))
				Binding->CollectDisconnection();
			Scope.Owner(Node, Identity);
			for (std::size_t I = 0; I < Node.GetComponentCount(); ++I)
				Self(Self, Node.GetComponent(I));
		};
		Collect(Collect, C);
		Scope.Drain();
	}

	void TNativeAccessibilityAccess::Destroyed(HWND Window, const std::shared_ptr<TNativeAccessibleWindowLifetime>& Lifetime) noexcept
	{
		if (!Lifetime)
			return;
		TDisconnectionScope Scope;
		Scope.Lifetime(Lifetime);
		DisconnectQueue.DestroyWindow(Window, Lifetime, Scope);
		Lifetime->DestroyNotificationCompleted.store(true, std::memory_order_release);
	}

	void TNativeAccessibilityAccess::Drain() noexcept
	{
		DisconnectQueue.Drain();
	}

	std::uint64_t TNativeAccessibilityTestAccess::Presentation(TComponent& C)
	{
		const auto Binding = NativeBinding(C);
		return Binding && Binding->Current() ? Binding->Presentation : 0;
	}

	unsigned TNativeAccessibilityTestAccess::PropertyChanges(TComponent& C)
	{
		const auto Binding = NativeBinding(C);
		return Binding ? Binding->PropertyChanges : 0;
	}

	void TNativeAccessibilityTestAccess::Drain()
	{
		TNativeAccessibilityAccess::Drain();
	}
#ifdef DCL_RUNTIME_INSTRUMENTED
	void TNativeAccessibilityTestAccess::SimulateDisconnectionInFlight(IRawElementProviderSimple& Raw, void (*Callback)(void*), void* Data)
	{
		auto& P = static_cast<TNativeProvider&>(Raw);
		ComPtr<TNativeProvider> Hold = &P;
		if (P.Disconnection_ != TNativeDisconnectionPhase::Unclaimed)
			throw std::logic_error("Disconnection simulation requires an unclaimed provider.");
		const auto Binding = P.Binding_.lock();
		if (!Binding)
			throw std::logic_error("Disconnection simulation requires a live binding.");
		P.QueueDisconnect(Binding->Session, Binding->Window, Binding->Presentation, Binding->ReturnedToUia);
		P.Disconnection_ = TNativeDisconnectionPhase::Calling;

		struct TCompletion
		{
			TNativeProvider& P;

			~TCompletion()
			{
				const bool Completed = P.WindowDestructionCompleted();
				P.Disconnection_ = Completed ? TNativeDisconnectionPhase::Finished : TNativeDisconnectionPhase::Unclaimed;
				P.Disconnected_ = Completed;
				P.ObserveLifecycle("disconnect-simulation-return");
			}
		} Completion{ P };

		TDisconnectFrame Disconnecting;
		P.ObserveLifecycle("disconnect-simulation-inflight");
		Callback(Data);
	}
#endif
#ifdef DCL_RUNTIME_INSTRUMENTED
	void TNativeAccessibilityTestAccess::FailDisconnection(HRESULT Code)
	{
		DisconnectionFailure = Code;
	}
#endif
	unsigned TNativeAccessibilityTestAccess::ComDepth() noexcept
	{
		return AccessibleComDepth;
	}

	bool TNativeAccessibilityAccess::InComCall() noexcept
	{
		return AccessibleComDepth != 0;
	}

	void TNativeAccessibilityTestAccess::FailNotification(TNotificationFault Fault, int After)
	{
		NotificationFault = Fault;
		NotificationFaultAfter = After;
	}

	void TNativeAccessibilityTestAccess::FailProjection(HWND Window, TAccessiblePartId Part, int After)
	{
		ProjectionFaultWindow = Window;
		ProjectionFaultPart = Part;
		ProjectionFaultAfter = After;
	}

	std::size_t TNativeAccessibilityTestAccess::DomainCount(TComponent& C)
	{
		const auto Coordinator = std::dynamic_pointer_cast<TNativeCoordinator>(TAccessibilityAccess::Binding(C));
		return Coordinator ? Coordinator->Count() : 0;
	}

	std::shared_ptr<const TNativeAccessiblePresentationSource> TNativeAccessibilityTestAccess::ChildSource(
		const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference)
	{
		const auto Root = Source.Kind == TNativeAccessibleSourceKind::WindowRoot ? Source.shared_from_this() : Source.FragmentRoot.lock();
		return TNativeAccessibilityAccess::ChildSource(Source, Reference, Reference.Part, Source.Adapter, {}, Root);
	}

	void TNativeAccessibilityTestAccess::RetireMissingParts(TWinControl& C, std::span<const TAccessiblePartId> Parts)
	{
		TNativeAccessibilityAccess::RetireMissingParts(C, Parts);
	}

	void TNativeAccessibilityTestAccess::ConfigureSource(TWinControl& Physical, TComponent& Semantic,
		std::shared_ptr<const TNativeAccessibleSourceAdapter> Adapter, TComponentRef<TWinControl> LogicalRoot)
	{
		Physical.CheckRelationship(Semantic);
		if (Physical.HandleAllocated())
			throw std::logic_error("A native source must be configured before realization.");
		if (!Adapter)
			throw std::invalid_argument("A native source requires its class adapter.");
		TNativeAccessibilityAccess::SourceConfiguration(Physical) =
			TNativeAccessibleSourceConfiguration{ TComponentRef<TComponent>(Semantic), 0, std::move(Adapter), {}, std::move(LogicalRoot) };
	}

	void TNativeAccessibilityTestAccess::ConfigureChildSource(TWinControl& Physical, TComponent& Semantic, TAccessiblePartId Part,
		TAccessiblePartId NativePart, std::shared_ptr<const TNativeAccessibleSourceAdapter> Adapter)
	{
		Physical.CheckRelationship(Semantic);
		if (Physical.HandleAllocated())
			throw std::logic_error("A native source must be configured before realization.");
		if (!NativePart || !Adapter)
			throw std::invalid_argument("A windowless source requires its source key and class adapter.");
		const auto& Existing = TNativeAccessibilityAccess::SourceConfiguration(Physical);
		auto Prepared = Existing ? *Existing
								 : TNativeAccessibleSourceConfiguration{ TComponentRef<TComponent>(Physical), 0,
									   std::make_shared<const TNativeAccessibleSourceAdapter>(), {} };
		if (Prepared.Owner.GetIdentity() == Semantic.GetIdentity() && Prepared.RootPart == Part)
			throw std::invalid_argument("A child source requires a distinct semantic part.");
		for (const auto& Child : Prepared.Children)
			if ((Child.Reference.Owner.GetIdentity() == Semantic.GetIdentity() && Child.Reference.Part == Part) || Child.NativePart == NativePart)
				throw std::invalid_argument("A child source requires a unique semantic reference and source key.");
		Prepared.Children.push_back({ { TComponentRef<TComponent>(Semantic), Part }, NativePart, std::move(Adapter) });
		TNativeAccessibilityAccess::SourceConfiguration(Physical) = std::move(Prepared);
	}

	HRESULT TNativeAccessibilityTestAccess::HitTarget(TWinControl& Physical, double X, double Y)
	{
		try
		{
			const auto Source = NativeSource(Physical);
			if (!Source || !Source->Current())
				throw TUnavailable{};
			const auto Root = EnsureDomain(Source);
			(void)Source->Adapter->HitTarget(*Source, Source->RootPart, X, Y);
			if (!Root->Current())
				throw TUnavailable{};
			return S_OK;
		}
		catch (...)
		{
			return AccessibleFailure(false);
		}
	}
#ifdef DCL_RUNTIME_INSTRUMENTED
	HRESULT TNativeAccessibilityTestAccess::ClientObject(TWinControl& C, HWND Window, LONG Object, REFIID Id, void** Out)
	{
		if (!Out)
			return E_INVALIDARG;
		*Out = nullptr;
		if (Object != OBJID_CLIENT)
			return E_INVALIDARG;
		const auto Reporting = TNativeAccessibilityAccess::Session(C);
		std::shared_ptr<const TNativeAccessiblePresentationSource> Source;
		try
		{
			TDispatchScope Dispatch(C.GetContext());
			TAccessiblePublicationBatch Publication(C.GetContext());
			TObservation Entry{};
			Entry.Window = Window;
			Entry.Object = Object;
			Entry.Ready = TNativeAccessibilityAccess::Ready(C);
			Entry.Generation = TNativeAccessibilityAccess::Generation(C);
			Entry.Event = "client-request";
			::Dcl::Detail::Observe(Entry);
			bool Unhandled = false;
			const auto Binding = WindowClientBinding(C, Window, Source, Entry, Unhandled);
			if (!Binding)
				return UIA_E_ELEMENTNOTAVAILABLE;
			const auto Code = Binding->Provider->QueryInterface(Id, Out);
			TObservation Returned{ "client-return" };
			Returned.Window = Window;
			Returned.Object = Object;
			Returned.Code = Code;
			Returned.Generation = Entry.Generation;
			Returned.Presentation = Binding->Presentation;
			Returned.Canonical = static_cast<IRawElementProviderSimple*>(Binding->Provider.Get());
			Returned.Accessible = static_cast<IAccessible*>(Binding->Provider.Get());
			::Dcl::Detail::Observe(Returned);
			return Code;
		}
		catch (const TUnavailable&)
		{
			return UIA_E_ELEMENTNOTAVAILABLE;
		}
		catch (...)
		{
			const auto Error = std::current_exception();
			const auto Code = AccessibleFailure(false);
			TObservation O{ "setup-failure" };
			O.Window = Window;
			O.Object = Object;
			O.Code = Code;
			::Dcl::Detail::Observe(O);
			TNativeAccessibilityAccess::Report(Reporting, Error);
			return Code;
		}
	}

	HRESULT TNativeAccessibilityTestAccess::OwnedSource(TWinControl& Physical, REFIID Id, void** Out)
	{
		if (!Out)
			return E_INVALIDARG;
		*Out = nullptr;
		const auto Source = TNativeAccessibilityAccess::SourceState(Physical);
		const auto Domain = Source ? Source->State->Root.lock() : nullptr;
		return Domain && Domain->Current() ? Domain->Provider->QueryInterface(Id, Out) : UIA_E_ELEMENTNOTAVAILABLE;
	}
#endif
	TNativeAccessibilityTestAccess::TObserver TNativeAccessibilityTestAccess::Observe(TObserver Function)
	{
		return Observer.exchange(Function, std::memory_order_acq_rel);
	}

	std::array<unsigned, 2> TNativeAccessibilityTestAccess::ProviderResidue() noexcept
	{
		return { LiveNativeProviders.load(), DisconnectQueue.Count() };
	}

	HRESULT TNativeAccessibilityTestAccess::Owned(TComponent& C, REFIID Id, void** Out)
	{
		if (!Out)
			return E_INVALIDARG;
		*Out = nullptr;
		const auto Binding = NativeBinding(C);
		return Binding && Binding->Current() ? Binding->Provider->QueryInterface(Id, Out) : UIA_E_ELEMENTNOTAVAILABLE;
	}
}
