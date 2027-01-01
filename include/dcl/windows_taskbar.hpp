#pragma once
#include <dcl/windows_images.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TTaskbarState;
	}

	enum class TTaskbarProgressState
	{
		None,
		Indeterminate,
		Normal,
		Error,
		Paused
	};

	class TTaskbar final : public TComponent
	{
	public:
		using TIdentityClass = TTaskbar;
		DCL_API explicit TTaskbar(TConstructionKey Key);
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

		DCL_API TTaskbarProgressState GetProgressState() const;
		DCL_API void SetProgressState(TTaskbarProgressState);
		DCL_API std::int64_t GetProgressMaxValue() const;
		DCL_API void SetProgressMaxValue(std::int64_t);
		DCL_API std::int64_t GetProgressValue() const;
		DCL_API void SetProgressValue(std::int64_t);
		DCL_API TImageCollection GetOverlayIcon() const;
		DCL_API void SetOverlayIcon(const TImageCollection&);
		DCL_API std::wstring_view GetOverlayHint() const;
		DCL_API void SetOverlayHint(std::wstring_view);

		__declspec(property(get = GetProgressState, put = SetProgressState)) TTaskbarProgressState ProgressState;
		__declspec(property(get = GetProgressMaxValue, put = SetProgressMaxValue)) std::int64_t ProgressMaxValue;
		__declspec(property(get = GetProgressValue, put = SetProgressValue)) std::int64_t ProgressValue;
		__declspec(property(get = GetOverlayIcon, put = SetOverlayIcon)) TImageCollection OverlayIcon;
		__declspec(property(get = GetOverlayHint, put = SetOverlayHint)) std::wstring_view OverlayHint;

	protected:
		DCL_API ~TTaskbar() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;

	private:
		friend struct TCompiledFormWrites;
		void SetProgressRange(std::int64_t Maximum, std::int64_t Value);
		struct TWrite;
		std::unique_ptr<Detail::TTaskbarState> State_;
	};
} // namespace Dcl
