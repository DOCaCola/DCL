#pragma once
#include <dcl/api.hpp>
#include <dcl/windows.hpp>
#include "../../core/geometry_grid.hpp"

namespace Dcl::Detail
{
	// Aligned and parent-sized containers have to be laid out at the defining root's size.
	inline bool UsesParentDesignLayout(const TWinControl& Window)
	{
		return Window.GetAlign() != TAlign::None || std::holds_alternative<TManagedGeometry>(Window.GetGeometry()) ||
			Window.GetParent()->GetClassIdentity().GetTraits().Layout.ManagesChildren;
	}

	struct TAnchorDesignLayout;
	std::shared_ptr<TAnchorDesignLayout> MakeAnchorDesignLayout(
		TWinControl&, std::optional<TLogicalSize> Stored, std::shared_ptr<TAnchorDesignLayout> Parent);
	void DesignAnchorParent(TControl&, std::shared_ptr<TAnchorDesignLayout>);
	enum class TMeasuredHeightKind
	{
		None,
		LowerBound,
		Exact
	};
	DCL_API TMeasuredHeightKind MeasuredHeightRule(const TControl&);
	DCL_API TPixelBounds MeasuredBounds(const TControl&, TPixelBounds);
	DCL_API TPixelBounds ProjectControlGeometry(const TControl&, const TControlGeometry&, TDpi);
	DCL_API std::uint64_t LayoutRevision(const TControl&);

	struct TLayoutResizeIntent
	{
		int Direction;
		TGeometryGrid Grid;
	};

	struct TLayoutBoundsProposal
	{
		TComponentRef<TControl> Control;
		TControlGeometry Geometry;
		std::optional<TLayoutResizeIntent> Resize;
	};

	struct TLayoutBoundsPreview
	{
		TControlGeometry Geometry;
		TPixelBounds Projected, Assigned;
	};

	DCL_API std::vector<TLayoutBoundsPreview> PreviewLayoutBounds(TWinControl& Parent, std::span<const TLayoutBoundsProposal> Proposals);
	DCL_API std::unique_ptr<TPreparedPropertyWrite> PrepareControlGeometry(
		TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
	DCL_API std::unique_ptr<TPreparedPropertyWrite> PrepareControlAlign(
		TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
	DCL_API std::unique_ptr<TPreparedPropertyWrite> PrepareControlLayoutOrder(
		TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
	DCL_API std::unique_ptr<TPreparedPropertyWrite> PrepareControlPadding(
		TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
	DCL_API std::unique_ptr<TPreparedPropertyWrite> PrepareControlMargins(
		TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
	DCL_API std::unique_ptr<TPreparedPropertyWrite> PrepareControlAlignWithMargins(
		TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
	DCL_API std::unique_ptr<TPreparedPropertyWrite> PrepareControlMinWidth(
		TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
	DCL_API std::unique_ptr<TPreparedPropertyWrite> PrepareControlMinHeight(
		TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
}
