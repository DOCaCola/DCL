#pragma once
#include <dcl/forms.hpp>
#include <dcl/windows_design.hpp>
#include <functional>

namespace Dcl::Detail
{
	enum class TDesignUpdateReason
	{
		None,
		Unavailable,
		Topology,
		Opaque,
		Document,
		Provider,
		Namespace,
		MissingProvider,
		Stale,
		InPlaceRefused,
		InPlaceCallbackFailure
	};

	class TPreparedDesignFormUpdate
	{
	public:
		DCL_API ~TPreparedDesignFormUpdate();
		DCL_API TPreparedDesignFormUpdate(TPreparedDesignFormUpdate&&) noexcept;
		DCL_API TPreparedDesignFormUpdate& operator=(TPreparedDesignFormUpdate&&) noexcept;
		TPreparedDesignFormUpdate(const TPreparedDesignFormUpdate&) = delete;
		DCL_API TDesignUpdateReason GetReason() const noexcept;
		DCL_API std::string_view GetProvider() const noexcept;
		DCL_API std::size_t GetAppliedGroups() const noexcept;
		DCL_API std::size_t GetDeferredGroups() const noexcept;
		DCL_API std::size_t GetRetryPasses() const noexcept;
		DCL_API bool Apply();
		DCL_API void Publish();
		DCL_API bool IsCurrent() const;
		DCL_API std::size_t GetRecreationCount() const;

	private:
		friend class TFormGraphLoader;
		struct TStorage;
		explicit TPreparedDesignFormUpdate(std::unique_ptr<TStorage>);
		std::unique_ptr<TStorage> Storage_;
	};

	DCL_API TPreparedDesignFormUpdate PrepareDesignFormUpdate(
		TLoadedForm&, const TFormDocument&, std::shared_ptr<const TFormComponentSet>, TDesignSurface&, const std::function<bool()>&);
	DCL_API void PublishDesignFormOrigin(TLoadedForm&, TDesignSurface&);
}
