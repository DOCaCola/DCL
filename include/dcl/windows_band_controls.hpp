#pragma once
#include <dcl/windows_images.hpp>
#include <dcl/windows_menus.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TBandAccess;
		struct TCoolImagesWrite;
		struct TBandBackground;
	}

	struct TBandMoveArgs
	{
		TControl& Control;
		TLogicalPoint Position;
	};

	struct TBandInfoArgs
	{
		TControl& Control;
		int GripWidth;
		int PreferredWidth;
		int RowCount;
	};

	struct TBandPaintArgs
	{
		TControl& Control;
		HDC Dc;
		RECT Grip;
		bool DrawDefault = true;
	};

	template<>
	struct TEventCppType<TBandMoveArgs>
	{
		static constexpr std::string_view Name = "Dcl::TBandMoveArgs", Header = "dcl/windows_band_controls.hpp";
	};

	template<>
	struct TEventCppType<TBandInfoArgs>
	{
		static constexpr std::string_view Name = "Dcl::TBandInfoArgs", Header = "dcl/windows_band_controls.hpp";
	};

	template<>
	struct TEventCppType<TBandPaintArgs>
	{
		static constexpr std::string_view Name = "Dcl::TBandPaintArgs", Header = "dcl/windows_band_controls.hpp";
	};

	class TCoolBand : public TComponent
	{
	public:
		DCL_API explicit TCoolBand(TConstructionKey Key);
		using TIdentityClass = TCoolBand;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TComponentRef<TWinControl> GetControl() const;
		DCL_API void SetControl(TComponentRef<TWinControl> Value);
		__declspec(property(get = GetControl, put = SetControl)) TComponentRef<TWinControl> Control;
		DCL_API std::wstring GetText() const;
		DCL_API void SetText(std::wstring Value);
		__declspec(property(get = GetText, put = SetText)) std::wstring Text;
		DCL_API int GetWidth() const;
		DCL_API void SetWidth(int Value);
		__declspec(property(get = GetWidth, put = SetWidth)) int Width;
		DCL_API int GetMinWidth() const;
		DCL_API void SetMinWidth(int Value);
		__declspec(property(get = GetMinWidth, put = SetMinWidth)) int MinWidth;
		DCL_API int GetMinHeight() const;
		DCL_API void SetMinHeight(int Value);
		__declspec(property(get = GetMinHeight, put = SetMinHeight)) int MinHeight;
		DCL_API bool GetBreak() const;
		DCL_API void SetBreak(bool Value);
		__declspec(property(get = GetBreak, put = SetBreak)) bool Break;
		DCL_API bool GetFixedSize() const;
		DCL_API void SetFixedSize(bool Value);
		__declspec(property(get = GetFixedSize, put = SetFixedSize)) bool FixedSize;
		DCL_API int GetImageIndex() const;
		DCL_API void SetImageIndex(int Value);
		__declspec(property(get = GetImageIndex, put = SetImageIndex)) int ImageIndex;
		DCL_API bool GetVisible() const;
		DCL_API void SetVisible(bool Value);
		__declspec(property(get = GetVisible, put = SetVisible)) bool Visible;
		DCL_API TImageCollection GetBitmap() const;
		DCL_API void SetBitmap(const TImageCollection& Value);
		__declspec(property(get = GetBitmap, put = SetBitmap)) TImageCollection Bitmap;
		DCL_API TColorValue GetBackgroundColor() const;
		DCL_API void SetBackgroundColor(TColorValue Value);
		__declspec(property(get = GetBackgroundColor, put = SetBackgroundColor)) TColorValue BackgroundColor;

	protected:
		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;

	private:
		friend class TCoolBar;
		friend struct Detail::TBandAccess;
		TComponentRef<TWinControl> Control_ = {};
		std::wstring Text_ = {};
		int Width_ = 40;
		int MinWidth_ = 0;
		int MinHeight_ = 25;
		bool Break_ = true;
		bool FixedSize_ = false;
		int ImageIndex_ = -1;
		bool Visible_ = true;
		TImageCollection Bitmap_;
		TColorValue BackgroundColor_ = TParentColor{};
	};

	class TCoolBar : public TPanel
	{
	public:
		DCL_API explicit TCoolBar(TConstructionKey Key);
		using TIdentityClass = TCoolBar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API bool GetFixedOrder() const;
		DCL_API void SetFixedOrder(bool Value);
		__declspec(property(get = GetFixedOrder, put = SetFixedOrder)) bool FixedOrder;
		DCL_API bool GetShowChevron() const;
		DCL_API void SetShowChevron(bool Value);
		__declspec(property(get = GetShowChevron, put = SetShowChevron)) bool ShowChevron;
		DCL_API bool GetShowText() const;
		DCL_API void SetShowText(bool Value);
		__declspec(property(get = GetShowText, put = SetShowText)) bool ShowText;
		DCL_API bool GetVertical() const;
		DCL_API void SetVertical(bool Value);
		__declspec(property(get = GetVertical, put = SetVertical)) bool Vertical;
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList> Value);
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		DCL_API TCoolBand& AddBand();
		DCL_API std::size_t GetBandCount() const;
		DCL_API TCoolBand& GetBand(std::size_t Index) const;
		DCL_API void MoveBand(std::size_t From, std::size_t To);
		DCL_API TEvent<>& GetOnChange() noexcept;

	protected:
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API void ChildDetached(TControl&) noexcept override;
		DCL_API bool PresentsChild(const TWinControl&) const override;
		DCL_API bool ArrangeHostedChildren(Detail::THostedLayout&) override;
		DCL_API void NativeChildCreated(TWinControl&) override;
		DCL_API void NativeHandleCreated() override;
		DCL_API void ValidateChildParent(const TControl& Child, TWinControl* Parent) const override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API void ApplyNativeContentColors(const Detail::TNativeContentColors&) override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;
		DCL_API std::unique_ptr<TPreparedOwnershipChange> PrepareOwnershipChange(const TOwnershipChange&) override;
		DCL_API void OwnedComponentAdded(TComponent&) noexcept override;
		DCL_API void OwnedComponentRemoved(TComponent&) noexcept override;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;

	private:
		friend struct Detail::TBandAccess;
		friend struct Detail::TCoolImagesWrite;
		TEvent<> Change_;
		bool Updating_ = false;
		std::optional<TNativeImageView> View_;
		std::vector<std::shared_ptr<Detail::TBandBackground>> Backgrounds_;
		bool FixedOrder_ = false;
		bool ShowChevron_ = false;
		bool ShowText_ = true;
		bool Vertical_ = false;
		TComponentRef<TImageList> Images_ = {};
	};

	class TControlBar : public TPanel
	{
	public:
		DCL_API explicit TControlBar(TConstructionKey Key);
		using TIdentityClass = TControlBar;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API int GetRowSize() const;
		DCL_API void SetRowSize(int Value);
		__declspec(property(get = GetRowSize, put = SetRowSize)) int RowSize;
		DCL_API bool GetRowSnap() const;
		DCL_API void SetRowSnap(bool Value);
		__declspec(property(get = GetRowSnap, put = SetRowSnap)) bool RowSnap;
		DCL_API bool GetAutoDrag() const;
		DCL_API void SetAutoDrag(bool Value);
		__declspec(property(get = GetAutoDrag, put = SetAutoDrag)) bool AutoDrag;
		DCL_API bool GetAutoDock() const;
		DCL_API void SetAutoDock(bool Value);
		__declspec(property(get = GetAutoDock, put = SetAutoDock)) bool AutoDock;
		DCL_API TBarDrawingStyle GetDrawingStyle() const;
		DCL_API void SetDrawingStyle(TBarDrawingStyle Value);
		__declspec(property(get = GetDrawingStyle, put = SetDrawingStyle)) TBarDrawingStyle DrawingStyle;
		DCL_API TLogicalPoint GetBandPosition(const TControl&) const;
		DCL_API void SetBandPosition(TControl&, TLogicalPoint);
		DCL_API TEvent<TBandMoveArgs&>& GetOnBandMove() noexcept;
		DCL_API TEvent<TBandInfoArgs&>& GetOnBandInfo() noexcept;
		DCL_API TEvent<TBandPaintArgs&>& GetOnBandPaint() noexcept;

	protected:
		DCL_API Detail::TDockSitePolicy DockSitePolicy() const override;
		DCL_API bool ArrangeHostedChildren(Detail::THostedLayout&) override;
		DCL_API void PrepareChildPlacement(const TControl& Child, Detail::TChildPlacement& Placement) const override;
		DCL_API std::vector<TPropertyAssignment> SaveChildPlacement(const TControl& Child) const override;
		DCL_API void RestoreChildPlacement(TControl& Child, std::span<const TPropertyAssignment> Placement) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API TResizeRedraw GetResizeRedraw() const noexcept override;
		DCL_API bool EraseNativeContentBackground(HDC) override;

	private:
		friend struct Detail::TBandAccess;
		friend struct Detail::TLayoutAccess;
		std::vector<std::pair<TComponentId, int>> GripWidths_;
		struct TPositionWrite;
		static const TClassDescriptor& ChildPlacement();
		TEvent<TBandMoveArgs&> Move_;
		TEvent<TBandInfoArgs&> Info_;
		TEvent<TBandPaintArgs&> Paint_;
		TComponentRef<TControl> Dragging_;
		TPixelPoint DragOffset_{};
		int RowSize_ = 26;
		bool RowSnap_ = true;
		bool AutoDrag_ = true;
		bool AutoDock_ = true;
		TBarDrawingStyle DrawingStyle_ = TBarDrawingStyle::Normal;
	};
}
