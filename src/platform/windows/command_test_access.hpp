#pragma once
#include <dcl/api.hpp>
#include <array>
// Private bounded fault and ownership observations.
#include <dcl/windows_menus.hpp>
#include <dcl/windows_deferred_failure.hpp>

namespace Dcl::Detail
{
	enum class TCommandFault
	{
		None,
		AcceleratorCreate,
		MenuCreate,
		MenuInsert,
		MenuAttach,
		MenuDraw,
		MenuPresent,
		MenuAnnotationCreate,
		MenuAnnotationSet
	};

	struct TCommandCounts
	{
		std::uint64_t MenusCreated, MenusDestroyed, TablesCreated, TablesDestroyed;
#ifdef DCL_RUNTIME_INSTRUMENTED
		std::uint64_t ShortcutValidations;
#endif
	};

	struct TCommandTestAccess
	{
		struct TMenuPresentationCounts
		{
			std::uint64_t Equal = 0, AnnotationOnly = 0, Changed = 0, Superseded = 0, Writes = 0, Frames = 0, Draws = 0;
		};

		DCL_API static TMenuPresentationCounts MenuPresentations();

		struct TMenuAnnotationSlotView
		{
			std::size_t Index;
			HMENU Menu;
			DWORD Child;
			TComponentId Item;
			TMenuItemKind Kind;
			bool Registered, Registering;
			std::optional<long> Role;
			std::optional<std::wstring> Name;
			const void* Owner;
			std::optional<std::wstring> Description, FullDescription, Accelerator;
			unsigned Mask;
			std::uint64_t SetCalls, ClearCalls;
			HRESULT SetResult, ClearResult;
			std::wstring Caption, Shortcut;
			TAccessibleRole RoleKind;
			long NativeRole;
			const void* Server;
		};

		struct TMenuAnnotationAnswer
		{
			HRESULT Code = S_OK;
			BOOL Has = FALSE;
			unsigned short Type = 0;
			long Number = 0;
			std::wstring Text;
		};

		struct TMenuAnnotationView
		{
			std::array<TMenuAnnotationAnswer, 5> Answers;
			std::vector<TMenuAnnotationSlotView> Slots;
			HRESULT Compose = E_UNEXPECTED, RoleCode = E_UNEXPECTED, NameCode = E_UNEXPECTED;
			BOOL HasRole = FALSE, HasName = FALSE;
			unsigned short RoleType = 0, NameType = 0;
			long Role = 0;
			std::wstring Name;
		};

		DCL_API static TMenuAnnotationView MenuAnnotationView(TForm&, HMENU, DWORD);
		DCL_API static std::vector<TMenuAnnotationSlotView> MenuAnnotationSlots(TForm&);

		struct TMenuLifetimeObservation
		{
			const char* Event;
			HMENU Menu, Parent;
			const void* Owner;
		};

		using TMenuLifetimeObserver = void (*)(const TMenuLifetimeObservation&) noexcept;
		DCL_API static TMenuLifetimeObserver ObserveMenuLifetimes(TMenuLifetimeObserver);

		struct TAnnotationCounts
		{
			std::uint64_t ServicesCreated = 0, Sets = 0, LifetimeClears = 0;
		};

		struct TAnnotationObservation
		{
			const char* Event;
			HMENU Menu;
			DWORD Child;
			TComponentId Item;
			unsigned Mask;
			HRESULT Result;
			bool Live;
		};

		using TAnnotationObserver = void (*)(const TAnnotationObservation&) noexcept;
		DCL_API static TAnnotationCounts AnnotationCounts();
		DCL_API static TAnnotationObserver ObserveAnnotations(TAnnotationObserver);
		DCL_API static POINT ContextAnchor(TWinControl&);
		DCL_API static TComponentRef<TWinControl> ContextSource(HWND);
		DCL_API static TComponentRef<TControl> ContextProvider(TControl&);
		DCL_API static void Fail(TCommandFault Fault, unsigned After = 0);
		DCL_API static TCommandCounts Counts();
		DCL_API static bool Pending(TForm&);

		struct TPendingObservation
		{
			std::uint64_t Revision, Epoch;
			bool Pending, WakeQueued, Failed, MainMenuFailed, MainMenuRecovery;
		};

		DCL_API static TPendingObservation ObservePending(TForm&);
#ifdef DCL_RUNTIME_INSTRUMENTED
		struct TMenuStructureWorkCounts
		{
			std::uint64_t NativePayloadCreated = 0, BranchPreparation = 0, EditPreparation = 0;
		};

		DCL_API static TMenuStructureWorkCounts MenuStructureWorkCounts() noexcept;

		struct TMenuMemberObservation
		{
			TComponentId Item;
			TMenuItemKind Kind;
			std::uint16_t Id;
			HMENU Submenu;
		};

		struct TMenuBranchObservation
		{
			TComponentId Source;
			HMENU Handle, Parent;
			std::vector<TMenuMemberObservation> Members;
		};

		DCL_API static std::vector<TMenuBranchObservation> NativeMenuBranches(TForm&, HMENU);

		struct TMenuStorageObservation
		{
			bool Attached, Detached, Reattached, OldParentDestroyed, NewParentDestroyed, DetachedSurvives;
			std::uint64_t Created, Destroyed;
		};

		DCL_API static TMenuStorageObservation ExerciseMenuStorage();

		struct TMenuRangeObservation
		{
			bool StaleQuiet, Completed, OutsideUnchanged, Cleared, RetainedEmpty, Restored;
			unsigned Retained = 0, RetainedProperties = 0;
			std::uint64_t ClearCalls = 0, SetCalls = 0;
		};

		DCL_API static TMenuRangeObservation ExerciseMenuAnnotationRange(TForm&, HMENU, DWORD, DWORD);
		DCL_API static bool InstalledMenuMnemonic(TForm&, wchar_t);
		// Module lists have no public accelerator handle. Inspect the table installed on the root.
		DCL_API static HACCEL Accelerators(TForm&);
		DCL_API static void InvalidateAcceleratorsForTesting(TForm&);
		DCL_API static std::array<std::uint64_t, 3> NativeIdentityCounts(TForm&);
		DCL_API static std::array<std::uint64_t, 3> NativeIdentityCounters(TForm&);
		DCL_API static void AdvanceNativeIdentityCounters(TForm&, std::uint64_t Pool, std::uint64_t Epoch);
		DCL_API static void AdvanceCommandRevision(TForm&, std::uint64_t Revision);
		DCL_API static void ReserveNativeIdentityTree(TForm&, TComponent&);
#endif
		struct TMenuCandidateObservation
		{
			HMENU Menu;
			DWORD Child;
			std::size_t Slot;
			unsigned CachedMask, CandidateMask, ValueDifferences;
			bool Registered, RegistrationDifference, KindDifference, NativeTextStateDifference, FrameDifference, DpiDifference;
			const void* Server;
		};

		DCL_API static std::vector<TMenuCandidateObservation> MenuCandidates(TForm&);

		DCL_API static bool EmptyInvalidationPlan(TForm&);
		DCL_API static std::size_t PopupConsumerCount(const TContextMenu&);
	};
}
