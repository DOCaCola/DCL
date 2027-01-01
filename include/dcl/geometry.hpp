#pragma once
#include <dcl/api.hpp>
#include <optional>
#include <stdexcept>
#include <variant>

namespace Dcl
{

	struct TInsets
	{
		int Left = 0, Top = 0, Right = 0, Bottom = 0;
		bool operator==(const TInsets&) const = default;
	};

	inline void ValidateInsets(const TInsets& Value)
	{
		if (Value.Left < 0 || Value.Top < 0 || Value.Right < 0 || Value.Bottom < 0)
			throw std::out_of_range("Layout spacing cannot be negative.");
	}

	struct TLogicalPoint
	{
		int X = 0, Y = 0;
		bool operator==(const TLogicalPoint&) const = default;
	};

	struct TLogicalSize
	{
		int Width = 0, Height = 0;
		bool operator==(const TLogicalSize&) const = default;
	};

	struct TLogicalBounds
	{
		int Left = 0, Top = 0, Width = 0, Height = 0;
		bool operator==(const TLogicalBounds&) const = default;
	};

	struct TPixelPoint
	{
		int X = 0, Y = 0;
		bool operator==(const TPixelPoint&) const = default;
	};

	struct TPixelSize
	{
		int Width = 0, Height = 0;
		bool operator==(const TPixelSize&) const = default;
	};

	struct TPixelBounds
	{
		int Left = 0, Top = 0, Width = 0, Height = 0;
		bool operator==(const TPixelBounds&) const = default;
	};

	class TDpi
	{
	public:
		explicit constexpr TDpi(unsigned Value)
			: Value_(Value)
		{
			if (Value == 0 || Value > 9600)
				throw std::out_of_range("DPI must be in 1..9600.");
		}

		constexpr unsigned GetValue() const noexcept
		{
			return Value_;
		}

		__declspec(property(get = GetValue)) unsigned Value;
		bool operator==(const TDpi&) const = default;

	private:
		unsigned Value_;
	};

	struct TChildGeometry
	{
		TLogicalPoint Position;
		std::optional<int> Width, Height;
		bool operator==(const TChildGeometry&) const = default;
	};

	struct TFormGeometry
	{
		TPixelPoint DesktopPosition;
		TLogicalSize ClientSize;
		bool operator==(const TFormGeometry&) const = default;
	};

	struct TManagedGeometry
	{
		bool operator==(const TManagedGeometry&) const = default;
	};

	using TControlGeometry = std::variant<TChildGeometry, TFormGeometry, TManagedGeometry>;

	// Bounds project their edges together; size conversion has no position anchor.
	DCL_API TPixelPoint LogicalToPixels(TLogicalPoint Value, TDpi Dpi);
	DCL_API TPixelSize LogicalToPixels(TLogicalSize Value, TDpi Dpi);
	DCL_API TPixelBounds LogicalToPixels(TLogicalBounds Value, TDpi Dpi);
	DCL_API TLogicalPoint PixelsToLogical(TPixelPoint Value, TDpi Dpi);
	DCL_API TLogicalSize PixelsToLogical(TPixelSize Value, TDpi Dpi);
	DCL_API TLogicalBounds PixelsToLogical(TPixelBounds Value, TDpi Dpi);

} // namespace Dcl
