#pragma once
#include "accessibility_protocol_values.hpp"
#include "../../core/accessibility_access.hpp"
#include "accessibility_native_source.hpp"
#include <dcl/windows.hpp>
#include <exception>
#include <atomic>
#include <array>

namespace Dcl
{
	class TTreeNode;
	class TMenuItem;
	class TToolBarButton;
	class TTabSheet;
}

namespace Dcl::Detail
{
	struct TNativeSession;

	struct TNativeAccessibleUnavailable
	{
	};
	struct TFormCommands;

	class TNativeDisconnectionBackend final : public TAccessibleDisconnectionBackend
	{
	public:
		explicit TNativeDisconnectionBackend(TUiContext& C)
			: TAccessibleDisconnectionBackend(C)
		{
		}

		void DisconnectSubtree(TComponent&) noexcept override;
	};
	enum class TNativeDisconnectionPhase
	{
		Unclaimed,
		Reserved,
		Calling,
		Finished
	};

	struct TNativeAccessibleWindowLifetime
	{
		bool HasProviders = false;
		TNativeDisconnectionPhase Notification = TNativeDisconnectionPhase::Unclaimed;
		const void* NotificationOwner = nullptr;
		std::atomic<bool> DestroyNotificationCompleted{ false };
		std::uint64_t FocusGeneration = 0;
	};

	struct TNativeAccessibleSource
	{
		struct TEnabled
		{
			TComponentRef<TControl> Control;
			std::uint64_t Revision = 0, ParentRevision = 0;
		};

		TComponentRef<TWinControl> Control, Parent;
		TComponentRef<TForm> Root, CommandRoot;
		HWND Window = nullptr, ParentWindow = nullptr, RootWindow = nullptr;
		std::uint64_t Native = 0, ParentNative = 0, RootNative = 0, Input = 0, Meaning = 0, Edit = 0;
		std::uint64_t CommandEpoch = 0, CommandContext = 0;
		std::weak_ptr<TFormCommands> Commands;
		std::vector<TEnabled> Enabled;
		unsigned ControlId = 0;
	};

	struct TNativeAccessibleOwnerClaim
	{
		TComponentRef<TComponent> Owner;
		std::optional<std::uint64_t> CommandRevision;
		std::vector<TNativeAccessibleSource::TEnabled> Enabled;
	};

	struct TNativeAccessibleObservedReference
	{
		TNativeAccessiblePresentationReference Reference;
		std::uint64_t Presentation = 0;
	};
	enum class TNativeAccessiblePreparationPhase
	{
		BeforeChange,
		AfterChange
	};

	class TNativeAccessibilityQueue
	{
	public:
		explicit TNativeAccessibilityQueue(std::weak_ptr<TNativeSession>);
		~TNativeAccessibilityQueue();
		void Dispatch(TComponent&, std::uint64_t, TAccessibleRequest);
		void Drain() noexcept;
		void Wake() noexcept;
		void Retire(std::uint64_t) noexcept;
		std::size_t PendingCount() const noexcept;

	private:
		struct TState;
		std::unique_ptr<TState> State_;
	};

	inline constexpr UINT AccessibilityCommandMessage = WM_APP + 0x4D6;

	struct TNativeAccessibilityAccess
	{
		static std::wstring_view PresentedHint(const TControl& Control)
		{
			return Control.AccessibilityHint();
		}

		static bool DelegatesToSystemProxy(const TWinControl&);
		static void UseSystemProxy(TWinControl&);
		static void UpdateAnnotations(TControl&);
		static void ClearAnnotations(TWinControl&, HWND);
		static bool Ready(const TWinControl&);
		static bool InputAllowed(const TWinControl&);
		static bool CanFocus(const TWinControl&);
		static bool FocusAllowed(const TWinControl&);
		static void FocusNative(TWinControl&, HWND);
		static void ObserveFocus(const char*, const TWinControl&, HWND, TAccessiblePartId = 0);
		static void FocusLost(TWinControl&);
		static std::uint64_t Generation(const TWinControl&);
		static std::uint64_t Meaning(const TWinControl&);
		static std::weak_ptr<TNativeSession> Session(const TWinControl&);
		static void Report(const std::weak_ptr<TNativeSession>&, std::exception_ptr) noexcept;
		static std::optional<LRESULT> Expose(TWinControl&, HWND, WPARAM, LPARAM) noexcept;
		static std::shared_ptr<const TNativeAccessiblePresentationSource> ChildSource(const TNativeAccessiblePresentationSource&,
			const TAccessibleReference&, TAccessiblePartId, std::shared_ptr<const TNativeAccessibleSourceAdapter>,
			std::shared_ptr<const TNativeAccessibleOwnedWindow> Owned = {},
			std::optional<std::weak_ptr<const TNativeAccessiblePresentationSource>> FragmentRoot = {});
		static std::shared_ptr<const TNativeAccessiblePresentationSource> GridChildSource(
			const TNativeAccessiblePresentationSource&, const TAccessibleReference&);
		static std::shared_ptr<const TNativeAccessiblePresentationSource> FindChildSource(
			const TNativeAccessiblePresentationSource&, const TAccessibleReference&);
		static TNativeAccessibleObservedReference PrepareObservedReference(TWinControl&, const TAccessibleReference&, bool Listening,
			TNativeAccessiblePreparationPhase = TNativeAccessiblePreparationPhase::BeforeChange);
		static TNativeAccessibleObservedReference PrepareInvocationReference(TWinControl&, const TAccessibleReference&, bool Listening);
		static void CompleteInvocation(const TNativeAccessibleObservedReference&) noexcept;
		static void PresentOwned(TWinControl&, const std::shared_ptr<TNativeAccessibleOwnedWindow>&, bool);
		static void DestroyingOwned(TWinControl&, const std::shared_ptr<TNativeAccessibleOwnedWindow>&) noexcept;
		static void DestroyedOwned(const std::shared_ptr<TNativeAccessibleOwnedWindow>&) noexcept;
		static void RetireChildSource(TWinControl&, TAccessiblePartId) noexcept;
		static void RetireChildSource(TWinControl&, const TAccessibleReference&) noexcept;
		static void Retire(TWinControl&) noexcept;
		static void DisconnectForDestruction(TWinControl&) noexcept;
		static void DisconnectSubtree(TComponent&, const std::shared_ptr<const TAccessibleDisconnectionIdentity>&) noexcept;
		static std::shared_ptr<TNativeSession> SessionForContext(TUiContext&) noexcept;
		static void RetireMissingParts(TWinControl&, std::span<const TAccessiblePartId>) noexcept;
		static void RetirePartRange(TWinControl&, TAccessiblePartId First, TAccessiblePartId End) noexcept;
		static void Destroyed(HWND, const std::shared_ptr<TNativeAccessibleWindowLifetime>&) noexcept;
		static std::shared_ptr<TNativeAccessibleWindowLifetime>& WindowState(TWinControl&);
		static std::shared_ptr<TNativeAccessiblePresentationSource>& SourceState(TWinControl&);
		static std::optional<TNativeAccessibleSourceConfiguration>& SourceConfiguration(TWinControl&);
		static void Drain() noexcept;
		static bool PublicationActive(const std::weak_ptr<TNativeSession>&) noexcept;
		DCL_API static bool InComCall() noexcept;
		static void DrainAfterPublication(const std::weak_ptr<TNativeSession>&) noexcept;
		static void Projecting(TWinControl&) noexcept;
		static void SourceChanged(TWinControl&, TAccessibleChangeKind);
		static void PhysicalChanged(TWinControl&, TAccessibleChangeKind);
		static TNativeAccessibleSource CaptureSource(TWinControl&);
		static bool TargetCurrent(const TNativeAccessibleSource&);
		static bool SourceCurrent(const TNativeAccessibleSource&);
		static TNativeAccessibleOwnerClaim CaptureOwner(TComponent&, const TWinControl&);
		static bool OwnerCurrent(const TNativeAccessibleOwnerClaim&);
		static std::shared_ptr<TNativeAccessibilityQueue>& Queue(const TWinControl&);
		static void WakeCommands(const std::weak_ptr<TNativeSession>&) noexcept;
		static void DrainCommands(TWinControl&) noexcept;
		static void RetireCommands(const std::weak_ptr<TNativeSession>&, std::uint64_t) noexcept;
	};

	struct TNativeAccessibilityTestAccess
	{
		DCL_API static TNativeAccessibleObservedReference PrepareObservedReference(TWinControl&, const TAccessibleReference&, bool Listening,
			TNativeAccessiblePreparationPhase = TNativeAccessiblePreparationPhase::BeforeChange);
		DCL_API static void CompleteInvocation(const TNativeAccessibleObservedReference&) noexcept;
		DCL_API static std::array<TAccessiblePartId, 5> ComponentParts(const TTreeNode&, const TMenuItem&, const TToolBarButton&, const TTabSheet&);
		enum class TNotificationFault
		{
			None,
			SnapshotRead,
			EventRaise
		};

		struct TObservation
		{
			const char* Event;
			HWND Window = nullptr;
			LONG Object = 0;
			bool Ready = false;
			std::uint64_t Generation = 0, Presentation = 0;
			TAccessiblePartId Part = 0;
			const void* Canonical = nullptr;
			const void* WindowLifetime = nullptr;
			const void* Accessible = nullptr;
			const void* Returned = nullptr;
			LRESULT Result = 0;
			GUID Interface{};
			HRESULT Code = S_OK;
			DWORD Thread = 0, Sync = 0;
			unsigned Depth = 0;
			bool Alive = false, WindowValid = false, InputPermitted = false;
			const void* BaselineBefore = nullptr;
			const void* BaselineAfter = nullptr;
			std::uint64_t PreviousTextLength = 0, NextTextLength = 0;
			std::uint64_t OwnerIdentity = 0, SelectionEpoch = 0, Tick = 0;
			// Borrowed effective values; valid only during the observer callback.
			const VARIANT* PreviousValue = nullptr;
			const VARIANT* NextValue = nullptr;
		};

		using TObserver = void (*)(const TObservation&) noexcept;
		DCL_API static TObserver Observe(TObserver);
		DCL_API static std::array<unsigned, 2> ProviderResidue() noexcept;
		DCL_API static HRESULT Owned(TComponent&, REFIID, void**);
		DCL_API static std::uint64_t Presentation(TComponent&);
		DCL_API static unsigned PropertyChanges(TComponent&);
		DCL_API static void Drain();
		DCL_API static unsigned ComDepth() noexcept;
		DCL_API static std::size_t PendingCommands(const TWinControl&);
		DCL_API static std::uint64_t InputGeneration(const TWinControl&);
		DCL_API static void FailNotification(TNotificationFault, int After = 0);
		DCL_API static void FailProjection(HWND, TAccessiblePartId, int After = 0);
		DCL_API static std::size_t DomainCount(TComponent&);
		DCL_API static void RetireMissingParts(TWinControl&, std::span<const TAccessiblePartId>);
		DCL_API static void ConfigureSource(
			TWinControl&, TComponent&, std::shared_ptr<const TNativeAccessibleSourceAdapter>, TComponentRef<TWinControl> LogicalRoot = {});
#ifdef DCL_RUNTIME_INSTRUMENTED
		DCL_API static void FailDisconnection(HRESULT);
		DCL_API static void SimulateDisconnectionInFlight(IRawElementProviderSimple&, void (*)(void*), void*);
		DCL_API static HRESULT ClientObject(TWinControl&, HWND, LONG, REFIID, void**);

		static HRESULT ClientObject(TWinControl& C, REFIID Id, void** Out)
		{
			return ClientObject(C, C.GetHandle(), OBJID_CLIENT, Id, Out);
		}

		DCL_API static HRESULT OwnedSource(TWinControl&, REFIID, void**);
#endif
		DCL_API static HRESULT HitTarget(TWinControl&, double X, double Y);
		DCL_API static void ConfigureChildSource(
			TWinControl&, TComponent&, TAccessiblePartId, TAccessiblePartId, std::shared_ptr<const TNativeAccessibleSourceAdapter>);
		DCL_API static std::shared_ptr<const TNativeAccessiblePresentationSource> ChildSource(
			const TNativeAccessiblePresentationSource&, const TAccessibleReference&);
	};
}
