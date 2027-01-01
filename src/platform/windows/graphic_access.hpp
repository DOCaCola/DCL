#pragma once
#include <dcl/windows_graphics.hpp>

namespace Dcl
{
	class TSpeedButton;
}

namespace Dcl::Detail
{
	void ActivateSpeedButton(TSpeedButton&);
	class TNativeAccessibleSourceAdapter;

	struct TNativePaintLifetime;

	struct TGraphicState
	{
		bool Painting = false;
		std::weak_ptr<const TNativePaintLifetime> FailedPaint;
		std::shared_ptr<const TNativeAccessibleSourceAdapter> AccessibilityAdapter;
	};

	struct TGraphicParentState
	{
		std::size_t Count = 0;
		std::uint64_t Revision = 1;
		bool Composing = false;
		HDC BackgroundDc = nullptr;
		bool DeferredPaint = false;
		RECT DeferredUpdate{};
		TComponentRef<TGraphicControl> Hover, Capture;
	};

	struct TGraphicAccess
	{
		static void Initialize(TGraphicControl&);
		static TAccessiblePartId AccessiblePart(const TGraphicControl&);
		static std::shared_ptr<const TNativeAccessibleSourceAdapter>& AccessibleAdapter(TGraphicControl&);
		static std::uint64_t ParentGeneration(const TGraphicControl&);
		static TComponentRef<TGraphicControl> HitTest(TWinControl&, TPixelPoint, bool InputOnly);
		static void SetBounds(TGraphicControl&, TPixelBounds);
		static void Project(TGraphicControl&);
		static void ParentPresented(TWinControl&, TPresentationChangeFlags);
		static std::uint64_t CommandRevision(const TSpeedButton&);
		static bool Available(const TGraphicControl&);
		static void PaintSpeedButton(TSpeedButton&, TPaintCanvas&);
		static void PaintBevel(const TBevel&, TPaintCanvas&);
		static void PrepareParent(TControl&, TWinControl*);
		static void ParentChanged(TControl&, TWinControl*);
		static void Invalidate(TGraphicControl&);
		static void Changed(TGraphicControl&);
		static void PresentationChanged(TControl&);
		static void OrderChanged(TWinControl&);
		static bool HasChildren(const TWinControl&) noexcept;
		static std::optional<LRESULT> Compose(TWinControl&, HWND, UINT, WPARAM, LPARAM, bool);
		static std::optional<LRESULT> Input(TWinControl&, HWND, UINT, WPARAM, LPARAM);
		static std::optional<TPixelBounds> Bounds(const TControl&);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareShape(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareStyle(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		struct TBevelWrite;
		struct TShapeWrite;
		struct TPictureWrite;
		static std::unique_ptr<TPreparedPropertyWrite> PrepareShapeValues(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PreparePictureValues(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static void ApplyShapeValues(TShape&, std::span<const TPropertyValue>);
		static void ApplyPictureValues(TImage&, std::span<const TPropertyValue>);
		static void ProjectPicture(TImage&, TPixelBounds, TDpi);
	};
}
