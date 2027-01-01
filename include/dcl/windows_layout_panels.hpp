#pragma once
#include <dcl/windows.hpp>

namespace Dcl
{
	enum class TFlowStyle
	{
		LeftRightTopBottom,
		RightLeftTopBottom,
		LeftRightBottomTop,
		RightLeftBottomTop,
		TopBottomLeftRight,
		BottomTopLeftRight,
		TopBottomRightLeft,
		BottomTopRightLeft
	};

	class TFlowPanel : public TPanel
	{
	public:
		DCL_API explicit TFlowPanel(TConstructionKey Key);
		using TIdentityClass = TFlowPanel;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TFlowStyle GetFlowStyle() const;
		DCL_API void SetFlowStyle(TFlowStyle Value);
		DCL_API bool GetAutoWrap() const;
		DCL_API void SetAutoWrap(bool Value);
		DCL_API std::size_t InsertionIndex(TPixelPoint Point, const TControl* Moving = nullptr) const;
		__declspec(property(get = GetFlowStyle, put = SetFlowStyle)) TFlowStyle FlowStyle;
		__declspec(property(get = GetAutoWrap, put = SetAutoWrap)) bool AutoWrap;

	private:
		std::optional<std::size_t> ChildInsertionIndex(TPixelPoint At, const TControl* Moving) const override
		{
			return InsertionIndex(At, Moving);
		}

		TPixelPoint ChildOrderDirection() const override
		{
			const auto Direction = static_cast<unsigned>(GetFlowStyle());
			const int Step = (Direction & 1) ? -1 : 1;
			return Direction >= 4 ? TPixelPoint{ 0, Step } : TPixelPoint{ Step, 0 };
		}

		DCL_API bool ArrangeHostedChildren(Detail::THostedLayout&) override;
		TFlowStyle FlowStyle_ = TFlowStyle::LeftRightTopBottom;
		bool AutoWrap_ = true;
	};
} // namespace Dcl

namespace Dcl
{
	class TGridPanel : public TPanel
	{
		friend struct TCompiledFormWrites;

	public:
		DCL_API explicit TGridPanel(TConstructionKey Key);
		using TIdentityClass = TGridPanel;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API const TGridTracks& GetRowCollection() const;
		DCL_API const TGridTracks& GetColumnCollection() const;
		DCL_API void SetRowCollection(const TGridTracks&);
		DCL_API void SetColumnCollection(const TGridTracks&);
		DCL_API TGridExpandStyle GetExpandStyle() const;
		DCL_API void SetExpandStyle(TGridExpandStyle);
		DCL_API TGridCell GetCell(const TControl& Child) const;
		DCL_API void SetCell(TControl& Child, TGridCell Cell);
		DCL_API TPixelBounds CellBounds(TGridCell Cell) const;
		DCL_API TGridCell CellAt(TPixelPoint Point) const;
		__declspec(property(get = GetRowCollection, put = SetRowCollection)) TGridTracks RowCollection;
		__declspec(property(get = GetColumnCollection, put = SetColumnCollection)) TGridTracks ColumnCollection;
		__declspec(property(get = GetExpandStyle, put = SetExpandStyle)) TGridExpandStyle ExpandStyle;

	protected:
		DCL_API bool ArrangeHostedChildren(Detail::THostedLayout&) override;
		DCL_API std::vector<TPropertyAssignment> SaveChildPlacement(const TControl& Child) const override;
		DCL_API void RestoreChildPlacement(TControl& Child, std::span<const TPropertyAssignment> Placement) override;

	private:
		friend struct Detail::TLayoutAccess;
		friend class TControl;
		struct TCellWrite;

		void PrepareChildPlacement(const TControl& Child, Detail::TChildPlacement& Placement) const override;
		void ApplyChildPlacement(const Detail::TChildPlacement& Placement) override;
		static const TClassDescriptor& ChildPlacement();
		static void ApplyPlacement(TControl&, TGridCell);
		TGridTracks Rows_ = DefaultGridTracks();
		TGridTracks Columns_ = DefaultGridTracks();
		TGridExpandStyle Expand_ = TGridExpandStyle::AddRows;
	};
} // namespace Dcl
