#pragma once
#include <dcl/windows_images.hpp>
#include <dcl/windows_scrolling.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TCategoryAccess;
	}

	class TCategoryPanelGroup : public TScrollBox
	{
	public:
		DCL_API explicit TCategoryPanelGroup(TConstructionKey Key);
		DCL_API int GetHeaderHeight() const;
		DCL_API void SetHeaderHeight(int Value);
		__declspec(property(get = GetHeaderHeight, put = SetHeaderHeight)) int HeaderHeight;
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList> Value);
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;
		using TIdentityClass = TCategoryPanelGroup;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API std::optional<std::size_t> ChildInsertionIndex(TPixelPoint At, const TControl* Moving) const override;

		TPixelPoint ChildOrderDirection() const override
		{
			return { 0, 1 };
		}

		DCL_API bool ArrangeHostedChildren(Detail::THostedLayout&) override;
		DCL_API void ValidateChildParent(const TControl& Child, TWinControl* Parent) const override;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;

	private:
		friend struct Detail::TCategoryAccess;
		int HeaderHeight_ = 24;
		TComponentRef<TImageList> Images_;
	};

	class TCategoryPanel : public TPanel
	{
	public:
		DCL_API explicit TCategoryPanel(TConstructionKey Key);
		DCL_API bool GetCollapsed() const;
		DCL_API void SetCollapsed(bool Value);

		TEvent<>& GetOnExpand() noexcept
		{
			return Expand_;
		}

		TEvent<>& GetOnCollapse() noexcept
		{
			return Collapse_;
		}

		__declspec(property(get = GetCollapsed, put = SetCollapsed)) bool Collapsed;
		DCL_API int GetCollapsedImageIndex() const;
		DCL_API void SetCollapsedImageIndex(int Value);
		__declspec(property(get = GetCollapsedImageIndex, put = SetCollapsedImageIndex)) int CollapsedImageIndex;
		DCL_API int GetExpandedImageIndex() const;
		DCL_API void SetExpandedImageIndex(int Value);
		__declspec(property(get = GetExpandedImageIndex, put = SetExpandedImageIndex)) int ExpandedImageIndex;
		using TIdentityClass = TCategoryPanel;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		bool PresentsChild(const TWinControl&) const override
		{
			return GetMode() == TCreationMode::Design || !Collapsed_;
		}

		bool MeasureChildren() const override
		{
			return !GetCollapsed();
		}

		DCL_API void ValidateVisualParent(TWinControl* Parent) const override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API UINT GetDialogCode() const override;
		DCL_API void ApplyCaption(const std::wstring& Value) override;

	private:
		friend struct Detail::TCategoryAccess;
		bool Collapsed_ = false;
		TEvent<> Expand_, Collapse_;
		int CollapsedImage_ = -1;
		int ExpandedImage_ = -1;
	};
}
