#pragma once
#include <dcl/windows_images.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TPopupNotifierState;
		struct TPopupNotifierTestAccess;
	} // namespace Detail

	class TPopupNotifier final : public TComponent
	{
	public:
		DCL_API explicit TPopupNotifier(TConstructionKey Key);
		using TIdentityClass = TPopupNotifier;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API bool GetVisible() const;
		DCL_API void SetVisible(bool);
		DCL_API std::wstring GetTitle() const;
		DCL_API void SetTitle(const std::wstring&);
		DCL_API std::wstring GetText() const;
		DCL_API void SetText(const std::wstring&);
		DCL_API TImageCollection GetIcon() const;
		DCL_API void SetIcon(const TImageCollection&);
		DCL_API TColorValue GetColor() const;
		DCL_API void SetColor(const TColorValue&);
		DCL_API TFontValue GetTitleFont() const;
		DCL_API void SetTitleFont(const TFontValue&);
		DCL_API TFontValue GetTextFont() const;
		DCL_API void SetTextFont(const TFontValue&);
		__declspec(property(get = GetVisible, put = SetVisible)) bool Visible;
		__declspec(property(get = GetTitle, put = SetTitle)) std::wstring Title;
		__declspec(property(get = GetText, put = SetText)) std::wstring Text;
		__declspec(property(get = GetIcon, put = SetIcon)) TImageCollection Icon;
		__declspec(property(get = GetColor, put = SetColor)) TColorValue Color;
		__declspec(property(get = GetTitleFont, put = SetTitleFont)) TFontValue TitleFont;
		__declspec(property(get = GetTextFont, put = SetTextFont)) TFontValue TextFont;
		DCL_API TEvent<>& GetOnClose() noexcept;
		DCL_API void Show();
		DCL_API void ShowAtPos(TPixelPoint ScreenPoint);
		DCL_API void Hide();

	protected:
		DCL_API ~TPopupNotifier() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;

	private:
		friend struct Detail::TPopupNotifierState;
		friend struct Detail::TPopupNotifierTestAccess;
		template<auto Member>
		struct TWrite;
		std::unique_ptr<Detail::TPopupNotifierState> State_;
	};
} // namespace Dcl
