#pragma once
#include <dcl/api.hpp>
#include <dcl/windows.hpp>
#include <dcl/image_collection.hpp>
#include <commctrl.h>

namespace Dcl
{
	namespace Detail
	{
		template<class C>
		struct TGridImages;
		struct TImageProjection;
		struct TImageState;
		struct TImageAccess;
		struct TImageTestAccess;
		struct TBarAccess;
	}
	enum class TImageColorDepth
	{
		Color16,
		Color24,
		Color32
	};

	// A generation is retained independently of its source component. Use and
	// release the view on its creating UI thread; its native handle is borrowed.
	class TNativeImageView final
	{
	public:
		DCL_API TNativeImageView(const TNativeImageView&);
		DCL_API TNativeImageView& operator=(const TNativeImageView&);
		DCL_API ~TNativeImageView() noexcept;
		DCL_API HIMAGELIST GetHandle() const;
		DCL_API TDpi GetDpi() const;
		DCL_API TPixelSize GetPixelSize() const;

	private:
		friend class TImageList;
		friend struct Detail::TImageAccess;
		TNativeImageView(std::shared_ptr<Detail::TImageProjection>, TDpi);
		std::shared_ptr<Detail::TImageProjection> Projection_;
		TDpi Dpi_;
	};

	class TImageList : public TComponent
	{
	public:
		DCL_API TImageList(TConstructionKey Key, TPixelSize SourceSize = { 16, 16 }, TImageColorDepth Depth = TImageColorDepth::Color32,
			TLogicalSize DisplaySize = { 16, 16 });
		DCL_API TPixelSize GetSourceSize() const;
		DCL_API void SetSourceSize(TPixelSize Size);
		DCL_API TLogicalSize GetDisplaySize() const;
		DCL_API void SetDisplaySize(TLogicalSize Size);
		DCL_API TImageColorDepth GetColorDepth() const;
		DCL_API void SetColorDepth(TImageColorDepth Depth);
		DCL_API std::size_t GetCount() const;
		DCL_API TNativeImageView AcquireNativeView(TDpi Dpi) const;
		DCL_API TImageCollection GetImages() const;
		DCL_API void SetImages(const TImageCollection& Images);
		DCL_API int AddAsset(const TImageAsset& Image);
		DCL_API void ReplaceAsset(std::size_t Index, const TImageAsset& Image);
		DCL_API int AddImage(const TImageEntry& Image);
		DCL_API void ReplaceImage(std::size_t Index, const TImageEntry& Image);
		DCL_API int AddPng(std::span<const std::byte> Png);
		DCL_API void ReplacePng(std::size_t Index, std::span<const std::byte> Png);
		DCL_API void Remove(std::size_t Index);
		DCL_API void Move(std::size_t From, std::size_t To);
		DCL_API int AddIcon(HICON Icon);
		// Bitmap and mask must be unselected from every DC and stable during the call.
		// The source is copied; readback failure refuses before mutation. Ownership stays with the caller.
		DCL_API int AddBitmap(HBITMAP Bitmap, TBitmapAlphaMode Alpha, HBITMAP Mask = nullptr);
		DCL_API int AddIconResource(HINSTANCE Module, LPCWSTR Name);
		DCL_API int AddBitmapResource(HINSTANCE Module, LPCWSTR Name, TBitmapAlphaMode Alpha, HBITMAP Mask = nullptr);
		using TIdentityClass = TImageList;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		virtual void ColorModeChanged()
		{
		}

		DCL_API ~TImageList() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent&) override;

	private:
		friend struct Detail::TBarAccess;
		friend struct Detail::TCommandAccess;
		friend struct Detail::TButtonAccess;
		friend struct Detail::TImageAccess;
		friend struct Detail::TImageTestAccess;
		friend struct Detail::TCollectionAccess;
		friend class TToolBar;
		friend class TListView;
		friend class TActionList;
		TPixelSize Size_;
		TLogicalSize DisplaySize_;
		TImageColorDepth Depth_;
		std::shared_ptr<Detail::TImageState> State_;
	};
}
