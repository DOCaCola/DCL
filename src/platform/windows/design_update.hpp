#pragma once
#include <dcl/windows_design.hpp>

namespace Dcl::Detail
{
	struct TDesignUpdateStorage;
	struct TDesignNativeOrigin;
	DCL_API std::shared_ptr<const TDesignNativeOrigin> CaptureDesignNativeOrigin(TDesignSurface&);
	DCL_API bool DesignNativeOriginCurrent(const std::shared_ptr<const TDesignNativeOrigin>&, TDesignSurface&);

	class TDesignViewUpdate
	{
	public:
		DCL_API TDesignViewUpdate(TDesignSurface&, TForm&);
		DCL_API ~TDesignViewUpdate() noexcept;
		TDesignViewUpdate(const TDesignViewUpdate&) = delete;
		TDesignViewUpdate& operator=(const TDesignViewUpdate&) = delete;
		DCL_API bool IsCurrent() const;
		DCL_API void Realize();
		DCL_API void Publish();
		DCL_API std::size_t GetRecreationCount() const;

	private:
		std::shared_ptr<TDesignUpdateStorage> Storage_;
	};
}
