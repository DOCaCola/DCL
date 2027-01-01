#pragma once
#include <dcl/events.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TNativeSession;
		struct TTimerService;
	}

	class TTimer final : public TComponent
	{
	public:
		DCL_API explicit TTimer(TConstructionKey Key);
		using TIdentityClass = TTimer;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API std::uint32_t GetInterval() const;
		DCL_API void SetInterval(std::uint32_t Value);
		DCL_API bool GetEnabled() const;
		DCL_API void SetEnabled(bool Value);
		DCL_API TEvent<>& GetOnTimer() noexcept;
		__declspec(property(get = GetInterval, put = SetInterval)) std::uint32_t Interval;
		__declspec(property(get = GetEnabled, put = SetEnabled)) bool Enabled;

	protected:
		DCL_API ~TTimer() noexcept override;

	private:
		friend struct Detail::TTimerService;
		struct TWrite;
		static void BindingChanging(TComponent&, TComponent*);
		void Configure(std::uint32_t, bool, TComponent*, bool);
		DCL_API void PrepareDisposal() noexcept override;
		TEvent<> OnTimer_;
		std::shared_ptr<Detail::TNativeSession> Session_;
		std::uintptr_t Registration_ = 0;
		std::uint32_t Interval_ = 1000;
		bool Enabled_ = true;
	};
}
