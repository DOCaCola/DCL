#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_layout.hpp>

namespace Dcl::Detail
{
	struct TLayoutObservation
	{
		std::uint64_t Revision;
		HWND Ghost;
		RECT GhostBounds;
		unsigned ThemePaints, SystemPaints;
		unsigned GhostPaints = 0;
	};

	struct TResizeBatchCounts
	{
		std::uint64_t RuntimeAllocations = 0, PreparedAllocations = 0, BuildingAllocations = 0, BuildingCaptures = 0;
	};

	// Read-only failure snapshot keeps injection assertions tied to retained layout/native state.
	struct TLayoutFailureState
	{
		bool Pending, Queued, Active, Retired, ZOrderStale, Quiescent, Published;
		std::uint64_t NativeGeneration;
		TLayoutStatus Status;
	};

	struct TLayoutTestAccess
	{
		// Exercise caller reservation and a natural request independently of an immediate Flush.
		DCL_API static void RequestOnly(TWinControl&);
		DCL_API static std::pair<std::size_t, std::size_t> QueueStorage(const TWinControl&);
		DCL_API static TLayoutFailureState FailureState(const TWinControl&);
		DCL_API static void BeforeZOrder(TWinControl*, void (*)(bool));
		DCL_API static bool ZOrderStale(const TWinControl&);
		DCL_API static std::pair<std::weak_ptr<const void>, std::weak_ptr<const void>> Workspaces(const TWinControl&);
		DCL_API static std::size_t LayoutQueueLength(const TWinControl&);
		DCL_API static TResizeBatchCounts ResizeBatches();
		DCL_API static std::weak_ptr<const void> PageStorage(const TPageControl&);
		DCL_API static std::weak_ptr<const void> PageCreationReceipt(const TPageControl&);
		DCL_API static std::weak_ptr<const void> SheetStorage(const TTabSheet&);
		DCL_API static std::weak_ptr<const void> SplitterStorage(const TSplitter&);
		DCL_API static TControlGeometry AuthoredGeometry(const TControl& Control);
		DCL_API static std::uint64_t GeometryRevision(const TControl& Control);
		DCL_API static TLayoutObservation Observe(const TWinControl& Control);
		DCL_API static TLayoutObservation Observe(const TSplitter& Control);
	};
}
