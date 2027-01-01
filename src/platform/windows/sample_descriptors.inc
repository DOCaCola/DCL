const TClassIdentity& TColorGrid::StaticIdentity()
{
	static const TClassIdentity Identity("TColorGrid", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 100, 100 };
			return Traits;
		}());
	return Identity;
}

const TClassIdentity& TColorGrid::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TColorGrid::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TColorGrid;
		using A = Detail::TModernControlAccess;
		using S = Detail::TSampleAccess;
		const auto& Layout = GetCustomControlLayoutMetadata();
		auto Props = Layout.Properties;
		auto Defaults = Layout.Defaults;
		Defaults.emplace_back("TabStop", true);
		Props.push_back(A::Property<C, &C::GridOrdering_, &C::SetGridOrdering>("GridOrdering", L"Arrange the sixteen colors in rows and columns.",
			Detail::ModernInteger<0, 4>,
			std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Grid16X1", L"16 × 1" }, TPropertyChoice{ std::int64_t{ 1 }, L"Grid8X2", L"8 × 2" },
				TPropertyChoice{ std::int64_t{ 2 }, L"Grid4X4", L"4 × 4" }, TPropertyChoice{ std::int64_t{ 3 }, L"Grid2X8", L"2 × 8" },
				TPropertyChoice{ std::int64_t{ 4 }, L"Grid1X16", L"1 × 16" } }));
		Defaults.emplace_back("GridOrdering", static_cast<std::int64_t>(TGridOrdering::FourByFour));
		Props.push_back(A::Property<C, &C::ForegroundIndex_, &C::SetForegroundIndex>(
			"ForegroundIndex", L"Palette index for the foreground.", Detail::ModernInteger<0, 15>, {}));
		Defaults.emplace_back("ForegroundIndex", std::int64_t{ 0 });
		Props.push_back(A::Property<C, &C::BackgroundIndex_, &C::SetBackgroundIndex>(
			"BackgroundIndex", L"Palette index for the background.", Detail::ModernInteger<0, 15>, {}));
		Defaults.emplace_back("BackgroundIndex", std::int64_t{ 0 });
		Props.push_back(A::Property<C, &C::ForegroundEnabled_, &C::SetForegroundEnabled>(
			"ForegroundEnabled", L"Enable foreground color selection.", nullptr, {}));
		Defaults.emplace_back("ForegroundEnabled", true);
		Props.push_back(A::Property<C, &C::BackgroundEnabled_, &C::SetBackgroundEnabled>(
			"BackgroundEnabled", L"Enable background color selection.", nullptr, {}));
		Defaults.emplace_back("BackgroundEnabled", true);
		Props.push_back(A::Property<C, &C::ClickEnablesColor_, &C::SetClickEnablesColor>(
			"ClickEnablesColor", L"Clicking a disabled color selector enables it.", nullptr, {}));
		Defaults.emplace_back("ClickEnablesColor", false);
		Defaults.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 100, 100 } });
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Props),
			{ MakeEvent<C, &C::GetOnChange>("OnChange", L"The selected value changed.").WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete, std::move(Defaults), {}, TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr,
			std::array<std::string_view, 1>{ "Caption" }, Layout.Capabilities, {});
	}();
	return Type;
}

const TClassIdentity& TSpinButton::StaticIdentity()
{
	static const TClassIdentity Identity("TSpinButton", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 20, 25 };
			return Traits;
		}());
	return Identity;
}

const TClassIdentity& TSpinButton::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TSpinButton::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TSpinButton;
		using A = Detail::TModernControlAccess;
		using S = Detail::TSampleAccess;
		const auto& Layout = GetCustomControlLayoutMetadata();
		auto Props = Layout.Properties;
		auto Defaults = Layout.Defaults;
		Props.push_back(A::Property<C, &C::UpGlyph_, &C::SetUpGlyph>("UpGlyph", L"Image for the upper spin button.", S::CheckPicture, {}));
		Defaults.emplace_back("UpGlyph", TImageCollection{});
		Props.push_back(A::Property<C, &C::DownGlyph_, &C::SetDownGlyph>("DownGlyph", L"Image for the lower spin button.", S::CheckPicture, {}));
		Defaults.emplace_back("DownGlyph", TImageCollection{});
		Props.emplace_back(
			"FocusControl", TValueKind::ComponentReference,
			[](const TComponent& O) -> TPropertyValue
			{
				return TComponentRef<TComponent>(Detail::DescriptorReceiver<C>(O).GetFocusControl());
			},
			[](TComponent& O, const TPropertyValue& V)
			{
				S::TFocusWrite W(Detail::DescriptorReceiver<C>(O), V);
				W.Publish();
			},
			&TWinControl::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
			[](TComponent& O)
			{
				(void)Detail::DescriptorReceiver<C>(O);
			},
			L"Keyboard focus target when a spin button is pressed.", std::span<const TPropertyChoice>{}, TReferenceLoadPhase::References, nullptr,
			S::PrepareFocus, std::shared_ptr<const TPropertyPresentation>{}, TReferenceDeletion::Clear);
		Defaults.emplace_back("FocusControl", TComponentRef<TComponent>{});
		Defaults.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 20, 25 } });
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Props),
			{ MakeEvent<C, &C::GetOnUpClick>("OnUpClick", L"The upper button was pressed.").WithCategory(TPropertyCategory::Action),
				MakeEvent<C, &C::GetOnDownClick>("OnDownClick", L"The lower button was pressed.").WithCategory(TPropertyCategory::Action) },
			TClassConstruction::Concrete, std::move(Defaults), {}, TVisualCapabilities{ true, false, false }, nullptr, nullptr, nullptr,
			std::array<std::string_view, 1>{ "Caption" }, Layout.Capabilities, {});
	}();
	return Type;
}

const TClassIdentity& TCalendar::StaticIdentity()
{
	static const TClassIdentity Identity("TCalendar", &TDrawGrid::StaticIdentity(),
		[]
		{
			auto Traits = TDrawGrid::StaticIdentity().GetTraits();
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 224, 168 };
			return Traits;
		}());
	return Identity;
}

const TClassIdentity& TCalendar::GetClassIdentity() const
{
	return StaticIdentity();
}

int TCompiledFormReads::CalendarYear(const TCalendar& C)
{
	return Detail::TSampleAccess::StoredDate(C).GetYear();
}

int TCompiledFormReads::CalendarMonth(const TCalendar& C)
{
	return Detail::TSampleAccess::StoredDate(C).GetMonth();
}

int TCompiledFormReads::CalendarDay(const TCalendar& C)
{
	return Detail::TSampleAccess::StoredDate(C).GetDay();
}

const TClassDescriptor& TCalendar::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TCalendar;
		using A = Detail::TModernControlAccess;
		using S = Detail::TSampleAccess;
		std::vector<TPropertyDescriptor> Props;
		std::vector<TPropertyAssignment> Defaults;
		Props.push_back(A::WeekStartProperty<C, &C::StartOfWeek_, &C::SetStartOfWeek>("StartOfWeek"));
		Defaults.emplace_back("StartOfWeek", static_cast<std::int64_t>(TCalendarWeekStart::Sunday));
		Props.push_back(A::Property<C, &C::ReadOnly_, &C::SetReadOnly>("ReadOnly", L"Prevent selection of another date.", nullptr, {}));
		Defaults.emplace_back("ReadOnly", false);
		Defaults.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 224, 168 } });
		Props.push_back(S::DatePart<0>("Year"));
		Defaults.emplace_back("Year", std::int64_t{ 2000 });
		Props.push_back(S::DatePart<1>("Month"));
		Defaults.emplace_back("Month", std::int64_t{ 1 });
		Props.push_back(S::DatePart<2>("Day"));
		Defaults.emplace_back("Day", std::int64_t{ 1 });
		Props.push_back(
			A::Property<C, &C::Current_, &C::SetUseCurrentDate>("UseCurrentDate", L"Use the local date when the control is created.", nullptr, {}));
		Defaults.emplace_back("UseCurrentDate", true);
		return TClassDescriptor(StaticIdentity(), &TDrawGrid::StaticClass(), std::move(Props),
			{ MakeEvent<C, &C::GetOnChange>("OnChange", L"The selected value changed.").WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete, std::move(Defaults),
			{ Detail::PreparedControlGroup<S::TDateWrite, C>(
				"CalendarDate", std::array<std::string_view, 4>{ "Year", "Month", "Day", "UseCurrentDate" }, S::DateCheck, S::DatePatch) },
			{}, nullptr, nullptr, nullptr,
			std::array<std::string_view, 9>{
				"ColCount", "RowCount", "FixedCols", "FixedRows", "DefaultColWidth", "DefaultRowHeight", "ColWidths", "RowHeights", "Options" },
			{}, std::array{ TPropertyGroupReplacement{ "GridData", std::nullopt } });
	}();
	return Type;
}

const TClassIdentity& TDirectoryOutline::StaticIdentity()
{
	static const TClassIdentity Identity("TDirectoryOutline", &TOutline::StaticIdentity());
	return Identity;
}

const TClassIdentity& TDirectoryOutline::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TDirectoryOutline::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		using C = TDirectoryOutline;
		using A = Detail::TModernControlAccess;
		using S = Detail::TSampleAccess;
		std::vector<TPropertyDescriptor> Props;
		std::vector<TPropertyAssignment> Defaults;
		Props.push_back(
			A::Property<C, &C::TextCase_, &C::SetTextCase>("TextCase", L"Letter case used for directory captions.", Detail::ModernInteger<0, 2>,
				std::array{ TPropertyChoice{ std::int64_t{ 0 }, L"Lowercase" }, TPropertyChoice{ std::int64_t{ 1 }, L"Uppercase" },
					TPropertyChoice{ std::int64_t{ 2 }, L"AsIs", L"As is" } }));
		Defaults.emplace_back("TextCase", static_cast<std::int64_t>(TDirectoryTextCase::Lower));
		return TClassDescriptor(StaticIdentity(), &TOutline::StaticClass(), std::move(Props),
			{ MakeEvent<C, &C::GetOnChange>("OnChange", L"The selected value changed.").WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete, std::move(Defaults), {}, {}, nullptr, nullptr, nullptr, std::array<std::string_view, 1>{ "Lines" }, {}, {});
	}();
	return Type;
}

void TCompiledFormWrites::CalendarDate(TCalendar& Control, std::int64_t Year, std::int64_t Month, std::int64_t Day, bool UseCurrentDate)
{
	using namespace Detail;
	const std::array<TPropertyValue, 4> Values{ Year, Month, Day, UseCurrentDate };
	TSampleAccess::TDateWrite Write(Control, Values);
	Write.Publish();
	Write.Complete();
}
