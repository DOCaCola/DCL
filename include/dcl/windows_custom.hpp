#pragma once
#include <dcl/api.hpp>
#include <dcl/windows.hpp>
#include <optional>

namespace Dcl
{
	struct TCustomControlLayoutMetadata
	{
		std::vector<TPropertyDescriptor> Properties;
		std::vector<TPropertyAssignment> Defaults;
		TLayoutCapabilities Capabilities;
	};

	DCL_API const TCustomControlLayoutMetadata& GetCustomControlLayoutMetadata();

	struct TThemeElement
	{
		std::wstring_view ClassName;
		int Part;
		bool operator==(const TThemeElement&) const = default;
	};
	enum class TCustomInputKind
	{
		PointerDown,
		PointerMove,
		PointerUp,
		KeyDown,
		KeyUp,
		Character,
		Wheel,
		Cancel,
		HorizontalWheel
	};
	enum class TPointerButton
	{
		None,
		Left,
		Middle,
		Right,
		X1,
		X2
	};

	struct TCustomInput
	{
		TCustomInputKind Kind;
		TPixelPoint ClientPosition{};
		TPointerButton Button = TPointerButton::None;
		unsigned Key = 0;
		int WheelDelta = 0;
		bool Shift = false, Control = false, Alt = false, Repeat = false;
		bool DoubleClick = false;
	};

	enum class TCustomPaintStyle
	{
		Default,
		Opaque
	};

	enum class TCustomPaintBuffering
	{
		Buffered,
		Direct
	};

	class TCustomControl : public TWinControl
	{
	public:
		using TWinControl::GetOnEnter;
		using TWinControl::GetOnExit;
		using TWinControl::GetOnKeyDown;
		using TWinControl::GetOnKeyPress;
		using TWinControl::GetOnKeyUp;
		using TControl::GetOnMouseDown;
		using TControl::GetOnMouseEnter;
		using TControl::GetOnMouseLeave;
		using TControl::GetOnMouseMove;
		using TControl::GetOnMouseUp;

		DCL_API explicit TCustomControl(TConstructionKey Key);
		DCL_API void Invalidate();
		using TIdentityClass = TCustomControl;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API TCustomControl(TConstructionKey Key, TConstructionModes Modes);
		DCL_API TCustomControl(TConstructionKey Key, TCustomPaintStyle PaintStyle, TConstructionModes Modes = TConstructionModes::RuntimeAndDesign);
		DCL_API TCustomControl(TConstructionKey Key, TCustomPaintStyle PaintStyle, TCustomPaintBuffering Buffering,
			TConstructionModes Modes = TConstructionModes::RuntimeAndDesign);
		DCL_API ~TCustomControl() noexcept override;
		DCL_API virtual void Paint(HDC BorrowedDc, const RECT& UpdateRect);
		DCL_API bool Input(const TCustomInput& Value) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		// Logical declaration: callable without an HWND; independent of Font,
		// Color, DPI and native projections. Invalidate after it changes.
		// DCL never calls this hook during construction.
		DCL_API virtual std::optional<TThemeElement> GetThemeElement() const;
		// Paint-time interaction state, for example focus, hot or pressed.
		// DCL never calls this hook during construction.
		DCL_API virtual int GetThemeState() const;
		DCL_API UINT GetDialogCode() const override;
		DCL_API virtual HCURSOR GetClientCursor() const;
		DCL_API virtual void CancelInteraction();
		DCL_API virtual void ReleaseInteraction();

	private:
		friend struct Detail::TCustomAccess;
		friend struct Detail::TNativeThemeAccess;
		friend struct Detail::TCollectionAccess;
		friend struct Detail::TLayoutAccess;
		friend class TWinControl;
	};
}
