namespace
{
	void GridPaintImage(HDC, const TImageAsset&, const RECT&);

	void PaintGridPreview(HDC Dc, RECT Swatch, const TColorValue& Color, const std::optional<TImageAsset>& Image)
	{
		SetDCBrushColor(Dc, std::holds_alternative<TParentColor>(Color) ? ::Dcl::SystemColor(COLOR_WINDOW) : Detail::SwatchColor(Color));
		FillRect(Dc, &Swatch, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
		SetDCBrushColor(Dc, ::Dcl::SystemColor(COLOR_WINDOWTEXT));
		FrameRect(Dc, &Swatch, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
		if (Image)
		{
			InflateRect(&Swatch, -1, -1);
			GridPaintImage(Dc, *Image, Swatch);
		}
	}
}

namespace Detail
{
	class TPreviewPickList final : public TListBox
	{
	public:
		using TListBox::TListBox;
		std::vector<TPropertyChoicePreview> Previews;

	protected:
		DWORD AdditionalWindowStyle() const noexcept override
		{
			return LBS_OWNERDRAWFIXED | LBS_HASSTRINGS;
		}

		bool ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override
		{
			if (Message != WM_DRAWITEM)
				return TListBox::ReflectedQuery(Message, WParam, LParam, Result);
			const auto& Draw = *reinterpret_cast<DRAWITEMSTRUCT*>(LParam);
			Result = TRUE;
			const bool Selected = Draw.itemState & ODS_SELECTED;
			const auto Dc = Draw.hDC;
			RECT R = Draw.rcItem;
			SetDCBrushColor(Dc, ::Dcl::SystemColor(Selected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
			FillRect(Dc, &R, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
			if (Draw.itemID < Previews.size())
			{
				const auto& P = Previews[Draw.itemID];
				const auto Width = MulDiv(20, GetDpiForWindow(GetHandle()), 96);
				PaintGridPreview(Dc, { R.left + 2, R.top + 1, R.left + 2 + Width, R.bottom - 1 }, P.Color, P.Image);
				R.left += Width + 6;
				const auto Label = GetItem(Draw.itemID);
				auto Face = TNativeFontAccess::Select(*this, Dc);
				SetBkMode(Dc, TRANSPARENT);
				::SetTextColor(Dc, ::Dcl::SystemColor(Selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
				DrawTextW(Dc, Label.data(), static_cast<int>(Label.size()), &R, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
			}
			if ((Draw.itemState & ODS_FOCUS) && !(Draw.itemState & ODS_NOFOCUSRECT))
				DrawFocusRect(Dc, &Draw.rcItem);
			return true;
		}
	};

	RECT GridDropButton(HWND Window, RECT Cell)
	{
		Cell.left = std::max(Cell.left, Cell.right - GetSystemMetricsForDpi(SM_CXVSCROLL, GetDpiForWindow(Window)));
		return Cell;
	}

	void DrawGridDropButton(HWND Window, HDC Dc, RECT Button, bool Pressed)
	{
		if (DarkModeEnabled())
		{
			FillRect(Dc, &Button, SystemColorBrush(Pressed ? COLOR_3DSHADOW : COLOR_BTNFACE));
			DrawSymbolGlyph(Dc, Button, L'\xE70D', MulDiv(10, GetDpiForWindow(Window), 96), SystemColor(COLOR_BTNTEXT));
		}
		else if (const auto Theme = OpenThemeData(Window, L"COMBOBOX"))
		{
			DrawThemeBackground(Theme, Dc, CP_DROPDOWNBUTTONRIGHT, Pressed ? CBXSR_PRESSED : CBXSR_NORMAL, &Button, nullptr);
			CloseThemeData(Theme);
		}
		else
			DrawFrameControl(Dc, &Button, DFC_SCROLL, DFCS_SCROLLCOMBOBOX | (Pressed ? DFCS_PUSHED : 0));
	}

	namespace
	{
		// The popup has its own HWND, but its list belongs under the editing field in the grid's accessibility tree.
		class TPickSourceAdapter final : public TNativeAccessibleSourceAdapter
		{
		public:
			explicit TPickSourceAdapter(TGridPickEdit& Field)
				: Field_(Field)
			{
			}

			bool FragmentMember(const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Ref) const override
			{
				if (Field_ && Source.Owner.Get() == Field_.Get() && Ref.Owner.Get() == Field_.Get()->GetPopupList())
					return true;
				return TNativeAccessibleSourceAdapter::FragmentMember(Source, Ref);
			}

			std::optional<TAccessibleReference> Parent(const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part,
				std::optional<TAccessibleReference> ModelParent) const override
			{
				if (!Part && Source.Owner.Get() != Field_.Get())
					return TAccessibleReference{ Field_, 0 };
				return ModelParent;
			}

		private:
			TComponentRef<TGridPickEdit> Field_;
		};

		RECT PickButtonBounds(HWND Field)
		{
			RECT R{};
			GetWindowRect(Field, &R);
			OffsetRect(&R, -R.left, -R.top);
			return GridDropButton(Field, R);
		}

		TPixelSize PickListSize(TGridPickEdit& Edit, const RECT& Field, const RECT& Work)
		{
			const auto Window = Edit.GetHandle();
			const TWindowDc WindowDc(Window);
			const auto Dc = WindowDc.Value;
			LONG Width = 0;
			TEXTMETRICW Metrics{};
			bool Measured = true;
			{
				auto Font = TNativeFontAccess::Select(Edit, Dc);
				Measured = GetTextMetricsW(Dc, &Metrics) != FALSE;
				for (const auto& Label : Edit.GetItems().GetValues())
				{
					SIZE Text{};
					if (!GetTextExtentPoint32W(Dc, Label.data(), static_cast<int>(Label.size()), &Text))
					{
						Measured = false;
						break;
					}
					Width = std::max(Width, Text.cx);
				}
			}
			if (!Measured)
				NativeError("Measure grid choice labels");
			const auto Count = Edit.GetItems().GetCount();
			const auto Rows = std::clamp<std::size_t>(Count, 1, 8);
			const auto Dpi = GetDpiForWindow(Window);
			Width += MulDiv(Edit.Previews.empty() ? 6 : 30, Dpi, 96) + (Count > Rows ? GetSystemMetricsForDpi(SM_CXVSCROLL, Dpi) : 0);
			return { std::min(Work.right - Work.left, std::max(Width, Field.right - Field.left)),
				std::min(Work.bottom - Work.top, static_cast<LONG>(Rows) * Metrics.tmHeight) };
		}

	}

	TGridPickEdit::TGridPickEdit(TConstructionKey Key)
		: TTextEdit(Key)
	{
		SetBorder(false);
		SetBackgroundColor(TParentColor{});
	}

	TGridPickEdit::~TGridPickEdit() noexcept
	{
		if (Installed_)
			RemoveModalPublicationSubclass<Procedure>(Installed_, 1);
	}

	void TGridPickEdit::Attach(TWinControl& Grid)
	{
		TControlAccess::AttachIntrinsic(*this, Grid);
	}

	void TGridPickEdit::Install()
	{
		const auto W = GetHandle();
		if (W == Installed_)
			return;
		if (!SetModalPublicationSubclass<Procedure>(W, 1, reinterpret_cast<DWORD_PTR>(this)))
			NativeError("Install grid pick field");
		Installed_ = W;
		SetWindowPos(W, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
		const auto Margin = MulDiv(2, GetDpiForWindow(W), 96);
		SendMessageW(W, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(Margin, Margin));
	}

	void TGridPickEdit::SetItems(std::span<const std::wstring_view> Labels, std::optional<std::size_t> Index)
	{
		SetDroppedDown(false);
		Items_ = TStringList(Labels);
		Prefix_.clear();
		Index_ = Index;
		SetText(Index ? Items_.GetItem(*Index) : L"");
	}

	void TGridPickEdit::SetSelectedIndex(std::optional<std::size_t> Index)
	{
		// The highlight is provisional until the user accepts a row.
		if (auto* List = List_.Get())
		{
			List->SetSelectedIndex(Index);
			return;
		}
		const auto Label = Index ? Items_.GetItem(*Index) : L"";
		Index_ = Index;
		SetText(Label);
		if (Changed)
			Changed();
	}

	std::optional<std::size_t> TGridPickEdit::GetCurrentIndex() const
	{
		return List_ ? List_.Get()->GetCurrentIndex() : Index_;
	}

	const TStringList& TGridPickEdit::GetItems() const
	{
		return Items_;
	}

	bool TGridPickEdit::GetDroppedDown() const
	{
		return bool(Popup_);
	}

	TListBox* TGridPickEdit::GetPopupList() const
	{
		return List_.Get();
	}

	void TGridPickEdit::Step(int Direction, bool Wrap)
	{
		const auto Count = static_cast<int>(Items_.GetCount());
		if (!Count)
			return;
		const auto Index = GetCurrentIndex();
		const auto Next = Index ? static_cast<int>(*Index) + Direction : (Direction > 0 ? 0 : Count - 1);
		SetSelectedIndex(Wrap ? (Next + Count) % Count : std::clamp(Next, 0, Count - 1));
		Prefix_.clear();
	}

	void TGridPickEdit::Type(wchar_t Key)
	{
		const DWORD Now = GetTickCount();
		if (Now - LastKey_ > GetDoubleClickTime())
			Prefix_.clear();
		LastKey_ = Now;
		Prefix_ += Key;
		const auto Match = [&](std::wstring_view Prefix)
		{
			const auto Items = Items_.GetValues();
			for (std::size_t Offset = 0; Offset < Items.size(); ++Offset)
			{
				const auto I = (GetCurrentIndex().value_or(Items.size() - 1) + (Prefix.size() == 1) + Offset) % Items.size();
				if (Items[I].size() >= Prefix.size() &&
					CompareStringOrdinal(Items[I].data(), static_cast<int>(Prefix.size()), Prefix.data(), static_cast<int>(Prefix.size()), TRUE) ==
						CSTR_EQUAL)
				{
					SetSelectedIndex(I);
					return true;
				}
			}
			return false;
		};
		if (!Match(Prefix_) && Prefix_.size() > 1)
		{
			Prefix_.assign(1, Key);
			Match(Prefix_);
		}
	}

	UINT TGridPickEdit::GetDialogCode() const
	{
		return Popup_ ? DLGC_WANTALLKEYS : TTextEdit::GetDialogCode();
	}

	bool TGridPickEdit::ApplyPick(std::optional<std::size_t> Index)
	{
		const TComponentRef<TGridPickEdit> Self(*this);
		SetDroppedDown(false);
		if (Self && Index)
			SetSelectedIndex(Index);
		return Self.Get() != nullptr;
	}

	void TGridPickEdit::SetDroppedDown(bool Open)
	{
		if (Open == bool(Popup_))
			return;
		if (!Open)
		{
			List_ = {};
			auto Closing = std::move(Popup_);
			if (GetCapture() == Installed_)
				ReleaseCapture();
			ShowWindow(Closing->GetHandle(), SW_HIDE);
		}
		else
		{
			const TComponentRef<TGridPickEdit> Self(*this);
			if (IsWindowVisible(GetHandle()))
				TFormAccess::Focus(*this, GetHandle());
			if (!Self)
				return;
			auto& Form = *TFormAccess::Physical(*this);
			auto Popup = MakeComponent<TOwnedPopupForm>(TConstructionContext(GetContext()));
			Popup->Visible = false;
			Popup->SetWindowOwner(TComponentRef<TForm>(Form));
			RECT Field{};
			GetWindowRect(GetHandle(), &Field);
			const auto Dpi = *GetWindowDpi();
			MONITORINFO Monitor{ sizeof(Monitor) };
			if (!GetMonitorInfoW(MonitorFromRect(&Field, MONITOR_DEFAULTTONEAREST), &Monitor))
				NativeError("Read grid popup work area");
			const auto Size = PixelsToLogical(PickListSize(*this, Field, Monitor.rcWork), Dpi);
			Popup->SetGeometry(TFormGeometry{ { Field.left, Field.bottom }, Size });
			auto& List = Previews.empty() ? Popup->Create<TListBox>() : static_cast<TListBox&>(Popup->Create<TPreviewPickList>());
			if (!Previews.empty())
				static_cast<TPreviewPickList&>(List).Previews = Previews;
			TNativeAccessibilityAccess::SourceConfiguration(List) = TNativeAccessibleSourceConfiguration{ TComponentRef<TComponent>(List), 0,
				std::make_shared<TPickSourceAdapter>(*this), {}, PopupAccessibilityRoot, TNativeAccessibleSourceKind::LogicalWindow };
			List.SetFont(TNativeFontAccess::Resolve(*this));
			List.BorderStyle = TBorderStyle::None;
			List.Parent = Popup.get();
			List.Align = TAlign::Client;
			const auto Values = Items_.GetValues();
			std::vector<std::wstring_view> Labels(Values.begin(), Values.end());
			List.SetItems(Labels, Index_);
			Popup->Realize();
			if (!Previews.empty())
			{
				RECT Client{};
				GetClientRect(List.GetHandle(), &Client);
				SendMessageW(List.GetHandle(), LB_SETITEMHEIGHT, 0,
					std::max<LONG>(1, Client.bottom / static_cast<LONG>(std::min<std::size_t>(8, Previews.size()))));
			}
			RECT R{};
			GetWindowRect(Popup->GetHandle(), &R);
			const auto X = std::clamp(Field.left, Monitor.rcWork.left, std::max(Monitor.rcWork.left, Monitor.rcWork.right - (R.right - R.left)));
			const auto Y = Field.bottom + R.bottom - R.top <= Monitor.rcWork.bottom ? Field.bottom
																					: std::max(Monitor.rcWork.top, Field.top - (R.bottom - R.top));
			SetWindowPos(Popup->GetHandle(), HWND_TOP, X, Y, 0, 0, SWP_NOACTIVATE | SWP_NOSIZE);
			List_ = TComponentRef<TListBox>(List);
			Popup_ = std::move(Popup);
			if (IsWindowVisible(GetHandle()))
			{
				ShowWindow(Popup_->GetHandle(), SW_SHOWNOACTIVATE);
				Detail::CaptureGesture(GetHandle());
			}
		}
		RedrawWindow(GetHandle(), nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME);
		PublishAccessibilityChanges(
			std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State }, TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
	}

	LRESULT CALLBACK TGridPickEdit::Procedure(HWND W, UINT M, WPARAM Key, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Edit = *reinterpret_cast<TGridPickEdit*>(Data);
		const auto Session = TNativeAccessibilityAccess::Session(Edit).lock();
		try
		{
			TDispatchScope Scope(Edit.GetContext());
			if (M == WM_NCDESTROY)
			{
				Edit.Installed_ = nullptr;
				RemoveModalPublicationSubclass<Procedure>(W, Id);
				return DefSubclassProc(W, M, Key, L);
			}
			if (M == WM_DESTROY || M == WM_CAPTURECHANGED || M == WM_CANCELMODE || M == WM_KILLFOCUS || (M == WM_SHOWWINDOW && !Key))
				Edit.SetDroppedDown(false);
			if (M == WM_GETDLGCODE)
				return DefSubclassProc(W, M, Key, L) | Edit.GetDialogCode();
			// The grid or drop button took the press. The native edit would release the popup's capture on button-up.
			if (Edit.Popup_ && M == WM_LBUTTONUP)
				return 0;
			if (Edit.Popup_ && (M == WM_LBUTTONDOWN || M == WM_RBUTTONDOWN || M == WM_MBUTTONDOWN || M == WM_LBUTTONDBLCLK))
			{
				POINT Point{ GET_X_LPARAM(L), GET_Y_LPARAM(L) };
				ClientToScreen(W, &Point);
				RECT Field{};
				GetWindowRect(W, &Field);
				const auto List = Edit.List_.Get()->GetHandle();
				RECT Bounds{};
				GetClientRect(List, &Bounds);
				POINT ItemPoint = Point;
				ScreenToClient(List, &ItemPoint);
				if (PtInRect(&Bounds, ItemPoint) && M == WM_LBUTTONDOWN)
				{
					RECT Row{};
					const auto Item = Detail::FixedListHit(List, ItemPoint, Edit.List_.Get()->GetItemCount(), Row);
					if (Item && Edit.ApplyPick(Item) && Edit.Picked)
					{
						Edit.Picked();
					}
				}
				else if (!PtInRect(&Field, Point) || M == WM_LBUTTONDOWN)
					Edit.SetDroppedDown(false);
				return 0;
			}
			if (Edit.Popup_ && M == WM_MOUSEWHEEL)
				return SendMessageW(Edit.List_.Get()->GetHandle(), M, Key, L);
			if (Edit.Popup_ && M == WM_KEYDOWN)
			{
				if (Key == VK_RETURN)
				{
					if (!Edit.ApplyPick(Edit.GetCurrentIndex()))
						return 0;
					return DefSubclassProc(W, M, Key, L);
				}
				if (Key == VK_PRIOR || Key == VK_NEXT)
				{
					const auto List = Edit.List_.Get()->GetHandle();
					RECT View{};
					GetClientRect(List, &View);
					const auto Rows = std::max(1, static_cast<int>(View.bottom / SendMessageW(List, LB_GETITEMHEIGHT, 0, 0)));
					Edit.Step(Key == VK_PRIOR ? -Rows : Rows, false);
					return 0;
				}
			}
			if (M == WM_NCHITTEST)
			{
				RECT Window{};
				GetWindowRect(W, &Window);
				const POINT Point{ static_cast<short>(LOWORD(L)), static_cast<short>(HIWORD(L)) };
				const auto Strip = GridDropButton(W, Window);
				if (PtInRect(&Strip, Point))
					return HTBORDER;
			}
			if (M == WM_NCCALCSIZE)
			{
				const auto Result = DefSubclassProc(W, M, Key, L);
				auto& R = *reinterpret_cast<RECT*>(L);
				R.right = GridDropButton(W, R).left;
				return Result;
			}
			if (M == WM_NCPAINT || (M == WM_PRINT && (L & PRF_NONCLIENT)))
			{
				const auto Result = DefSubclassProc(W, M, Key, L);
				const TWindowDc Dc(W, M, Key);
				DrawGridDropButton(W, Dc.Value, PickButtonBounds(W), Edit.GetDroppedDown());
				return Result;
			}
			if ((M == WM_NCLBUTTONDOWN && Key == HTBORDER) || (M == WM_KEYDOWN && Key == VK_F4) ||
				(M == WM_SYSKEYDOWN && Key == VK_DOWN && (L & (1u << 29))))
			{
				Edit.SetDroppedDown(!Edit.GetDroppedDown());
				return 0;
			}
			if (M == WM_KEYDOWN &&
				(Key == VK_UP || Key == VK_DOWN || ((Key == VK_HOME || Key == VK_END) && (Edit.GetReadOnly() || Edit.GetDroppedDown()))))
			{
				if (Key == VK_UP || Key == VK_DOWN)
					Edit.Step(Key == VK_UP ? -1 : 1, false);
				else if (Edit.Items_.GetCount())
					Edit.SetSelectedIndex(Key == VK_HOME ? 0 : Edit.Items_.GetCount() - 1);
				return 0;
			}
			if (M == WM_LBUTTONDBLCLK && Edit.GetReadOnly())
			{
				Edit.Step(1, true);
				return 0;
			}
			if (M == WM_CHAR && Key >= L' ' && (Edit.GetReadOnly() || Edit.Popup_))
			{
				Edit.Type(static_cast<wchar_t>(Key));
				return 0;
			}
			return DefSubclassProc(W, M, Key, L);
		}
		catch (...)
		{
			Session->Report(std::current_exception());
			return 0;
		}
	}

	class TGridPickPeer final : public TWinControlAccessiblePeer
	{
	public:
		explicit TGridPickPeer(TGridPickEdit& Edit)
			: TWinControlAccessiblePeer(Edit, TAccessibleRole::ComboBox, true, false)
		{
		}

		TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
		{
			auto Patterns = TWinControlAccessiblePeer::GetPatterns(Id);
			Patterns.Add(TAccessiblePattern::Value);
			Patterns.Add(TAccessiblePattern::ExpandCollapse);
			return Patterns;
		}

		TAccessibleSnapshot ReadState(TAccessiblePartId Part) const override
		{
			auto& Edit = static_cast<TGridPickEdit&>(GetControl(Part));
			auto State = TWinControlAccessiblePeer::ReadState(Part);
			State.ReadOnly = Edit.GetReadOnly();
			State.Value = Edit.GetEditText();
			State.HasPopup = true;
			State.Expand = Edit.GetDroppedDown() ? TAccessibleExpandState::Expanded : TAccessibleExpandState::Collapsed;
			return State;
		}

		std::vector<TAccessibleReference> Children(TAccessiblePartId Part) const override
		{
			auto& Edit = static_cast<TGridPickEdit&>(GetControl(Part));
			if (auto* List = Edit.GetPopupList())
				return { { TComponentRef<TComponent>(*List), 0 } };
			return {};
		}

		void Execute(const TAccessibleRequest& R) override
		{
			auto& Edit = static_cast<TGridPickEdit&>(GetControl(R.Part));
			if (R.Operation == TAccessibleOperation::Expand || R.Operation == TAccessibleOperation::Collapse)
				Edit.SetDroppedDown(R.Operation == TAccessibleOperation::Expand);
			else if (R.Operation == TAccessibleOperation::SetValue && !Edit.GetReadOnly())
				Edit.SetText(std::get<std::wstring>(R.Argument));
			else
				TWinControlAccessiblePeer::Execute(R);
		}
	};

	std::unique_ptr<TAccessiblePeer> TGridPickEdit::CreateAccessibilityPeer()
	{
		TNativeAccessibilityAccess::SourceConfiguration(*this) =
			TNativeAccessibleSourceConfiguration{ TComponentRef<TComponent>(*this), 0, std::make_shared<TPickSourceAdapter>(*this), {} };
		return std::make_unique<TGridPickPeer>(*this);
	}
}
