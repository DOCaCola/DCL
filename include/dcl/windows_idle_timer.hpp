#pragma once
#include <dcl/events.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TIdleTimerState;
		struct TIdleTimerService;
	} // namespace Detail
	enum class TIdleTimerAutoEvent
	{
		OnIdle,
		OnIdleEnd,
		OnUserInput
	};

	class TIdleTimer final : public TComponent
	{
	public:
		DCL_API explicit TIdleTimer(TConstructionKey Key);
		using TIdentityClass = TIdleTimer;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API bool GetEnabled() const;
		DCL_API void SetEnabled(bool Value);
		DCL_API std::uint32_t GetInterval() const;
		DCL_API void SetInterval(std::uint32_t Value);
		DCL_API bool GetFireOnIdle() const;
		DCL_API void SetFireOnIdle(bool Value);
		DCL_API bool GetAutoEnabled() const;
		DCL_API void SetAutoEnabled(bool Value);
		DCL_API TIdleTimerAutoEvent GetAutoStartEvent() const;
		DCL_API void SetAutoStartEvent(TIdleTimerAutoEvent Value);
		DCL_API TIdleTimerAutoEvent GetAutoEndEvent() const;
		DCL_API void SetAutoEndEvent(TIdleTimerAutoEvent Value);
		DCL_API TEvent<>& GetOnTimer() noexcept;
		DCL_API TEvent<>& GetOnStartTimer() noexcept;
		DCL_API TEvent<>& GetOnStopTimer() noexcept;
		__declspec(property(get = GetEnabled, put = SetEnabled)) bool Enabled;
		__declspec(property(get = GetInterval, put = SetInterval)) std::uint32_t Interval;
		__declspec(property(get = GetFireOnIdle, put = SetFireOnIdle)) bool FireOnIdle;
		__declspec(property(get = GetAutoEnabled, put = SetAutoEnabled)) bool AutoEnabled;
		__declspec(property(get = GetAutoStartEvent, put = SetAutoStartEvent)) TIdleTimerAutoEvent AutoStartEvent;
		__declspec(property(get = GetAutoEndEvent, put = SetAutoEndEvent)) TIdleTimerAutoEvent AutoEndEvent;

	protected:
		DCL_API ~TIdleTimer() noexcept override;

	private:
		friend struct Detail::TIdleTimerService;
		friend struct Detail::TIdleTimerState;
		struct TWrite;
		DCL_API void PrepareDisposal() noexcept override;
		std::unique_ptr<Detail::TIdleTimerState> State_;
	};
} // namespace Dcl
