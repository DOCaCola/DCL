#pragma once
#include <dcl/windows_actions.hpp>

namespace Dcl
{
	namespace Detail
	{
		struct TNativeSession;
		struct TApplicationEventSource;
	}

	class TApplicationEvents : public TComponent
	{
	public:
		DCL_API explicit TApplicationEvents(TConstructionKey Key);
		using TIdentityClass = TApplicationEvents;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;
		DCL_API TEvent<std::wstring&, bool&>& GetOnShowHint() noexcept;
		DCL_API TEvent<>& GetOnHint() noexcept;
		DCL_API TEvent<>& GetOnActivate() noexcept;
		DCL_API TEvent<>& GetOnDeactivate() noexcept;
		DCL_API TEvent<>& GetOnTitleChange() noexcept;
		DCL_API TEvent<>& GetOnMinimize() noexcept;
		DCL_API TEvent<>& GetOnRestore() noexcept;
		DCL_API TEvent<UINT, const std::wstring&>& GetOnSettingChange() noexcept;
		DCL_API TEvent<bool&>& GetOnIdle() noexcept;
		DCL_API TEvent<>& GetOnModalBegin() noexcept;
		DCL_API TEvent<>& GetOnModalEnd() noexcept;
		DCL_API TEvent<const MSG&, bool&>& GetOnMessage() noexcept;
		DCL_API TEvent<const TShortcut&, bool&>& GetOnShortCut() noexcept;
		DCL_API TEvent<TAction&, bool&>& GetOnActionUpdate() noexcept;
		DCL_API TEvent<TAction&, bool&>& GetOnActionExecute() noexcept;
		DCL_API TEvent<const std::exception_ptr&>& GetOnException() noexcept;
		DCL_API TEvent<const std::wstring&, bool&>& GetOnHelp() noexcept;
		DCL_API void Activate();
		DCL_API void CancelDispatch();

	protected:
		DCL_API ~TApplicationEvents() noexcept override;

	private:
		friend struct Detail::TApplicationEventSource;
		friend class TApplicationProperties;
		TApplicationEvents(TConstructionKey Key, TOwnerPredicate OwnerCheck);
		DCL_API void PrepareDisposal() noexcept override;
		struct TState;
		std::unique_ptr<TState> State_;
	};
}
