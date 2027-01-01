#pragma once
#include <dcl/windows_date_time_picker.hpp>
#include <commctrl.h>

namespace Dcl::Detail
{
	struct TDatePickerAccess
	{
		struct TWrite;
		static DWORD Style(const TDateTimePicker&);
		static void Project(TDateTimePicker&);
		static void RefreshLocale(TDateTimePicker&);
		static void Released(TDateTimePicker&);
		static bool Notify(TDateTimePicker&, const NMHDR&);
		static void UserChange(TDateTimePicker&, TCivilDateTime, bool, bool ProjectNative);
		static TCivilDateTime Effective(const TDateTimePicker&);
		static TPropertyValue Read(const TDateTimePicker&, std::size_t);
		static void Set(TDateTimePicker&, std::size_t, const TPropertyValue&, bool Reset = false);
		static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static void Apply(TComponent&, std::span<const TPropertyValue>);
	};
} // namespace Dcl::Detail
