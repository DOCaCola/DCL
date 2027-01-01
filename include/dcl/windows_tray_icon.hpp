#pragma once
#include <dcl/windows_images.hpp>
#include <dcl/windows_input.hpp>
#include <dcl/windows_menus.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TTrayIconService;
		struct TTrayIconState;
	} // namespace Detail

	struct TTrayMouseArgs
	{
		TPixelPoint ScreenPosition;
		TShiftState Shift;
		std::optional<TMouseButton> Button;
	};

	template<>
	struct TEventCppType<TTrayMouseArgs>
	{
		static constexpr std::string_view Name = "Dcl::TTrayMouseArgs";
		static constexpr std::string_view Header = "dcl/windows_tray_icon.hpp";
	};
	enum class TBalloonFlags
	{
		None,
		Info,
		Warning,
		Error
	};

	class TTrayIcon final : public TComponent
	{
	public:
		DCL_API explicit TTrayIcon(TConstructionKey Key);
		using TIdentityClass = TTrayIcon;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TComponentRef<TImageList> GetIcons() const;
		DCL_API void SetIcons(TComponentRef<TImageList>);
		__declspec(property(get = GetIcons, put = SetIcons)) TComponentRef<TImageList> Icons;
		DCL_API std::int64_t GetIconIndex() const;
		DCL_API void SetIconIndex(std::int64_t);
		__declspec(property(get = GetIconIndex, put = SetIconIndex)) std::int64_t IconIndex;
		DCL_API bool GetAnimate() const;
		DCL_API void SetAnimate(bool);
		__declspec(property(get = GetAnimate, put = SetAnimate)) bool Animate;
		DCL_API std::int64_t GetAnimateInterval() const;
		DCL_API void SetAnimateInterval(std::int64_t);
		__declspec(property(get = GetAnimateInterval, put = SetAnimateInterval)) std::int64_t AnimateInterval;
		DCL_API std::int64_t GetBalloonTimeout() const;
		DCL_API void SetBalloonTimeout(std::int64_t);
		__declspec(property(get = GetBalloonTimeout, put = SetBalloonTimeout)) std::int64_t BalloonTimeout;

		TEvent<const TTrayMouseArgs&>& GetOnMouseDown() noexcept
		{
			return MouseDown_;
		}

		TEvent<const TTrayMouseArgs&>& GetOnMouseMove() noexcept
		{
			return MouseMove_;
		}

		TEvent<const TTrayMouseArgs&>& GetOnMouseUp() noexcept
		{
			return MouseUp_;
		}

		DCL_API bool GetVisible() const;
		DCL_API void SetVisible(bool);
		DCL_API std::wstring_view GetHint() const;
		DCL_API void SetHint(std::wstring_view);
		DCL_API TImageCollection GetIcon() const;
		DCL_API void SetIcon(const TImageCollection&);
		DCL_API TComponentRef<TContextMenu> GetContextMenu() const;
		DCL_API void SetContextMenu(TComponentRef<TContextMenu>);
		DCL_API std::wstring_view GetBalloonTitle() const;
		DCL_API void SetBalloonTitle(std::wstring_view);
		DCL_API std::wstring_view GetBalloonHint() const;
		DCL_API void SetBalloonHint(std::wstring_view);
		DCL_API TBalloonFlags GetBalloonFlags() const;
		DCL_API void SetBalloonFlags(TBalloonFlags);
		DCL_API TEvent<>& GetOnAnimate() noexcept;
		DCL_API TEvent<>& GetOnClick() noexcept;
		DCL_API TEvent<>& GetOnDblClick() noexcept;
		DCL_API TEvent<>& GetOnBalloonClick() noexcept;
		DCL_API void ShowBalloonHint();
		__declspec(property(get = GetVisible, put = SetVisible)) bool Visible;
		__declspec(property(get = GetHint, put = SetHint)) std::wstring_view Hint;
		__declspec(property(get = GetIcon, put = SetIcon)) TImageCollection Icon;
		__declspec(property(get = GetContextMenu, put = SetContextMenu)) TComponentRef<TContextMenu> ContextMenu;
		__declspec(property(get = GetBalloonTitle, put = SetBalloonTitle)) std::wstring_view BalloonTitle;
		__declspec(property(get = GetBalloonHint, put = SetBalloonHint)) std::wstring_view BalloonHint;
		__declspec(property(get = GetBalloonFlags, put = SetBalloonFlags)) TBalloonFlags BalloonFlags;

	protected:
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		DCL_API ~TTrayIcon() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;

	private:
		friend struct Detail::TTrayIconService;
		void ValidateContextMenu(TComponentRef<TContextMenu>) const;
		struct TWrite;
		std::unique_ptr<Detail::TTrayIconState> State_;
		TEvent<const TTrayMouseArgs&> MouseDown_, MouseMove_, MouseUp_;
		TEvent<> OnAnimate_, OnClick_, OnDblClick_, OnBalloonClick_;
	};
} // namespace Dcl
