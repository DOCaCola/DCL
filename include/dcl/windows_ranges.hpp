#pragma once
#include <dcl/windows_widgets.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TRangeState;
		struct TRangeAccess;
	}
	enum class TRangeOrientation
	{
		Horizontal,
		Vertical
	};
	enum class TTrackBarPositionToolTip
	{
		None,
		Top,
		Left,
		Bottom,
		Right
	};
	enum class TTrackBarTickStyle
	{
		None,
		Auto,
		Manual
	};
	enum class TTrackBarTickMarks
	{
		BottomRight,
		TopLeft,
		Both
	};
	enum class TProgressBarState
	{
		Normal,
		Error,
		Paused
	};
	enum class TUpDownDirection
	{
		None,
		Up,
		Down
	};

	struct TUpDownChangingArgs
	{
		const int Previous, Proposed;
		const TUpDownDirection Direction;
		bool Allow = true;
	};

	template<>
	struct TEventCppType<TUpDownChangingArgs>
	{
		static constexpr std::string_view Name = "Dcl::TUpDownChangingArgs", Header = "dcl/windows_ranges.hpp";
	};

	template<>
	struct TEventCppType<TUpDownDirection>
	{
		static constexpr std::string_view Name = "Dcl::TUpDownDirection", Header = "dcl/windows_ranges.hpp";
	};

	class TTrackBar : public TWinControl
	{
	public:
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;
		using Dcl::TWinControl::GetOnKeyDown;
		using Dcl::TWinControl::GetOnKeyPress;
		using Dcl::TWinControl::GetOnKeyUp;

		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API explicit TTrackBar(TConstructionKey);
		DCL_API int GetMin() const;
		DCL_API void SetMin(int);
		__declspec(property(get = GetMin, put = SetMin)) int Min;
		DCL_API int GetMax() const;
		DCL_API void SetMax(int);
		__declspec(property(get = GetMax, put = SetMax)) int Max;
		DCL_API int GetPosition() const;
		DCL_API void SetPosition(int);
		__declspec(property(get = GetPosition, put = SetPosition)) int Position;
		DCL_API int GetFrequency() const;
		DCL_API void SetFrequency(int);
		__declspec(property(get = GetFrequency, put = SetFrequency)) int Frequency;
		DCL_API TTrackBarTickStyle GetTickStyle() const;
		DCL_API void SetTickStyle(TTrackBarTickStyle);
		__declspec(property(get = GetTickStyle, put = SetTickStyle)) TTrackBarTickStyle TickStyle;
		DCL_API TTrackBarPositionToolTip GetPositionToolTip() const;
		DCL_API void SetPositionToolTip(TTrackBarPositionToolTip Value);
		__declspec(property(get = GetPositionToolTip, put = SetPositionToolTip)) TTrackBarPositionToolTip PositionToolTip;
		DCL_API TTrackBarTickMarks GetTickMarks() const;
		DCL_API void SetTickMarks(TTrackBarTickMarks);
		__declspec(property(get = GetTickMarks, put = SetTickMarks)) TTrackBarTickMarks TickMarks;
		DCL_API TRangeOrientation GetOrientation() const;
		DCL_API void SetOrientation(TRangeOrientation);
		__declspec(property(get = GetOrientation, put = SetOrientation)) TRangeOrientation Orientation;
		DCL_API int GetThumbLength() const;
		DCL_API void SetThumbLength(int);
		__declspec(property(get = GetThumbLength, put = SetThumbLength)) int ThumbLength;
		DCL_API bool GetSliderVisible() const;
		DCL_API void SetSliderVisible(bool);
		__declspec(property(get = GetSliderVisible, put = SetSliderVisible)) bool SliderVisible;
		DCL_API int GetLineSize() const;
		DCL_API void SetLineSize(int);
		__declspec(property(get = GetLineSize, put = SetLineSize)) int LineSize;
		DCL_API int GetPageSize() const;
		DCL_API void SetPageSize(int);
		__declspec(property(get = GetPageSize, put = SetPageSize)) int PageSize;
		DCL_API int GetSelStart() const;
		DCL_API void SetSelStart(int);
		__declspec(property(get = GetSelStart, put = SetSelStart)) int SelStart;
		DCL_API int GetSelEnd() const;
		DCL_API void SetSelEnd(int);
		__declspec(property(get = GetSelEnd, put = SetSelEnd)) int SelEnd;
		DCL_API bool GetShowSelRange() const;
		DCL_API void SetShowSelRange(bool);
		__declspec(property(get = GetShowSelRange, put = SetShowSelRange)) bool ShowSelRange;
		DCL_API int GetConfiguredPosition() const;
		DCL_API void SetRange(int Min, int Max, int Position);
		DCL_API void SetTick(int Position);
		DCL_API TEvent<>& GetOnChange() noexcept;
		DCL_API TEvent<>& GetOnTracking() noexcept;
		using TIdentityClass = TTrackBar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		std::shared_ptr<Detail::TRangeState> NativeRange() const noexcept final
		{
			return Range_;
		}

		DCL_API void PresentationChanged(const TPresentationChange& Change) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool FilterDesignInput(const Detail::TDesignInputQuery& Query) const override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API void ApplyNativeContentColors(const Detail::TNativeContentColors&) override;

	private:
		friend struct Detail::TRangeAccess;
		std::shared_ptr<Detail::TRangeState> Range_;
		TEvent<> OnChange_;
		TEvent<> OnTracking_;
	};

	class TProgressBar : public TWinControl
	{
	public:
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;

		using Dcl::TControl::GetOnMouseDown;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using Dcl::TControl::GetOnMouseMove;
		using Dcl::TControl::GetOnMouseUp;
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API explicit TProgressBar(TConstructionKey);
		DCL_API int GetMin() const;
		DCL_API void SetMin(int);
		__declspec(property(get = GetMin, put = SetMin)) int Min;
		DCL_API int GetMax() const;
		DCL_API void SetMax(int);
		__declspec(property(get = GetMax, put = SetMax)) int Max;
		DCL_API int GetPosition() const;
		DCL_API void SetPosition(int);
		__declspec(property(get = GetPosition, put = SetPosition)) int Position;
		DCL_API int GetStep() const;
		DCL_API void SetStep(int);
		__declspec(property(get = GetStep, put = SetStep)) int Step;
		DCL_API bool GetSmooth() const;
		DCL_API void SetSmooth(bool);
		__declspec(property(get = GetSmooth, put = SetSmooth)) bool Smooth;
		DCL_API bool GetMarquee() const;
		DCL_API void SetMarquee(bool);
		__declspec(property(get = GetMarquee, put = SetMarquee)) bool Marquee;
		DCL_API int GetMarqueeInterval() const;
		DCL_API void SetMarqueeInterval(int);
		__declspec(property(get = GetMarqueeInterval, put = SetMarqueeInterval)) int MarqueeInterval;
		DCL_API TProgressBarState GetState() const;
		DCL_API void SetState(TProgressBarState);
		__declspec(property(get = GetState, put = SetState)) TProgressBarState State;
		DCL_API TRangeOrientation GetOrientation() const;
		DCL_API void SetOrientation(TRangeOrientation);
		__declspec(property(get = GetOrientation, put = SetOrientation)) TRangeOrientation Orientation;
		DCL_API int GetConfiguredPosition() const;
		DCL_API void SetRange(int Min, int Max, int Position);
		DCL_API void StepBy(int Delta);
		DCL_API void StepIt();
		using TIdentityClass = TProgressBar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		std::shared_ptr<Detail::TRangeState> NativeRange() const noexcept final
		{
			return Range_;
		}

		DCL_API bool FilterDesignInput(const Detail::TDesignInputQuery& Query) const override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;

	private:
		friend struct Detail::TRangeAccess;
		std::shared_ptr<Detail::TRangeState> Range_;
	};

	class TUpDown : public TWinControl
	{
	public:
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;

		using Dcl::TControl::GetOnMouseDown;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using Dcl::TControl::GetOnMouseMove;
		using Dcl::TControl::GetOnMouseUp;
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API explicit TUpDown(TConstructionKey);
		DCL_API int GetMin() const;
		DCL_API void SetMin(int);
		__declspec(property(get = GetMin, put = SetMin)) int Min;
		DCL_API int GetMax() const;
		DCL_API void SetMax(int);
		__declspec(property(get = GetMax, put = SetMax)) int Max;
		DCL_API int GetPosition() const;
		DCL_API void SetPosition(int);
		__declspec(property(get = GetPosition, put = SetPosition)) int Position;
		DCL_API TComponentRef<TTextEdit> GetAssociate() const;
		DCL_API void SetAssociate(TComponentRef<TTextEdit>);
		__declspec(property(get = GetAssociate, put = SetAssociate)) TComponentRef<TTextEdit> Associate;
		DCL_API int GetIncrement() const;
		DCL_API void SetIncrement(int);
		__declspec(property(get = GetIncrement, put = SetIncrement)) int Increment;
		DCL_API bool GetWrap() const;
		DCL_API void SetWrap(bool);
		__declspec(property(get = GetWrap, put = SetWrap)) bool Wrap;
		DCL_API bool GetArrowKeys() const;
		DCL_API void SetArrowKeys(bool);
		__declspec(property(get = GetArrowKeys, put = SetArrowKeys)) bool ArrowKeys;
		DCL_API bool GetThousands() const;
		DCL_API void SetThousands(bool);
		__declspec(property(get = GetThousands, put = SetThousands)) bool Thousands;
		DCL_API TRangeOrientation GetOrientation() const;
		DCL_API void SetOrientation(TRangeOrientation);
		__declspec(property(get = GetOrientation, put = SetOrientation)) TRangeOrientation Orientation;
		DCL_API int GetConfiguredPosition() const;
		DCL_API void SetRange(int Min, int Max, int Position);
		DCL_API TEvent<TUpDownChangingArgs&>& GetOnChanging() noexcept;
		DCL_API TEvent<TUpDownDirection>& GetOnClick() noexcept;
		using TIdentityClass = TUpDown;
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
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;

	private:
		friend struct Detail::TRangeAccess;
		std::shared_ptr<Detail::TRangeState> Range_;
		TEvent<TUpDownChangingArgs&> OnChanging_;
		TEvent<TUpDownDirection> OnClick_;
	};
}
