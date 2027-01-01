#pragma once
#include <dcl/api.hpp>
#include <dcl/windows.hpp>
#include <memory>
#include <vector>

namespace Dcl::Detail
{
	struct TNativeSession;
	struct TFormEndpoint;
	struct TWidgetState;
	struct TNativeControlOwner;
	struct TWidgetStamp;
	struct TControlMouseStamp;
	struct TNativeOwnerStamp;
	struct TPumpEndpointStamp;
	enum class TWidgetHandleKind
	{
		Control,
		Editor,
		Popup,
		Header,
		Count
	};
	inline constexpr std::size_t WidgetCaptureHandleCount = static_cast<std::size_t>(TWidgetHandleKind::Count);

	struct TPumpFrame
	{
		bool Delivering = false;
		struct TData;
		std::unique_ptr<TData> Data;
		DCL_API explicit TPumpFrame(TNativeSession&);
		DCL_API ~TPumpFrame() noexcept;
		TPumpFrame(const TPumpFrame&) = delete;
		DCL_API void BeginTurn() noexcept;
		DCL_API void EndTurn() noexcept;
		DCL_API const std::vector<std::weak_ptr<TFormEndpoint>>& CaptureForms() noexcept;
		DCL_API void CaptureInput() noexcept;
		DCL_API const std::vector<TControlMouseStamp>& Mouse() const noexcept;
		DCL_API const std::vector<TWidgetStamp>& Widgets() const noexcept;
		DCL_API const std::vector<TNativeOwnerStamp>& Bars() const noexcept;
		DCL_API const std::vector<TPumpEndpointStamp>& Endpoints() const noexcept;
	};

	struct TPumpRegistration
	{
		struct TData;
		std::unique_ptr<TData> Data;
		DCL_API TPumpRegistration(TNativeSession&, const std::shared_ptr<TFormEndpoint>&);
		DCL_API TPumpRegistration(TNativeSession&, const std::shared_ptr<TWidgetState>&);
		DCL_API TPumpRegistration(TNativeSession&, const std::shared_ptr<TNativeControlOwner>&);
		DCL_API TPumpRegistration(TNativeSession&, TWinControl&);
		DCL_API ~TPumpRegistration() noexcept;
		TPumpRegistration(const TPumpRegistration&) = delete;
		DCL_API void Commit() noexcept;
	};

	DCL_API void UnregisterPumpControl(TNativeSession&, TComponentId, const TWidgetState*, const TNativeControlOwner*) noexcept;
}
