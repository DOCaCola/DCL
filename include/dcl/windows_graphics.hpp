#pragma once
#include <dcl/windows.hpp>
#include <dcl/paint_values.hpp>
#include <dcl/windows_images.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TPaintCanvasState;
		struct TGraphicAccess;
		struct TGraphicState;
	}

	class TPaintCanvas
	{
	public:
		TPaintCanvas(const TPaintCanvas&) = delete;
		TPaintCanvas& operator=(const TPaintCanvas&) = delete;
		DCL_API TLogicalBounds GetBounds() const;
		DCL_API TLogicalBounds GetUpdateBounds() const;
		DCL_API TDpi GetDpi() const;
		DCL_API void Line(TLogicalPoint From, TLogicalPoint To, const TPenValue&);
		DCL_API void Rectangle(TLogicalBounds, const TPenValue&, const TBrushValue&);
		DCL_API void RoundRectangle(TLogicalBounds, TLogicalSize Radius, const TPenValue&, const TBrushValue&);
		DCL_API void Ellipse(TLogicalBounds, const TPenValue&, const TBrushValue&);
		DCL_API void Text(TLogicalBounds, std::wstring_view, const TFontValue&, const TColorValue&);
		DCL_API void Image(TLogicalBounds, const TNativeImageView&, int Index, bool Transparent = true);

	private:
		friend struct Detail::TGraphicAccess;
		friend class TShape;
		friend class TImage;

		explicit TPaintCanvas(Detail::TPaintCanvasState& State)
			: State_(&State)
		{
		}

		Detail::TPaintCanvasState* State_;
	};

	struct TPaintEventArgs
	{
		TPaintCanvas& Canvas;
		const TLogicalBounds UpdateBounds;
	};

	template<>
	struct TEventCppType<TPaintEventArgs>
	{
		static constexpr std::string_view Name = "Dcl::TPaintEventArgs";
		static constexpr std::string_view Header = "dcl/windows_graphics.hpp";
	};

	class TGraphicControl : public TControl
	{
	public:
		DCL_API void Invalidate();
		using TIdentityClass = TGraphicControl;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		virtual void PointerStateChanged()
		{
		}

		TGraphicControl* GraphicControl() noexcept final
		{
			return this;
		}

		DCL_API explicit TGraphicControl(TConstructionKey, TAccessibleRole);
		DCL_API ~TGraphicControl() noexcept override;
		DCL_API virtual void Paint(TPaintCanvas&) = 0;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API void ApplyCaption(const std::wstring&) override;
		DCL_API void ApplyNativePixelBounds(TPixelBounds) override;
		DCL_API void ApplyVisible(bool) override;
		DCL_API void ApplyEnabled(bool) override;
		DCL_API void PrepareControlDisposal() noexcept override;

	private:
		friend struct Detail::TGraphicAccess;
		const TAccessibleRole GraphicRole_;
		std::shared_ptr<Detail::TGraphicState> Graphic_;
	};

	class TPaintBox : public TGraphicControl
	{
	public:
		DCL_API explicit TPaintBox(TConstructionKey);
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		using TControl::GetOnMouseDown;
		using TControl::GetOnMouseUp;
		using TControl::GetOnMouseMove;
		using TControl::GetOnMouseEnter;
		using TControl::GetOnMouseLeave;
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API TEvent<TPaintEventArgs&>& GetOnPaint() noexcept;
		using TIdentityClass = TPaintBox;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API ~TPaintBox() noexcept override;
		DCL_API void Paint(TPaintCanvas&) override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;

	private:
		TEvent<TPaintEventArgs&> Paint_;
	};
	enum class TBevelShape
	{
		Box,
		Frame,
		TopLine,
		BottomLine,
		LeftLine,
		RightLine,
		Spacer
	};
	enum class TBevelStyle
	{
		Lowered,
		Raised
	};

	class TBevel : public TGraphicControl
	{
	public:
		DCL_API explicit TBevel(TConstructionKey);
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		using TControl::GetOnMouseDown;
		using TControl::GetOnMouseUp;
		using TControl::GetOnMouseMove;
		using TControl::GetOnMouseEnter;
		using TControl::GetOnMouseLeave;

		TEvent<TPaintEventArgs&>& GetOnPaint() noexcept
		{
			return PaintEvent_;
		}

		DCL_API TBevelShape GetShape() const;
		DCL_API void SetShape(TBevelShape);
		DCL_API TBevelStyle GetStyle() const;
		DCL_API void SetStyle(TBevelStyle);
		__declspec(property(get = GetShape, put = SetShape)) TBevelShape Shape;
		__declspec(property(get = GetStyle, put = SetStyle)) TBevelStyle Style;
		using TIdentityClass = TBevel;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API ~TBevel() noexcept override;
		DCL_API void Paint(TPaintCanvas&) override;

	private:
		friend struct Detail::TGraphicAccess;
		TEvent<TPaintEventArgs&> PaintEvent_;
		TBevelShape Shape_ = TBevelShape::Box;
		TBevelStyle Style_ = TBevelStyle::Lowered;
		std::uint64_t StyleRevision_ = 0;
	};
	enum class TShapeKind
	{
		Rectangle,
		Square,
		RoundRect,
		RoundSquare,
		Ellipse,
		Circle,
		SquaredDiamond,
		Diamond,
		Triangle,
		TriangleLeft,
		TriangleRight,
		TriangleDown,
		Star,
		StarDown,
		Polygon
	};

	struct TShapePoints
	{
		TLogicalBounds Bounds;
		std::vector<TLogicalPoint> Points;
		bool Winding = false;
	};

	template<>
	struct TEventCppType<TShapePoints>
	{
		static constexpr std::string_view Name = "Dcl::TShapePoints";
		static constexpr std::string_view Header = "dcl/windows_graphics.hpp";
	};

	class TShape : public TGraphicControl
	{
	public:
		DCL_API explicit TShape(TConstructionKey);
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		using TControl::GetOnMouseDown;
		using TControl::GetOnMouseUp;
		using TControl::GetOnMouseMove;
		using TControl::GetOnMouseEnter;
		using TControl::GetOnMouseLeave;

		TEvent<TPaintEventArgs&>& GetOnPaint() noexcept
		{
			return PaintEvent_;
		}

		TEvent<TShapePoints&>& GetOnShapePoints() noexcept
		{
			return Points_;
		}

		TEvent<>& GetOnShapeClick() noexcept
		{
			return ShapeClick_;
		}

		DCL_API bool PtInShape(TPixelPoint);
		DCL_API TShapeKind GetShape() const;
		DCL_API void SetShape(TShapeKind);
		DCL_API TPenValue GetPen() const;
		DCL_API void SetPen(const TPenValue&);
		DCL_API TBrushValue GetBrush() const;
		DCL_API void SetBrush(const TBrushValue&);
		__declspec(property(get = GetShape, put = SetShape)) TShapeKind Shape;
		__declspec(property(get = GetPen, put = SetPen)) TPenValue Pen;
		__declspec(property(get = GetBrush, put = SetBrush)) TBrushValue Brush;
		using TIdentityClass = TShape;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API void DispatchInputClick(const Detail::TControlInputFrame& Input) override;
		DCL_API ~TShape() noexcept override;
		DCL_API void Paint(TPaintCanvas&) override;

	private:
		friend struct Detail::TGraphicAccess;
		TEvent<TPaintEventArgs&> PaintEvent_;
		TEvent<TShapePoints&> Points_;
		TEvent<> ShapeClick_;
		TShapeKind Shape_ = TShapeKind::Rectangle;
		TPenValue Pen_;
		TBrushValue Brush_;
		std::uint64_t StyleRevision_ = 0;
	};

	namespace Detail
	{
		struct TPictureState;
	}

	class TImage : public TGraphicControl
	{
	public:
		DCL_API explicit TImage(TConstructionKey);
		using TControl::GetOnClick;
		using TControl::GetOnDblClick;
		using TControl::GetOnMouseDown;
		using TControl::GetOnMouseUp;
		using TControl::GetOnMouseMove;
		using TControl::GetOnMouseEnter;
		using TControl::GetOnMouseLeave;
		DCL_API TImageCollection GetPicture() const;
		DCL_API void SetPicture(const TImageCollection&);
		DCL_API bool GetStretch() const;
		DCL_API void SetStretch(bool);
		DCL_API bool GetCenter() const;
		DCL_API void SetCenter(bool);
		DCL_API bool GetProportional() const;
		DCL_API void SetProportional(bool);
		DCL_API bool GetTransparent() const;
		DCL_API void SetTransparent(bool);
		DCL_API bool GetAutoSize() const;
		DCL_API void SetAutoSize(bool);
		__declspec(property(get = GetPicture, put = SetPicture)) TImageCollection Picture;
		__declspec(property(get = GetStretch, put = SetStretch)) bool Stretch;
		__declspec(property(get = GetCenter, put = SetCenter)) bool Center;
		__declspec(property(get = GetProportional, put = SetProportional)) bool Proportional;
		__declspec(property(get = GetTransparent, put = SetTransparent)) bool Transparent;
		__declspec(property(get = GetAutoSize, put = SetAutoSize)) bool AutoSize;
		using TIdentityClass = TImage;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API ~TImage() noexcept override;
		DCL_API std::optional<TLogicalSize> GetAutomaticSize() const override;
		DCL_API void PrepareControlDisposal() noexcept override;
		DCL_API void Paint(TPaintCanvas&) override;
		DCL_API void ApplyNativePixelBounds(TPixelBounds) override;

	private:
		friend struct Detail::TGraphicAccess;
		TImageCollection Picture_;
		bool Stretch_ = false, Center_ = false, Proportional_ = false, Transparent_ = false, AutoSize_ = false;
		std::shared_ptr<Detail::TPictureState> PictureState_;
		std::uint64_t PictureRevision_ = 0;
	};

}
