namespace Detail
{
	namespace
	{
		void ThemePopupCalendar(HWND Calendar)
		{
			ApplyWindowColorMode(Calendar);
			// Switching to the calendar palette changes the minimum size after the picker has sized its popup.
			const auto Host = GetParent(Calendar);
			const auto Dpi = GetDpiForWindow(Calendar);
			RECT Ideal{}, Popup{};
			if (!MonthCal_GetMinReqRect(Calendar, &Ideal) || !GetWindowRect(Host, &Popup))
				return;
			const auto Border = MonthCal_GetCalendarBorder(Calendar) + MulDiv(8, Dpi, 96);
			AdjustWindowRectExForDpi(
				&Ideal, static_cast<DWORD>(GetWindowLongPtrW(Host, GWL_STYLE)), FALSE, static_cast<DWORD>(GetWindowLongPtrW(Host, GWL_EXSTYLE)), Dpi);
			const auto Width = std::max(Popup.right - Popup.left, Ideal.right - Ideal.left + Border);
			const auto Height = std::max(Popup.bottom - Popup.top, Ideal.bottom - Ideal.top + Border);
			SetWindowPos(Host, nullptr, 0, 0, Width, Height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
		}

		TCivilDate PickerEditedDay(TCivilDate Previous, const SYSTEMTIME& Native, const TPickerFieldsShown& Fields, bool Calendar)
		{
			if (Calendar || (Fields.Day && Fields.Month && Fields.Year))
				return CivilNativeDay(Native);
			if (!Fields.Day && !Fields.Month && !Fields.Year)
				return Previous;
			const auto Reported = CivilNativeDay(Native);
			const auto AsDay = [](TCivilDate Value)
			{
				return std::chrono::sys_days{ std::chrono::year{ Value.GetYear() } / Value.GetMonth() / Value.GetDay() };
			};
			const auto Delta = (AsDay(Reported) - AsDay(Previous)).count();
			if (Fields.Day && (Delta == -1 || Delta == 1))
				return Reported;
			const int Month = Fields.Month ? Reported.GetMonth() : Previous.GetMonth();
			const bool YearRollover = Fields.Month &&
				((Previous.GetMonth() == 12 && Month == 1 && Reported.GetYear() == Previous.GetYear() + 1) ||
					(Previous.GetMonth() == 1 && Month == 12 && Reported.GetYear() == Previous.GetYear() - 1));
			const int Year = Fields.Year || YearRollover ? Reported.GetYear() : Previous.GetYear();
			const auto Last = (std::chrono::year{ Year } / Month / std::chrono::last).day();
			return { Year, Month, std::min(Fields.Day ? Reported.GetDay() : Previous.GetDay(), static_cast<int>(static_cast<unsigned>(Last))) };
		}
	} // namespace

	DWORD TDatePickerAccess::Style(const TDateTimePicker& C)
	{
		const auto& O = C.Picker_->Options;
		DWORD Result =
			O.Kind == TDateTimeKind::Time ? DTS_TIMEFORMAT : (O.DateFormat == TDateFormat::Short ? DTS_SHORTDATEFORMAT : DTS_LONGDATEFORMAT);
		if (O.Mode == TDateMode::UpDown)
			Result |= DTS_UPDOWN;
		if (O.Show)
			Result |= DTS_SHOWNONE;
		if (O.Parse)
			Result |= DTS_APPCANPARSE;
		return Result;
	}

	void TDatePickerAccess::Project(TDateTimePicker& C)
	{
		const auto W = C.GetHandle();
		if (!W)
			return;
		const TComponentRef<TDateTimePicker> Self(C);
		const auto Widget = C.Widget_;
		const auto Generation = Widget->Generation;
		const auto Native = C.NativeGeneration_;
		const auto Send = [&](UINT Message, WPARAM WP, LPARAM LP)
		{
			const auto Result = CallbackSendMessage(W, Message, WP, LP);
			TWidgetAccess::Require(Widget, Generation, W);
			if (!Self || C.NativeGeneration_ != Native)
				throw std::logic_error("Date picker projection was superseded.");
			return Result;
		};
		TWidgetSuppression Quiet(Widget);
		const auto O = C.Picker_->Options;
		const auto V = Effective(C);
		SYSTEMTIME Bounds[]{ CivilSystemTime({ O.Min }), CivilSystemTime({ O.Max, 23, 59, 59, 999 }) };
		if (!Send(DTM_SETRANGE, GDTR_MIN | GDTR_MAX, reinterpret_cast<LPARAM>(Bounds)))
			throw std::runtime_error("Date picker rejected its bounds.");
		if (!Send(DTM_SETFORMATW, 0, O.Format.empty() ? 0 : reinterpret_cast<LPARAM>(O.Format.c_str())))
			throw std::runtime_error("Date picker rejected its format.");
		auto Value = CivilSystemTime(V);
		if (!Send(DTM_SETSYSTEMTIME, GDT_VALID, reinterpret_cast<LPARAM>(&Value)))
			throw std::runtime_error("Date picker rejected its value.");
		const bool Present = !O.Show || C.Picker_->Checked;
		if (!Present && !Send(DTM_SETSYSTEMTIME, GDT_NONE, 0))
			throw std::runtime_error("Date picker rejected its unchecked state.");
		SYSTEMTIME Limits[2]{}, Read{};
		if (Send(DTM_GETRANGE, 0, reinterpret_cast<LPARAM>(Limits)) != (GDTR_MIN | GDTR_MAX) || CivilNativeDay(Limits[0]) != O.Min ||
			CivilNativeDay(Limits[1]) != O.Max)
			throw std::runtime_error("Native date picker bounds differ from authored bounds.");
		if (Send(DTM_GETSYSTEMTIME, 0, reinterpret_cast<LPARAM>(&Read)) != (Present ? GDT_VALID : GDT_NONE) ||
			(Present &&
				(CivilNativeDay(Read) != V.GetDate() || Read.wHour != Value.wHour || Read.wMinute != Value.wMinute || Read.wSecond != Value.wSecond)))
			throw std::runtime_error("Native date picker selection differs from its current value.");
	}

	void TDatePickerAccess::RefreshLocale(TDateTimePicker& C)
	{
		const auto State = C.Widget_;
		const auto Revision = State->Generation;
		const auto Window = C.GetHandle();
		TWidgetSuppression Quiet(State);
		if (!CallbackSendMessage(Window, DTM_SETFORMATW, 0, 0))
			throw std::runtime_error("Could not refresh the locale date format.");
		TWidgetAccess::Require(State, Revision, Window);
	}

	void TDatePickerAccess::Released(TDateTimePicker& C)
	{
		C.Picker_->Dropped = false;
	}

	void TDatePickerAccess::UserChange(TDateTimePicker& C, TCivilDateTime Value, bool Checked, bool ProjectNative)
	{
		if (!RangeEligible(C))
			throw std::logic_error("Date picker cannot accept input.");
		auto& State = *C.Picker_;
		const auto& O = State.Options;
		if (Value.GetDate() < O.Min || Value.GetDate() > O.Max)
			throw std::invalid_argument("Input date is outside the picker range.");
		if (Effective(C) == Value && State.Checked == Checked)
			return;
		const TComponentRef<TDateTimePicker> Self(C);
		const auto Widget = C.Widget_;
		const auto Window = C.Handle_;
		TWidgetAccess::Advance(*Widget);
		const auto Generation = Widget->Generation;
		if (State.Current != Value)
			State.FollowingSeed = false;
		State.Current = Value;
		State.Checked = Checked;
		TAccessiblePublicationBatch Batch(C.GetContext());
		if (ProjectNative)
		{
			try
			{
				Project(C);
			}
			catch (...)
			{
				TWidgetAccess::RemoveInconsistent(Widget, Generation);
				throw;
			}
		}
		if (!Self || Widget->Generation != Generation || C.Handle_ != Window)
			return;
		RangeChanged(C);
		if (Self && Widget->Generation == Generation && C.Handle_ == Window)
			ApplicationCallback(
				[&]
				{
					C.GetOnChange().Invoke();
				});
	}

	bool TDatePickerAccess::Notify(TDateTimePicker& Control, const NMHDR& H)
	{
		if (H.code != DTN_DATETIMECHANGE && H.code != DTN_DROPDOWN && H.code != DTN_CLOSEUP && H.code != DTN_USERSTRINGW)
			return false;
		auto* C = &Control;
		if (H.code == DTN_USERSTRINGW)
		{
			auto& Input = reinterpret_cast<NMDATETIMESTRINGW&>(const_cast<NMHDR&>(H));
			Input.dwFlags = static_cast<DWORD>(GDT_ERROR);
			if (!C->GetParseInput() || C->Widget_->Suppression || !RangeEligible(*C))
				return true;
			const TComponentRef<TDateTimePicker> Self(*C);
			const auto Generation = C->Widget_->Generation;
			TDateUserInput Args{ Input.pszUserString, Effective(*C), false };
			DATE Parsed{};
			SYSTEMTIME Time{};
			if (SUCCEEDED(VarDateFromStr(Input.pszUserString, LOCALE_USER_DEFAULT, 0, &Parsed)) && VariantTimeToSystemTime(Parsed, &Time) &&
				Time.wYear >= 1753 && Time.wYear <= 9998)
			{
				Args.Value = TCivilDateTime{ CivilNativeDay(Time), Time.wHour, Time.wMinute, Time.wSecond, Time.wMilliseconds };
				Args.Accept = true;
			}
			ApplicationCallback(
				[&]
				{
					C->GetOnUserInput().Invoke(Args);
				});
			if (Self && C->Handle_ == H.hwndFrom && C->Widget_->Generation == Generation && Args.Accept && Args.Value.GetDate() >= C->GetMinDate() &&
				Args.Value.GetDate() <= C->GetMaxDate())
			{
				Input.st = CivilSystemTime(Args.Value);
				Input.dwFlags = GDT_VALID;
			}
			return true;
		}
		if (C->Widget_->Suppression || !RangeEligible(*C))
			return true;
		auto& State = *C->Picker_;
		const auto& O = State.Options;
		if (H.code != DTN_DATETIMECHANGE)
		{
			if (O.Kind != TDateTimeKind::Date || O.Mode != TDateMode::ComboBox)
				return true;
			const bool Open = H.code == DTN_DROPDOWN;
			if (Open && DarkModeEnabled())
			{
				if (const auto Calendar = DateTime_GetMonthCal(H.hwndFrom))
					ThemePopupCalendar(Calendar);
			}
			if (Open == State.Dropped)
				return true;
			const TComponentRef<TDateTimePicker> Self(*C);
			State.Dropped = Open;
			RangeChanged(*C);
			if (Self && C->Handle_ == H.hwndFrom && State.Dropped == Open)
				ApplicationCallback(
					[&]
					{
						(Open ? C->GetOnDropDown() : C->GetOnCloseUp()).Invoke();
					});
			return true;
		}
		const auto& N = reinterpret_cast<const NMDATETIMECHANGE&>(H);
		const auto Old = Effective(*C);
		if (N.dwFlags == GDT_NONE)
		{
			if (O.Show)
				UserChange(*C, Old, false, false);
			return true;
		}
		if (N.dwFlags != GDT_VALID)
			return true;
		const bool Date = O.Kind == TDateTimeKind::Date;
		const auto F = O.Format.empty() ? TPickerFieldsShown{ Date, Date, Date, !Date, !Date, !Date, false } : PickerFormatFields(O.Format);
		const int Hour = F.Hour ? N.st.wHour : F.Meridiem ? (Old.GetHour() % 12) + (N.st.wHour >= 12 ? 12 : 0) : Old.GetHour();
		const TCivilDateTime V(PickerEditedDay(Old.GetDate(), N.st, F, State.Dropped), Hour, F.Minute ? N.st.wMinute : Old.GetMinute(),
			F.Second ? N.st.wSecond : Old.GetSecond(), Old.GetMillisecond());
		UserChange(*C, V, O.Show ? true : State.Checked, false);
		return true;
	}
} // namespace Detail

bool TDateTimePicker::FilterDesignInput(const Detail::TDesignInputQuery& Query) const
{
	return Query.Blocks(*this);
}

bool TDateTimePicker::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY && Detail::TDatePickerAccess::Notify(*this, *reinterpret_cast<const NMHDR*>(LParam)))
	{
		Result = 0;
		return true;
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}

bool TDateTimePicker::NativeMessage(UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
{
	return Detail::DarkDatePickerMessage(GetHandle(), Message, W, L, Result) || TWinControl::NativeMessage(Message, W, L, Result);
}
