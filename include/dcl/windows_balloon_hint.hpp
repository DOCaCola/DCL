#pragma once
#include <dcl/windows_images.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TBalloonHintState;
		struct TBalloonHintTestAccess;
	} // namespace Detail

	enum class TBalloonHintStyle
	{
		Standard,
		Balloon
	};

	class TBalloonHint final : public TComponent
	{
	public:
		DCL_API explicit TBalloonHint(TConstructionKey Key);
		using TIdentityClass = TBalloonHint;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

		DCL_API std::uint32_t GetDelay() const;
		DCL_API void SetDelay(std::uint32_t Value);
		DCL_API int GetHideAfter() const;
		DCL_API void SetHideAfter(int Value);
		DCL_API TBalloonHintStyle GetStyle() const;
		DCL_API void SetStyle(TBalloonHintStyle Value);
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList> Value);

		__declspec(property(get = GetDelay, put = SetDelay)) std::uint32_t Delay;
		__declspec(property(get = GetHideAfter, put = SetHideAfter)) int HideAfter;
		__declspec(property(get = GetStyle, put = SetStyle)) TBalloonHintStyle Style;
		__declspec(property(get = GetImages, put = SetImages)) TComponentRef<TImageList> Images;

		DCL_API void ShowHint(TControl& Target, std::wstring_view Title, std::wstring_view Description, int ImageIndex = -1);
		DCL_API void ShowHint(
			TForm& OwnerForm, TPixelBounds ScreenBounds, std::wstring_view Title, std::wstring_view Description, int ImageIndex = -1);
		DCL_API void HideHint();

	protected:
		DCL_API ~TBalloonHint() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;

	private:
		friend struct Detail::TBalloonHintState;
		friend struct Detail::TBalloonHintTestAccess;
		struct TWrite;
		std::shared_ptr<Detail::TBalloonHintState> State_;
	};
} // namespace Dcl
