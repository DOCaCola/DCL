#pragma once
#include <dcl/windows_custom.hpp>
#include <dcl_example/meter_api.hpp>
#include <dcl/events.hpp>

namespace DclExample
{
	DCL_EXAMPLE_METER_API Dcl::TComponentPtr<Dcl::TComponent> CreateMeter(const Dcl::TConstructionContext& Context);

	class TMeter : public Dcl::TCustomControl
	{
	public:
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;
		using Dcl::TWinControl::GetOnKeyDown;
		using Dcl::TWinControl::GetOnKeyPress;
		using Dcl::TWinControl::GetOnKeyUp;

		using Dcl::TControl::GetOnClick;
		using Dcl::TControl::GetOnDblClick;
		using Dcl::TControl::GetOnMouseDown;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using Dcl::TControl::GetOnMouseMove;
		using Dcl::TControl::GetOnMouseUp;
		using Dcl::TControl::GetBackgroundColor;
		using Dcl::TControl::SetBackgroundColor;
		using Dcl::TControl::GetTextColor;
		using Dcl::TControl::SetTextColor;
		using Dcl::TControl::BackgroundColor;
		using Dcl::TControl::TextColor;
		DCL_EXAMPLE_METER_API explicit TMeter(Dcl::TConstructionKey);
		DCL_EXAMPLE_METER_API ~TMeter() noexcept override;
		DCL_EXAMPLE_METER_API std::int64_t GetLevel() const;
		DCL_EXAMPLE_METER_API void SetLevel(std::int64_t);
		DCL_EXAMPLE_METER_API bool GetEmphasized() const;
		DCL_EXAMPLE_METER_API void SetEmphasized(bool);
		DCL_EXAMPLE_METER_API Dcl::TEvent<>& GetOnLevelChange() noexcept;
		using TIdentityClass = TMeter;
		DCL_EXAMPLE_METER_API static const Dcl::TClassIdentity& StaticIdentity();
		DCL_EXAMPLE_METER_API static const Dcl::TClassDescriptor& StaticClass();
		DCL_EXAMPLE_METER_API const Dcl::TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_EXAMPLE_METER_API std::optional<Dcl::TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_EXAMPLE_METER_API void Paint(HDC, const RECT&) override;
		DCL_EXAMPLE_METER_API bool Input(const Dcl::TCustomInput&) override;
		DCL_EXAMPLE_METER_API void PresentationChanged(const Dcl::TPresentationChange&) override;
		DCL_EXAMPLE_METER_API std::unique_ptr<Dcl::TAccessiblePeer> CreateAccessibilityPeer() override;

	private:
		static constexpr std::optional<Dcl::TContentColorDefaults> ColorDefaults_ =
			Dcl::TContentColorDefaults{ Dcl::TSystemColor::ControlFace, Dcl::TSystemColor::ControlText };
		struct TPreparedWrite;
		class TPeer;
		void Increment();
		void CompleteLevel(std::int64_t);
		static std::unique_ptr<Dcl::TPreparedPropertyWrite> PrepareLevel(
			Dcl::TComponent&, std::span<const Dcl::TPropertyValue>, std::span<const Dcl::TPropertyValue>);
		static std::unique_ptr<Dcl::TPreparedPropertyWrite> PrepareEmphasized(
			Dcl::TComponent&, std::span<const Dcl::TPropertyValue>, std::span<const Dcl::TPropertyValue>);
		std::int64_t Level_ = 40;
		bool Emphasized_ = false;
		Dcl::TEvent<> OnLevelChange_;
	};
}
