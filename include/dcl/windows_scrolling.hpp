#pragma once
#include <dcl/windows.hpp>
#include <dcl/windows_input.hpp>
#include <dcl/windows_ranges.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TScrollingAccess;
		struct TScrollingState;
		struct TRangeState;
		struct TRangeAccess;
		struct TPagerState;
		struct TPagerAccess;
	}
	enum class TScrollBarKind
	{
		Horizontal,
		Vertical
	};
	enum class TScrollCode
	{
		LineUp,
		LineDown,
		PageUp,
		PageDown,
		Position,
		Track,
		Top,
		Bottom,
		EndScroll
	};

	struct TScrollBarScrollArgs
	{
		const TScrollCode Code;
		const int Previous;
		int Position;
	};

	template<>
	struct TEventCppType<TScrollBarScrollArgs>
	{
		static constexpr std::string_view Name = "Dcl::TScrollBarScrollArgs", Header = "dcl/windows_scrolling.hpp";
	};
	enum class TPageScrollDirection
	{
		Backward,
		Forward
	};

	// One native page scroll step on the scroller's orientation axis. Delta is the
	// proposed positive step; a handler may change it, and zero vetoes the step.
	struct TPageScrollArgs
	{
		const TShiftState Shift;
		const TPageScrollDirection Direction;
		const int Previous;
		int Delta;
	};

	template<>
	struct TEventCppType<TPageScrollArgs>
	{
		static constexpr std::string_view Name = "Dcl::TPageScrollArgs", Header = "dcl/windows_scrolling.hpp";
	};

	class TScrollBox : public TScrollingWinControl
	{
	public:
		using TScrollingWinControl::GetAutoScroll;
		using TScrollingWinControl::SetAutoScroll;
		using TScrollingWinControl::AutoScroll;
		using TScrollingWinControl::GetHorzScrollBar;
		using TScrollingWinControl::SetHorzScrollBar;
		using TScrollingWinControl::HorzScrollBar;
		using TScrollingWinControl::GetVertScrollBar;
		using TScrollingWinControl::SetVertScrollBar;
		using TScrollingWinControl::VertScrollBar;
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		using TControl::GetOnMouseDown;
		using TControl::GetOnMouseUp;
		using TControl::GetOnMouseMove;
		using TControl::GetOnMouseEnter;
		using TControl::GetOnMouseLeave;
		using TWinControl::GetOnEnter;
		using TWinControl::GetOnExit;
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API explicit TScrollBox(TConstructionKey);
		DCL_API TBorderStyle GetBorderStyle() const;
		DCL_API void SetBorderStyle(TBorderStyle);
		__declspec(property(get = GetBorderStyle, put = SetBorderStyle)) TBorderStyle BorderStyle;
		using TIdentityClass = TScrollBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API bool EraseNativeContentBackground(HDC) override;

	private:
		static constexpr std::optional<TContentColorDefaults> ColorDefaults_ =
			TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
	};

	class TScrollBar : public TWinControl
	{
	public:
		using TWinControl::GetOnEnter;
		using TWinControl::GetOnExit;
		using TWinControl::GetOnKeyDown;
		using TWinControl::GetOnKeyPress;
		using TWinControl::GetOnKeyUp;
		DCL_API explicit TScrollBar(TConstructionKey);
		DCL_API TScrollBarKind GetKind() const;
		DCL_API void SetKind(TScrollBarKind);
		__declspec(property(get = GetKind, put = SetKind)) TScrollBarKind Kind;
		DCL_API int GetMin() const;
		DCL_API void SetMin(int);
		__declspec(property(get = GetMin, put = SetMin)) int Min;
		DCL_API int GetMax() const;
		DCL_API void SetMax(int);
		__declspec(property(get = GetMax, put = SetMax)) int Max;
		DCL_API int GetPageSize() const;
		DCL_API void SetPageSize(int);
		__declspec(property(get = GetPageSize, put = SetPageSize)) int PageSize;
		DCL_API int GetPosition() const;
		DCL_API void SetPosition(int);
		__declspec(property(get = GetPosition, put = SetPosition)) int Position;
		DCL_API int GetSmallChange() const;
		DCL_API void SetSmallChange(int);
		__declspec(property(get = GetSmallChange, put = SetSmallChange)) int SmallChange;
		DCL_API int GetLargeChange() const;
		DCL_API void SetLargeChange(int);
		__declspec(property(get = GetLargeChange, put = SetLargeChange)) int LargeChange;
		DCL_API int GetConfiguredPosition() const;
		// Highest reachable position: Max when PageSize is zero, otherwise Max-PageSize+1.
		DCL_API int GetPositionLimit() const;
		DCL_API void SetRange(int Min, int Max, int Position);
		DCL_API TEvent<>& GetOnChange() noexcept;
		DCL_API TEvent<TScrollBarScrollArgs&>& GetOnScroll() noexcept;
		using TIdentityClass = TScrollBar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		std::shared_ptr<Detail::TRangeState> NativeRange() const noexcept final
		{
			return Range_;
		}

		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool FilterDesignInput(const Detail::TDesignInputQuery& Query) const override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		friend struct Detail::TRangeAccess;
		std::shared_ptr<Detail::TRangeState> Range_;
		TEvent<> OnChange_;
		TEvent<TScrollBarScrollArgs&> OnScroll_;
	};

	// Native pager: Control is the one direct native child that the pager scrolls
	// along Orientation. Other children lay out normally under the pager.
	class TPageScroller : public TWinControl
	{
	public:
		using TWinControl::GetControl;
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		using TWinControl::GetOnEnter;
		using TWinControl::GetOnExit;
		using TWinControl::GetOnKeyDown;
		using TWinControl::GetOnKeyPress;
		using TWinControl::GetOnKeyUp;
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API explicit TPageScroller(TConstructionKey);
		DCL_API TComponentRef<TWinControl> GetControl() const;
		DCL_API void SetControl(TComponentRef<TWinControl>);
		__declspec(property(get = GetControl, put = SetControl)) TComponentRef<TWinControl> Control;
		DCL_API TRangeOrientation GetOrientation() const;
		DCL_API void SetOrientation(TRangeOrientation);
		__declspec(property(get = GetOrientation, put = SetOrientation)) TRangeOrientation Orientation;
		DCL_API int GetButtonSize() const;
		DCL_API void SetButtonSize(int);
		__declspec(property(get = GetButtonSize, put = SetButtonSize)) int ButtonSize;
		DCL_API int GetMargin() const;
		DCL_API void SetMargin(int);
		__declspec(property(get = GetMargin, put = SetMargin)) int Margin;
		DCL_API bool GetAutoScroll() const;
		DCL_API void SetAutoScroll(bool);
		__declspec(property(get = GetAutoScroll, put = SetAutoScroll)) bool AutoScroll;
		DCL_API bool GetDragScroll() const;
		DCL_API void SetDragScroll(bool);
		__declspec(property(get = GetDragScroll, put = SetDragScroll)) bool DragScroll;
		// Temporary view state, never persisted: the scrolled offset of Control in logical units.
		DCL_API int GetPosition() const;
		DCL_API void SetPosition(int);
		__declspec(property(get = GetPosition, put = SetPosition)) int Position;
		DCL_API TEvent<TPageScrollArgs&>& GetOnScroll() noexcept;
		using TIdentityClass = TPageScroller;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		Detail::TChildViewport* ChildViewport() const noexcept override;
		DCL_API HWND CreateWindowHandle(CREATESTRUCTW Params) override;
		DCL_API void NativeHandleCreated() override;
		DCL_API void NativeHandleReleasing() override;

		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;

	private:
		friend struct Detail::TPagerAccess;
		static constexpr std::optional<TContentColorDefaults> ColorDefaults_ =
			TContentColorDefaults{ TSystemColor::ControlFace, TSystemColor::ControlText };
		DCL_API void ApplyNativeContentColors(const Detail::TNativeContentColors&) override;
		std::shared_ptr<Detail::TPagerState> Pager_;
		TEvent<TPageScrollArgs&> OnScroll_;
	};
}
