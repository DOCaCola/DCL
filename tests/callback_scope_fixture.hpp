#pragma once
#include <dcl/windows_custom.hpp>
#include "../src/platform/windows/callback_failure.hpp"

namespace CallbackScopeFixture
{
	enum class TPaint
	{
		None,
		Callback,
		Projection,
		Handoff
	};
	enum class TOrigin
	{
		Runtime,
		Package
	};

	class TFailure final : public std::runtime_error
	{
	public:
		TFailure(std::uint64_t ValueSequence, const Dcl::TCustomControl& ValueControl, TOrigin ValueOrigin, TPaint ValueMode)
			: std::runtime_error(ValueMode == TPaint::Projection ? "scope projection failure" : "scope paint failure")
			, Sequence(ValueSequence)
			, Control(&ValueControl)
			, Origin(ValueOrigin)
			, Mode(ValueMode)
		{
		}

		const std::uint64_t Sequence;
		const Dcl::TCustomControl* const Control;
		const TOrigin Origin;
		const TPaint Mode;
	};

	inline void Paint(Dcl::TCustomControl& Control, TPaint Mode, std::uint64_t Sequence, TOrigin Origin)
	{
		using namespace Dcl;
		if (Mode == TPaint::None)
			return;
		if (Mode == TPaint::Projection)
			Detail::ProjectionSource(TDeferredFailureSource::Layout,
				[&]
				{
					throw TFailure(Sequence, Control, Origin, Mode);
				});
		if (Mode == TPaint::Handoff)
		{
			auto Dialog = MakeComponent<TForm>(TConstructionContext(Control.GetContext()));
			Dialog->Visible = false;
			if (Dialog->ShowModal(*dynamic_cast<TForm*>(Control.GetParent()), SW_HIDE) != TModalResult::Accepted)
				throw std::logic_error("Scope fixture dialog was not accepted.");
		}
		throw TFailure(Sequence, Control, Origin, Mode);
	}

	DCL_API Dcl::TComponentPtr<Dcl::TCustomControl> RuntimeControl(const Dcl::TConstructionContext&, TPaint, std::uint64_t);
}
