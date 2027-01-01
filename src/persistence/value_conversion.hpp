#pragma once
#include <dcl/api.hpp>
#include <dcl/persistence.hpp>

namespace Dcl::Detail
{
	// Shared private bridge; document references remain empty until live fixups.
	DCL_API TPropertyValue ConvertFormValue(const TFormValue& Value, const TPropertyDescriptor& Property);
	DCL_API TFormValue ConvertPropertyValue(const TPropertyValue& Value);

	template<class Lookup>
	TPropertyValue ResolveFormValue(const TFormValue& Value, const TPropertyDescriptor& Property, Lookup&& Find)
	{
		auto Converted = ConvertFormValue(Value, Property);
		if (const auto* Panels = std::get_if<TFormStatusBarPanelCollection>(&Value))
		{
			const auto Rows = std::get<TStatusBarPanelCollection>(Converted).GetValues();
			std::vector<TStatusBarPanel> Bound(Rows.begin(), Rows.end());
			for (std::size_t I = 0; I < Bound.size(); ++I)
				if (const auto& Id = Panels->GetPanel(I).Control)
					Bound[I].Control = Find(*Id);
			return TStatusBarPanelCollection(Bound);
		}
		return Converted;
	}

	template<class Lookup>
	TFormValue CaptureFormValue(const TPropertyValue& Value, Lookup&& Find)
	{
		auto Converted = ConvertPropertyValue(Value);
		if (const auto* Panels = std::get_if<TStatusBarPanelCollection>(&Value))
		{
			const auto Rows = std::get<TFormStatusBarPanelCollection>(Converted).GetValues();
			std::vector<TFormStatusBarPanel> Bound(Rows.begin(), Rows.end());
			for (std::size_t I = 0; I < Bound.size(); ++I)
				if (const auto& Control = Panels->GetPanel(I).Control; Control.GetIdentity())
					Bound[I].Control = Find(Control);
			return TFormStatusBarPanelCollection(Bound);
		}
		return Converted;
	}

	DCL_API void ValidateFormLimits(const TFormLimits& Limits);
}
