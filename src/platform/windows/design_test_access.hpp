#pragma once
#include <dcl/api.hpp>
// Private bounded native-failure and reentrancy seam; no public test API.
#include <dcl/windows_design.hpp>
#include "design_geometry.hpp"
#include <utility>

namespace Dcl::Detail
{
	enum class TDesignFault
	{
		None,
		Create,
		Interception,
		Subclass,
		Association,
		RegionCreate,
		RegionUnion,
		PlaneCreate,
		PlaneAssociation,
		RegionTransfer,
		PlanePosition,
		PlaneRestack,
		PlanePaint
	};
	enum class TDesignProjectionPhase
	{
		Attach,
		Refresh
	};

	struct TDesignMenuCounts
	{
		std::uint64_t ThemesOpened = 0, ThemesClosed = 0, FontsCreated = 0, FontsDestroyed = 0, ThemedPaints = 0, ClassicPaints = 0,
					  ClassicFrames = 0, ThemeParts = 0;
	};

	struct TDesignPopupGeometry
	{
		int RowHeight = 0;
		RECT Bounds{}, Content{};
		std::size_t Cells = 0, Panels = 0;
		bool ExactSources = true;
	};

	struct TDesignMenuGeometry
	{
		int RowHeight = 0, StripHeight = 0;
		RECT Strip{};
		std::size_t BarCells = 0, Panels = 0;
		bool Themed = false;
	};

	struct TDesignMenuPanelGeometry
	{
		RECT Bounds{}, Content{};
		std::size_t HitCells = 0;
		bool HitsInside = true;
	};

	struct TDesignGridObservation
	{
		std::optional<TDpi> Dpi;
		HWND Window = nullptr;
		std::uint64_t NativeGeneration = 0;
		int Spacing = 0, PeriodPixels = 0;
		bool Pattern = false;
	};

	struct TDesignTestAccess
	{
		DCL_API static std::shared_ptr<const TDesignGridData> PrepareGridPixels(int Spacing, TDpi);
		DCL_API static void PaintGridPixels(const std::shared_ptr<const TDesignGridData>&, HDC, TPixelBounds, bool Sparse);
		DCL_API static TDesignGridObservation GridPresentation(TDesignSurface&);
		DCL_API static std::exception_ptr TakeRetrievedFailure() noexcept;
		DCL_API static TDesignPopupGeometry PreparePopupGeometry(TContextMenu&, TDesignSurface&, POINT);
		DCL_API static TDesignMenuCounts MenuCounts();
		DCL_API static TDesignMenuGeometry MenuGeometry(TDesignSurface& Surface);
		DCL_API static RECT MenuCell(TDesignSurface& Surface, TMenuItem& Item);
		DCL_API static int MenuScroll(TDesignSurface& Surface);
		DCL_API static TDesignMenuPanelGeometry MenuPanel(TDesignSurface& Surface, std::size_t Level);
		DCL_API static std::size_t AdornmentCells(TDesignSurface& Surface, std::span<TProjectedAdornmentCell> Cells);
		DCL_API static void Fail(TDesignFault Fault, int After = 0);
		DCL_API static void BeforeQueue(void (*Hook)());
		DCL_API static void AfterRetrieve(void (*Hook)());
		DCL_API static bool StaleRetrieved(TDesignSurface& Surface);
		DCL_API static std::pair<MSG, std::uint64_t> RetrievedMessage(TDesignSurface&);
		DCL_API static void AfterRegion(void (*Hook)());
		DCL_API static HWND Plane(TDesignSurface& Surface);
		DCL_API static void Generation(TDesignSurface& Surface, std::uint64_t Value);
		DCL_API static void BeforeProjection(TDesignProjectionPhase, void (*Hook)());
	};
}
