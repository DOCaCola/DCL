const TClassDescriptor& TCustomCalendarControl::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCustomCalendarControl;
		using A = Detail::TModernControlAccess;
		const auto& Layout = GetCustomControlLayoutMetadata();
		auto Colors = MakeContentColorMetadata(TContentColorDefaults{ TSystemColor::Window, TSystemColor::WindowText });
		std::vector<TPropertyDescriptor> Properties{ A::Property<C, &C::HighlightColor_, &C::SetHighlightColor>(
														 "HighlightColor", L"Color of the hot item.", nullptr, {}),
			A::Property<C, &C::SelectionColor_, &C::SetSelectionColor>("SelectionColor", L"Fill of the selected item.", nullptr, {}),
			A::Property<C, &C::SelectionFontColor_, &C::SetSelectionFontColor>("SelectionFontColor", L"Text of the selected item.", nullptr, {}) };
		for (const auto& Property : Layout.Properties)
			Properties.push_back(Property);
		for (const auto& Property : Colors.Properties)
			Properties.push_back(Property);
		std::vector<TPropertyAssignment> Defaults{ { "TabStop", true }, { "HighlightColor", TColorValue{ TSystemColor::ControlFace } },
			{ "SelectionColor", TColorValue{ TSystemColor::Highlight } }, { "SelectionFontColor", TColorValue{ TSystemColor::HighlightText } } };
		Defaults.insert(Defaults.end(), Layout.Defaults.begin(), Layout.Defaults.end());
		Defaults.insert(Defaults.end(), Colors.Defaults.begin(), Colors.Defaults.end());
		const std::array Events{
			MakeEvent<C, &C::GetOnChange>("OnChange", L"After the selection changes.").WithCategory(TPropertyCategory::Behavior)
		};
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Properties),
			Detail::ControlInputEvents<C, Detail::InputClick>(Events), TClassConstruction::Abstract, std::move(Defaults), std::move(Colors.Groups),
			TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr, std::array<std::string_view, 1>{ "Caption" }, Layout.Capabilities);
	}();
	return Type;
}

const TClassDescriptor& TCalendarView::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCalendarView;
		using A = Detail::TModernControlAccess;
		using P = Detail::TCalendarPickerAccess;
		return TClassDescriptor(StaticIdentity(), &TCustomCalendarControl::StaticClass(),
			{ A::Property<C, &C::TodayColor_, &C::SetTodayColor>("TodayColor", L"Color of the current day.", nullptr, {}),
				A::Property<C, &C::DisplayMode_, &C::SetDisplayMode>("DisplayMode", L"Days, months, or years shown in the grid.",
					Detail::ModernInteger<0, 2>,
					std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Month" }, TPropertyChoice{ std::int64_t{ 1 }, L"Year" },
						TPropertyChoice{ std::int64_t{ 2 }, L"Decade" } }),
				A::Property<C, &C::SelectionMode_, &C::SetSelectionMode>("SelectionMode", L"How many dates can be selected.",
					Detail::ModernInteger<0, 2>,
					std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"None" }, TPropertyChoice{ std::int64_t{ 1 }, L"Single" },
						TPropertyChoice{ std::int64_t{ 2 }, L"Multiple" } }),
				A::Property<C, &C::HighlightToday_, &C::SetHighlightToday>("HighlightToday", L"Mark the current day.", nullptr, {}),
				P::FirstDayProperty<C>(), P::ValueProperty<C, false>(), P::YearProperty<C, true>(), P::YearProperty<C, false>() },
			{ P::ViewEvent<C>() }, TClassConstruction::Concrete,
			{ { "FirstDayOfWeek", static_cast<std::int64_t>(TCalendarWeekStart::Sunday) }, { "TodayColor", TColorValue{ TRgbColor{ 0, 120, 215 } } },
				{ "DisplayMode", std::int64_t{ 0 } }, { "SelectionMode", std::int64_t{ 1 } }, { "HighlightToday", true },
				{ "Date", TCivilPropertyValue{ TCivilAutomatic{} } }, { "MinYear", std::int64_t{ 1753 } }, { "MaxYear", std::int64_t{ 9998 } },
				{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 280, 260 } } } },
			{ P::RangeGroup<C, false>() });
	}();
	return Type;
}

const TClassDescriptor& TCustomPicker::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCustomPicker;
		using A = Detail::TModernControlAccess;
		return TClassDescriptor(StaticIdentity(), &TCustomCalendarControl::StaticClass(),
			{ A::Property<C, &C::DropDownCount_, &C::SetDropDownCount>(
				  "DropDownCount", L"Requested number of visible rows in the next popup.", Detail::ModernInteger<1, 4096>, {}),
				A::Property<C, &C::ShowOkCancel_, &C::SetShowOkCancel>(
					"ShowOkCancel", L"Show confirmation buttons. Without them, clicking outside accepts the draft.", nullptr, {}),
				A::Property<C, &C::PopupColor_, &C::SetPopupColor>("PopupColor", L"Popup background.", nullptr, {}) },
			{ MakeEvent<C, &C::GetOnCloseUp>("OnCloseUp", L"After the popup closes.").WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Abstract,
			{ { "DropDownCount", std::int64_t{ 7 } }, { "ShowOkCancel", true }, { "PopupColor", TColorValue{ TSystemColor::Window } },
				{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 150, 32 } } } },
			{});
	}();
	return Type;
}

const TClassDescriptor& TDatePicker::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TDatePicker;
		using P = Detail::TCalendarPickerAccess;
		return TClassDescriptor(StaticIdentity(), &TCustomPicker::StaticClass(),
			{ P::ValueProperty<C, false>(), P::YearProperty<C, true>(), P::YearProperty<C, false>(), P::FormatProperty<C>("DateFormat") }, {},
			TClassConstruction::Concrete,
			{ { "Date", TCivilPropertyValue{ TCivilAutomatic{} } }, { "MinYear", std::int64_t{ 1900 } }, { "MaxYear", std::int64_t{ 3000 } },
				{ "DateFormat", std::wstring{} } },
			{ P::RangeGroup<C, false>() });
	}();
	return Type;
}

const TClassDescriptor& TCalendarPicker::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCalendarPicker;
		using P = Detail::TCalendarPickerAccess;
		return TClassDescriptor(StaticIdentity(), &TDatePicker::StaticClass(), { P::FirstDayProperty<C>() }, { P::ViewEvent<C>() },
			TClassConstruction::Concrete, { { "FirstDayOfWeek", static_cast<std::int64_t>(TCalendarWeekStart::Sunday) } }, {}, {}, nullptr, nullptr,
			nullptr, std::array<std::string_view, 2>{ "DropDownCount", "ShowOkCancel" });
	}();
	return Type;
}

const TClassDescriptor& TTimePicker::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TTimePicker;
		using A = Detail::TModernControlAccess;
		using P = Detail::TCalendarPickerAccess;
		return TClassDescriptor(StaticIdentity(), &TCustomPicker::StaticClass(),
			{ P::ValueProperty<C, true>(),
				A::Property<C, &C::MinuteIncrement_, &C::SetMinuteIncrement>(
					"MinuteIncrement", L"Number of minutes per step in the popup.", Detail::ModernInteger<1, 30>, {}),
				P::FormatProperty<C>("TimeFormat") },
			{}, TClassConstruction::Concrete,
			{ { "Time", TCivilPropertyValue{ TCivilAutomatic{} } }, { "MinuteIncrement", std::int64_t{ 1 } }, { "TimeFormat", std::wstring{} } },
			{ P::RangeGroup<C, true>() });
	}();
	return Type;
}
