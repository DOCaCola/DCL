namespace Detail
{
	struct TPickerPopup;

	class TPickerColumns final : public TCustomControl
	{
	public:
		explicit TPickerColumns(TConstructionKey Key)
			: TCustomControl(Key)
		{
		}

		std::weak_ptr<TPickerPopup> Popup;

	protected:
		void Paint(HDC, const RECT&) override;
		bool Input(const TCustomInput&) override;
	};

	class TPickerCalendar final : public TCalendarView
	{
	public:
		using TCalendarView::TCalendarView;
		std::weak_ptr<TPickerPopup> Popup;

	protected:
		bool Input(const TCustomInput&) override;
	};

	struct TPickerPopup : std::enable_shared_from_this<TPickerPopup>
	{
		TComponentRef<TCustomPicker> Owner;
		TComponentPtr<TForm> Form;
		TComponentRef<TCustomControl> View;
		TCivilDateTime Draft;
		TPickerFormat Format;
		std::vector<int> WheelResidual;
		int WorkHeight = 0;
		int RowCount = 0;
		bool ShowOkCancel = true;
		int Column = 0;
		std::optional<std::pair<int, int>> Hot;
		bool Dragging = false, Moved = false;
		int LastY = 0, PressedRow = 0;

		explicit TPickerPopup(TCustomPicker& C)
			: Owner(C)
			, Draft(C.Effective_)
			, Format(C.UsesTimeFormat(), C.Format_)
			, WheelResidual(Format.Columns.size())
		{
		}

		TCivilDateTime Offset(int Col, int Steps) const
		{
			if (!Steps)
				return Draft;
			const auto& C = *Owner.Get();
			auto Day = Draft.GetDate();
			int H = Draft.GetHour(), M = Draft.GetMinute(), S = Draft.GetSecond();
			const auto Wrap = [](int N, int Count)
			{
				return (N % Count + Count) % Count;
			};
			const auto& Slot = Format.Columns.at(Col);
			switch (Slot.Kind)
			{
				case TPickerColumn::Year:
					Day = Calendar::InMonth(std::clamp(Day.GetYear() + Steps, C.MinYear_, C.MaxYear_), Day.GetMonth(), Day.GetDay());
					break;
				case TPickerColumn::Month:
					Day = Calendar::InMonth(Day.GetYear(), 1 + Wrap(Day.GetMonth() - 1 + Steps, 12), Day.GetDay());
					break;
				case TPickerColumn::Day:
				{
					const auto Last = Calendar::InMonth(Day.GetYear(), Day.GetMonth(), 31).GetDay();
					Day = TCivilDate(Day.GetYear(), Day.GetMonth(), 1 + Wrap(Day.GetDay() - 1 + Steps, Last));
					break;
				}
				case TPickerColumn::Hour:
					H = Wrap(H + Steps, 24);
					break;
				case TPickerColumn::Minute:
				{
					const int Step = C.GetMinuteIncrement();
					M = Wrap(M / Step + Steps, 1 + 59 / Step) * Step;
					break;
				}
				case TPickerColumn::Second:
					S = Wrap(S + Steps, 60);
					break;
				case TPickerColumn::Period:
					H = Wrap(H + 12 * Steps, 24);
					break;
			}
			return TCivilDateTime(Day, H, M, S, Draft.GetMillisecond());
		}

		void Open();
		void Paint(HDC);
		bool ColumnInput(TCustomInput);
	};

	void TPickerColumns::Paint(HDC DC, const RECT&)
	{
		if (auto State = Popup.lock())
			State->Paint(DC);
	}

	bool TPickerColumns::Input(const TCustomInput& Value)
	{
		if (auto State = Popup.lock())
			return State->ColumnInput(Value);
		return false;
	}

	bool TPickerCalendar::Input(const TCustomInput& Value)
	{
		const auto State = Popup.lock();
		if (!State)
			return false;
		const auto Before = GetDisplayMode();
		bool DayHit = false;
		if (Before == TCalendarDisplayMode::Month && Value.Kind == TCustomInputKind::PointerDown)
		{
			const POINT P{ Value.ClientPosition.X, Value.ClientPosition.Y };
			for (int R = 0; R < GetGridRows() && !DayHit; ++R)
				for (int C = 0; C < GetGridColumns(); ++C)
				{
					const auto Box = GetCellBounds(R, C);
					if (PtInRect(&Box, P) && GetCellDate(R, C))
					{
						DayHit = true;
						break;
					}
				}
		}
		const bool Handled = TCalendarView::Input(Value);
		if (Handled && State->Owner && Before == TCalendarDisplayMode::Month &&
			(DayHit || (Value.Kind == TCustomInputKind::KeyDown && (Value.Key == VK_RETURN || Value.Key == VK_SPACE))))
		{
			State->Draft = TCivilDateTime(GetDate());
			State->Owner.Get()->CloseUp(true);
		}
		return Handled;
	}

	void TPickerPopup::Open()
	{
		auto& C = *Owner.Get();
		auto* Target = ParentForm(C);
		if (!Target || !C.HandleAllocated())
			throw std::logic_error("A picker needs a realized form to drop down.");
		Form = MakeComponent<TOwnedPopupForm>(TConstructionContext(C.GetContext()));
		Form->Visible = false;
		Form->SetWindowOwner(TComponentRef<TForm>(*Target));
		RECT Anchor{};
		if (!GetWindowRect(C.GetHandle(), &Anchor))
			NativeError("Read picker bounds");
		const TDpi Dpi = *C.GetWindowDpi();
		MONITORINFO M{ sizeof(M) };
		if (!GetMonitorInfoW(MonitorFromRect(&Anchor, MONITOR_DEFAULTTONEAREST), &M))
			NativeError("Read picker work area");
		WorkHeight = PixelsToLogical(TPixelSize{ 0, M.rcWork.bottom - M.rcWork.top }, Dpi).Height;
		auto Size = C.CreateDropDownView(*this);
		Size.Width = std::max(Size.Width, PixelsToLogical(TPixelSize{ Anchor.right - Anchor.left, 0 }, Dpi).Width);
		Form->SetGeometry(TFormGeometry{ { Anchor.left, Anchor.bottom }, Size });
		View.Get()->SetParent(Form.get());
		View.Get()->SetAlign(TAlign::Client);
		Form->Realize();
		RECT Popup{};
		GetWindowRect(Form->GetHandle(), &Popup);
		const auto W = Popup.right - Popup.left, H = Popup.bottom - Popup.top;

		const auto X = std::clamp(Anchor.left, M.rcWork.left, std::max(M.rcWork.left, M.rcWork.right - W));
		const auto Y = Anchor.bottom + H <= M.rcWork.bottom ? Anchor.bottom : std::max(M.rcWork.top, Anchor.top - H);
		const HWND Window = Form->GetHandle();
		if (!SetWindowPos(Window, nullptr, X, Y, 0, 0, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOSIZE))
			NativeError("Position picker popup");
		if (IsWindowVisible(C.GetHandle()))
		{
			ShowWindow(Window, SW_SHOWNOACTIVATE);
			Detail::CaptureGesture(C.GetHandle());
		}
	}

	struct TPickerRowLayout
	{
		int Count, Height;

		TPickerRowLayout(const TPickerPopup& Popup, int ClientHeight)
			: Count(Popup.RowCount)
			, Height(MulDiv(ClientHeight, Count, Count + int(Popup.ShowOkCancel)))
		{
		}

		// The current value stays centered. An even count leaves half a row at each edge.
		int Edge(int Offset) const
		{
			return MulDiv(Height, Count - 1 + 2 * Offset, 2 * Count);
		}

		int OffsetAt(int Y) const
		{
			for (int Offset = -Count / 2; Offset < Count / 2; ++Offset)
			{
				if (Y < Edge(Offset + 1))
					return Offset;
			}
			return Count / 2;
		}
	};

	void TPickerPopup::Paint(HDC DC)
	{
		const auto& C = *Owner.Get();
		const RECT R = ModernBounds(*View.Get());
		const auto Count = static_cast<int>(Format.Columns.size());
		const TPickerRowLayout Rows(*this, R.bottom);
		const auto Saved = SaveDC(DC);
		SetBkMode(DC, TRANSPARENT);
		const TCalendarPalette Palette(C);
		CalendarFill(DC, R, Palette.Get(C.GetPopupColor(), TSystemColor::Window));
		const auto Body = SaveDC(DC);
		IntersectClipRect(DC, 0, 0, R.right, Rows.Height);
		for (int Col = 0; Col < Count; ++Col)
		{
			for (int Row = -RowCount / 2; Row <= RowCount / 2; ++Row)
			{
				const RECT Box{ MulDiv(R.right, Col, Count), Rows.Edge(Row), MulDiv(R.right, Col + 1, Count), Rows.Edge(Row + 1) };
				if (Row != 0 && Hot == std::pair{ Col, Row })
					CalendarFill(DC, Box, Palette.Get(C.GetHighlightColor(), TSystemColor::ControlFace));
				if (Row == 0)
					CalendarFill(DC, Box, Palette.Get(C.GetSelectionColor(), TSystemColor::Highlight));
				::SetTextColor(DC,
					Row == 0 ? Palette.Get(C.GetSelectionFontColor(), TSystemColor::HighlightText)
							 : Palette.Get(C.GetTextColor(), TSystemColor::WindowText));
				if (Format.Columns[Col].Kind == TPickerColumn::Year)
				{
					const int Year = Draft.GetDate().GetYear() + Row;
					if (Year < C.MinYear_ || Year > C.MaxYear_)
						continue;
				}
				const auto Value = Offset(Col, Row);
				CalendarText(DC, Box, Calendar::Format(Value, C.UsesTimeFormat(), Format.Columns[Col].Pattern));
				if (Row == 0 && Col == Column)
				{
					auto Edge = Box;
					DrawFocusRect(DC, &Edge);
				}
			}
		}
		RestoreDC(DC, Body);
		if (ShowOkCancel)
		{
			::SetTextColor(DC, Palette.Get(C.GetTextColor(), TSystemColor::WindowText));
			CalendarText(DC, { 0, Rows.Height, R.right / 2, R.bottom }, L"OK");
			CalendarText(DC, { R.right / 2, Rows.Height, R.right, R.bottom }, L"Cancel");
		}
		RestoreDC(DC, Saved);
	}

	bool TPickerPopup::ColumnInput(TCustomInput V)
	{
		if (V.Kind == TCustomInputKind::KeyDown && (V.Key == VK_ESCAPE || V.Key == VK_BACK))
		{
			Owner.Get()->CloseUp(false);
			return true;
		}
		const int Count = static_cast<int>(Format.Columns.size());
		const auto R = ModernBounds(*View.Get());
		const TPickerRowLayout Rows(*this, R.bottom);
		int Steps = 0;
		if (V.Kind == TCustomInputKind::KeyDown)
		{
			if (V.Alt && (V.Key == VK_UP || V.Key == VK_DOWN))
			{
				Owner.Get()->CloseUp(true);
				return true;
			}
			switch (V.Key)
			{
				case VK_SPACE:
				case VK_RETURN:
					Owner.Get()->CloseUp(true);
					return true;
				case VK_LEFT:
					Column = std::max(0, Column - 1);
					break;
				case VK_RIGHT:
					Column = std::min(Count - 1, Column + 1);
					break;
				case VK_UP:
					Steps = -1;
					break;
				case VK_DOWN:
					Steps = 1;
					break;
				case VK_PRIOR:
					Steps = -std::max(1, RowCount - 2);
					break;
				case VK_NEXT:
					Steps = std::max(1, RowCount - 2);
					break;
				default:
					return false;
			}
		}
		else if (V.Kind == TCustomInputKind::PointerMove && Dragging)
		{
			const int RowHeight = std::max(1, Rows.Edge(1) - Rows.Edge(0));
			Steps = (LastY - V.ClientPosition.Y) / RowHeight;
			if (!Steps)
				return true;
			Moved = true;
			LastY -= Steps * RowHeight;
		}
		else if (V.Kind == TCustomInputKind::PointerMove)
		{
			const auto Last = Hot;
			if (V.ClientPosition.X >= 0 && V.ClientPosition.X < R.right && V.ClientPosition.Y >= 0 && V.ClientPosition.Y < Rows.Height)
				Hot = std::pair{ static_cast<int>(V.ClientPosition.X * Count / std::max(1L, R.right)), Rows.OffsetAt(V.ClientPosition.Y) };
			else
				Hot.reset();
			if (Last != Hot)
				View.Get()->Invalidate();
			return true;
		}
		else if (V.Kind == TCustomInputKind::PointerUp && Dragging)
		{
			Dragging = false;
			if (Moved)
				return true;
			Steps = PressedRow;
		}
		else if (V.Kind == TCustomInputKind::Wheel || (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left))
		{
			if (ShowOkCancel && V.Kind == TCustomInputKind::PointerDown && V.ClientPosition.Y >= Rows.Height)
			{
				Owner.Get()->CloseUp(V.ClientPosition.X < R.right / 2);
				return true;
			}
			Column = std::clamp(V.ClientPosition.X * Count / std::max(1L, R.right), 0L, static_cast<long>(Count - 1));
			if (V.Kind == TCustomInputKind::PointerDown)
			{
				Dragging = true;
				Moved = false;
				LastY = V.ClientPosition.Y;
				PressedRow = Rows.OffsetAt(LastY);
				View.Get()->Invalidate();
				return true;
			}
			const auto Wheel = AccumulateScrollWheel(V.WheelDelta, WheelResidual[Column]);
			WheelResidual[Column] = Wheel.Residual;
			Steps = -Wheel.Notches;
		}
		else
			return false;
		if (Steps)
			Draft = Offset(Column, Steps);
		View.Get()->Invalidate();
		return true;
	}
} // namespace Detail

TCustomPicker::~TCustomPicker() noexcept
{
	ReleaseInteraction();
}

bool TCustomPicker::GetDroppedDown() const
{
	GetContext().CheckThread();
	return bool(Popup_);
}

HWND TCustomPicker::GetPopupHandle() const
{
	GetContext().CheckThread();
	return Popup_ && Popup_->Form ? Popup_->Form->GetHandle() : nullptr;
}

TLogicalSize TCustomPicker::CreateDropDownView(Detail::TPickerPopup& Popup)
{
	auto& Panel = Popup.Form->Create<Detail::TPickerColumns>();
	Panel.Popup = Popup.weak_from_this();
	Popup.View = TComponentRef<TCustomControl>(Panel);
	const auto Dpi = *GetWindowDpi();
	const int RowHeight =
		std::clamp(PixelsToLogical(TPixelSize{ 0, ModernBounds(*this).bottom }, Dpi).Height, 1, Popup.WorkHeight / (1 + int(ShowOkCancel_)));
	Popup.ShowOkCancel = ShowOkCancel_;
	Popup.RowCount = std::clamp(DropDownCount_, 1, Popup.WorkHeight / RowHeight - int(ShowOkCancel_));
	return { 230, (Popup.RowCount + int(ShowOkCancel_)) * RowHeight };
}

void TCalendarPicker::Refresh()
{
	TCustomPicker::Refresh();
	if (DropDownCalendar_)
		DropDownCalendar_.Get()->SetFirstDayOfWeek(FirstDayOfWeek_);
}

TLogicalSize TCalendarPicker::CreateDropDownView(Detail::TPickerPopup& Popup)
{
	auto& Panel = Popup.Form->Create<Detail::TPickerCalendar>();
	Panel.Popup = Popup.weak_from_this();
	Panel.MinYear = GetMinYear();
	Panel.MaxYear = GetMaxYear();
	Panel.Date = Popup.Draft.GetDate();
	DropDownCalendar_ = TComponentRef<TCalendarView>(Panel);
	Panel.FirstDayOfWeek = FirstDayOfWeek_;
	Panel.GetOnChangeView().BindRuntime(*this,
		[this](TComponent&, TCalendarDisplayMode Old, TCalendarDisplayMode Current)
		{
			OnChangeView_.Invoke(Old, Current);
		});
	Panel.SetBackgroundColor(GetPopupColor());
	Panel.SetTextColor(GetTextColor());
	Panel.SelectionColor = GetSelectionColor();
	Panel.SelectionFontColor = GetSelectionFontColor();
	Panel.HighlightColor = GetHighlightColor();
	Popup.View = TComponentRef<TCustomControl>(Panel);
	return { 280, 260 };
}

void TCustomPicker::DropDown()
{
	CheckMutable();
	if (Popup_ || !IsApplicationReady() || !GetEnabled())
		return;
	auto State = std::make_shared<Detail::TPickerPopup>(*this);
	Popup_ = State;
	try
	{
		State->Open();
	}
	catch (...)
	{
		Popup_.reset();
		throw;
	}
	Refresh();
	PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
}

void TCustomPicker::CloseUp(bool Accept)
{
	CheckMutable();
	auto State = std::move(Popup_);
	if (!State)
		return;
	const auto Candidate = State->Draft;
	if (HandleAllocated() && GetCapture() == GetHandle())
		ReleaseCapture();
	if (State->Form && State->Form->HandleAllocated())
		ShowWindow(State->Form->GetHandle(), SW_HIDE);
	Refresh();
	const TComponentRef<TCustomPicker> Self(*this);
	PublishAccessibilityChanges(std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
	if (Self && Accept)
		AcceptDropDown(Candidate);
	if (Self && IsApplicationReady())
		Detail::ApplicationCallback(
			[&]
			{
				OnCloseUp_.Invoke();
			});
}

void TCustomPicker::ReleaseInteraction()
{
	if (!Popup_)
		return;
	auto State = std::move(Popup_);
	if (HandleAllocated() && GetCapture() == GetHandle())
		ReleaseCapture();
}

bool TCustomPicker::NativeMessage(UINT Message, WPARAM, LPARAM, LRESULT&)
{
	if (Popup_ && Message == WM_KILLFOCUS)
		CloseUp(false);
	return false;
}

std::wstring TCustomPicker::GetDisplayText() const
{
	GetContext().CheckThread();
	const bool TimeOnly = UsesTimeFormat();
	const Detail::TPickerFormat Format(TimeOnly, Format_);
	return Detail::Calendar::Format(Effective_, TimeOnly, Format.Pattern);
}

UINT TCustomPicker::GetDialogCode() const
{
	return Popup_ ? DLGC_WANTALLKEYS : TCustomCalendarControl::GetDialogCode();
}

void TCustomPicker::Paint(HDC DC, const RECT&)
{
	const RECT R = ModernBounds(*this);
	const int Button = std::min<int>(R.right, MulDiv(28, GetWindowDpi()->GetValue(), 96));
	const int Saved = SaveDC(DC);
	SetBkMode(DC, TRANSPARENT);
	RECT Box = R;
	if (!Detail::TControlAccess::IsCellEditor(*this))
	{
		if (Detail::DarkModeEnabled())
		{
			FrameRect(DC, &Box, SystemColorBrush(GetEnabled() ? COLOR_3DSHADOW : COLOR_3DDKSHADOW));
			InflateRect(&Box, -1, -1);
		}
		else
			DrawEdge(DC, &Box, EDGE_SUNKEN, BF_RECT | BF_ADJUST);
	}
	Box.left += 3;
	Box.right -= Button;
	CalendarText(DC, Box, GetDisplayText(), DT_LEFT);
	auto Arrow = R;
	Arrow.left = Arrow.right - Button;
	HTHEME Theme = ::Dcl::Detail::OpenColorTheme(GetHandle(), L"COMBOBOX");
	if (Theme)
	{
		DrawThemeBackground(Theme, DC, CP_DROPDOWNBUTTON, GetEnabled() ? (Popup_ ? CBXS_PRESSED : CBXS_NORMAL) : CBXS_DISABLED, &Arrow, nullptr);
		CloseThemeData(Theme);
	}
	else
		DrawFrameControl(DC, &Arrow, DFC_SCROLL, DFCS_SCROLLCOMBOBOX | (GetEnabled() ? 0 : DFCS_INACTIVE));
	if (GetFocus() == GetHandle())
		DrawFocusRect(DC, &Box);
	RestoreDC(DC, Saved);
}

bool TCustomPicker::Input(const TCustomInput& V)
{
	if (!IsApplicationReady())
		return false;
	if (auto State = Popup_)
	{
		if (!State->View || !State->Form || !State->View.Get()->HandleAllocated())
			return false;
		if (V.Kind == TCustomInputKind::Cancel || (V.Kind == TCustomInputKind::KeyDown && V.Key == VK_ESCAPE))
		{
			CloseUp(false);
			return true;
		}
		TCustomInput Forward = V;
		if (V.Kind == TCustomInputKind::PointerDown || V.Kind == TCustomInputKind::PointerMove || V.Kind == TCustomInputKind::PointerUp ||
			V.Kind == TCustomInputKind::Wheel)
		{
			POINT P{ V.ClientPosition.X, V.ClientPosition.Y };
			MapWindowPoints(GetHandle(), State->View.Get()->GetHandle(), &P, 1);
			const auto R = ModernBounds(*State->View.Get());
			if (V.Kind == TCustomInputKind::PointerDown && !PtInRect(&R, P))
			{
				CloseUp(!State->ShowOkCancel);
				return true;
			}
			Forward.ClientPosition = { P.x, P.y };
		}
		return Detail::TCustomAccess::ForwardInput(*State->View.Get(), Forward);
	}
	if (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left)
	{
		const TComponentRef<TCustomPicker> Self(*this);
		SetFocus(GetHandle());
		if (Self)
			DropDown();
		return true;
	}
	if (V.Kind == TCustomInputKind::KeyDown && (V.Key == VK_F4 || V.Key == VK_SPACE || V.Key == VK_RETURN || (V.Alt && V.Key == VK_DOWN)))
	{
		DropDown();
		return true;
	}
	return false;
}

namespace Detail
{
	class TPickerPeer final : public TWinControlAccessiblePeer
	{
	public:
		explicit TPickerPeer(TCustomPicker& C)
			: TWinControlAccessiblePeer(C, TAccessibleRole::ComboBox, true, false)
		{
		}

		TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
		{
			auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
			Patterns.Add(TAccessiblePattern::Value);
			if (GetControl(Id).GetMode() == TCreationMode::Runtime)
				Patterns.Add(TAccessiblePattern::ExpandCollapse);
			return Patterns;
		}

		TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
		{
			auto& C = static_cast<TCustomPicker&>(GetControl(Id));
			auto S = TWinControlAccessiblePeer::ReadState(Id);
			S.Value = C.GetDisplayText();
			S.ReadOnly = true;
			if (C.GetMode() == TCreationMode::Runtime)
			{
				S.Expand = C.GetDroppedDown() ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed;
			}
			return S;
		}

		void Execute(const TAccessibleRequest& R) override
		{
			auto& C = static_cast<TCustomPicker&>(GetControl(R.Part));
			if (R.Operation == TAccessibleOperation::Expand || R.Operation == TAccessibleOperation::Collapse)
			{
				if (!C.IsApplicationReady() || !C.GetEnabled())
					throw std::logic_error("Picker input is unavailable.");
				if (R.Operation == TAccessibleOperation::Expand)
					C.DropDown();
				else
					C.CloseUp(false);
			}
			else
				TWinControlAccessiblePeer::Execute(R);
		}
	};
} // namespace Detail

std::unique_ptr<TAccessiblePeer> TCustomPicker::CreateAccessibilityPeer()
{
	return Detail::TAccessibilityAccess::MakeStockPeer<Detail::TPickerPeer>(*this);
}
