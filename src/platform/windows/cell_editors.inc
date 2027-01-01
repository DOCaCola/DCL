namespace Detail
{
	void TControlAccess::AttachEditor(TWinControl& Editor, TWinControl& Parent)
	{
		Editor.NativeState_->CellEditor = true;
		AttachIntrinsic(Editor, Parent);
	}

	bool TControlAccess::IsCellEditor(const TWinControl& C)
	{
		return C.NativeState_->CellEditor;
	}

	namespace
	{
		// A new mask or a change to a fixed list validates the previous caption immediately.
		// Allow the host to configure another column before supplying its initial value.
		void ResetDraft(TMaskEdit& C)
		{
			C.SetText({});
		}

		void ResetDraft(TComboBox& C)
		{
			C.SetSelectedIndex(std::nullopt);
		}

		void ResetDraft(TComboBoxEx& C)
		{
			C.SetItemIndex(-1);
			C.SetCaption({});
		}

		void WriteCell(TPopupMemoEdit& C, const TCellEditorValue& V)
		{
			C.SetText(std::get<std::wstring>(V));
		}

		void WriteCell(TCheckComboBox& C, const TCellEditorValue& V)
		{
			C.SetText(std::get<std::wstring>(V));
		}

		void WriteCell(TLookupComboBox& C, const TCellEditorValue& V)
		{
			C.SetKeyValue(std::get<std::wstring>(V));
		}

		std::wstring ReadCell(TLookupComboBox& C)
		{
			return C.GetKeyValue();
		}

		std::wstring ReadCell(TCustomPopupEdit& C)
		{
			return C.GetText();
		}

		void WriteCell(TTextEdit& C, const TCellEditorValue& V)
		{
			C.SetText(std::get<std::wstring>(V));
		}

		void WriteCell(TMaskEdit& C, const TCellEditorValue& V)
		{
			C.SetText(std::get<std::wstring>(V));
		}

		void WriteCell(TButtonedEdit& C, const TCellEditorValue& V)
		{
			C.SetText(std::get<std::wstring>(V));
		}

		void WriteCell(TNumberBox& C, const TCellEditorValue& V)
		{
			C.SetValue(std::get<double>(V));
		}

		void WriteCell(TNumericUpDown& C, const TCellEditorValue& V)
		{
			C.SetValue(std::get<TDecimal>(V));
		}

		void WriteCell(TDatePicker& C, const TCellEditorValue& V)
		{
			C.SetDate(std::get<TCivilDate>(V));
		}

		void WriteCell(TTimePicker& C, const TCellEditorValue& V)
		{
			C.SetTime(std::get<TCivilDateTime>(V));
		}

		void WriteCell(TColorBox& C, const TCellEditorValue& V)
		{
			C.SetSelected(std::get<TColorValue>(V));
		}

		void WriteCell(TComboBox& C, const TCellEditorValue& V)
		{
			const auto& Choice = std::get<TCellChoice>(V);
			C.SetSelectedIndex(Choice.Index == -1 ? std::nullopt : std::optional<std::size_t>(Choice.Index));
			if (Choice.Index == -1 && C.GetStyle() == TComboBoxStyle::DropDown)
				C.SetText(Choice.Text);
		}

		void WriteCell(TComboBoxEx& C, const TCellEditorValue& V)
		{
			const auto& Choice = std::get<TCellChoice>(V);
			C.SetItemIndex(Choice.Index);
			if (Choice.Index == -1 && C.GetStyle() == TComboBoxStyle::DropDown)
				C.SetCaption(Choice.Text);
		}

		std::wstring ReadCell(TTextEdit& C)
		{
			return C.GetEditText();
		}

		std::wstring ReadCell(TButtonedEdit& C)
		{
			return C.GetEditText();
		}

		// Incomplete masks and invalid numbers still belong to the editor.
		std::optional<std::wstring> ReadCell(TMaskEdit& C)
		{
			if (!C.GetMaskCompleted())
				return {};
			return std::wstring(C.GetText());
		}

		auto ReadCell(TNumberBox& C)
		{
			return TEditAccess::ReadValue(C, C.GetEditText());
		}

		auto ReadCell(TNumericUpDown& C)
		{
			return TEditAccess::ReadValue(C, C.GetEditText());
		}

		TCivilDate ReadCell(TDatePicker& C)
		{
			return C.GetDate();
		}

		TCivilDateTime ReadCell(TTimePicker& C)
		{
			return C.GetTime();
		}

		TColorValue ReadCell(TColorBox& C)
		{
			return C.GetSelected();
		}

		TCellChoice ReadCell(TComboBox& C)
		{
			const auto I = C.GetCurrentIndex();
			return { I ? static_cast<int>(*I) : -1, I ? std::wstring(C.GetItem(*I)) : C.GetEditText() };
		}

		TCellChoice ReadCell(TComboBoxEx& C)
		{
			return { C.GetItemIndex(), C.GetEditText() };
		}

		HWND ComboFace(TComboBox& C)
		{
			return C.GetHandle();
		}

		HWND ComboFace(TColorBox& C)
		{
			return C.GetHandle();
		}

		HWND ComboFace(TComboBoxEx& C)
		{
			return reinterpret_cast<HWND>(SendMessageW(C.GetHandle(), CBEM_GETCOMBOCONTROL, 0, 0));
		}

		bool TextBoundary(HWND Edit, UINT Key)
		{
			if (!Edit)
				return true;
			DWORD Start{}, End{};
			SendMessageW(Edit, EM_GETSEL, reinterpret_cast<WPARAM>(&Start), reinterpret_cast<LPARAM>(&End));
			const auto Length = static_cast<DWORD>(GetWindowTextLengthW(Edit));
			if (!Start && End == Length)
				return true;
			if (Start != End)
				return false;
			if (Key == VK_LEFT || Key == VK_RIGHT)
			{
				const bool RTL = (GetWindowLongPtrW(Edit, GWL_EXSTYLE) & WS_EX_RTLREADING) != 0;
				return (Key == VK_LEFT) != RTL ? !Start : End == Length;
			}
			const auto Line = SendMessageW(Edit, EM_LINEFROMCHAR, Start, 0);
			return Key == VK_UP ? !Line : Line + 1 == SendMessageW(Edit, EM_GETLINECOUNT, 0, 0);
		}
	}

	class TCellEditor
	{
	public:
		TCellEditor(TCellEditors& Owner, TComponentPtr<TWinControl> Control)
			: Host(Owner)
			, Window(std::move(Control))
		{
		}

		virtual ~TCellEditor() = default;
		TCellEditors& Host;
		TComponentPtr<TWinControl> Window;
		virtual void Write(const TCellEditorValue&) = 0;
		virtual std::optional<TCellEditorValue> Read() const = 0;
		virtual bool Dropped() const = 0;
		virtual void ClosePopup() = 0;
		virtual bool WantsVertical() const = 0;
		virtual HWND Combo() const = 0;
		virtual HWND TextWindow() const = 0;

		void Watch(TEvent<>& Event)
		{
			Event.BindRuntime(Host.Host_,
				[this](TComponent&)
				{
					if (Host.Active() == Window.get())
						Host.EditorChanged();
				});
		}

		void CheckFocus()
		{
			if (Host.Active() == Window.get())
				PostMessageW(Host.Host_.GetHandle(), TCellEditors::CheckFocus, 0, 0);
		}

		void Install(HWND H)
		{
			if (!SetModalPublicationSubclass<Procedure>(H, 1, reinterpret_cast<DWORD_PTR>(this)))
				NativeError("Attach cell editor input");
		}

	private:
		bool Leave(UINT Key) const
		{
			if (Key == VK_TAB)
				return true;
			if (Dropped())
				return false;
			if (Key == VK_ESCAPE || Key == VK_RETURN)
				return true;
			if ((GetKeyState(VK_SHIFT) | GetKeyState(VK_CONTROL)) & 0x8000)
				return false;
			if (Key == VK_LEFT || Key == VK_RIGHT || ((Key == VK_UP || Key == VK_DOWN) && !WantsVertical()))
				return TextBoundary(TextWindow(), Key);
			return false;
		}

		static LRESULT CALLBACK Procedure(HWND H, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			if (M == WM_NCDESTROY)
				RemoveModalPublicationSubclass<Procedure>(H, Id);
			if (M == WM_GETDLGCODE)
				return DefSubclassProc(H, M, W, L) | DLGC_WANTMESSAGE;
			if (M == WM_CHAR && (W == VK_TAB || W == VK_ESCAPE || W == VK_RETURN))
				return 0;
			if (M == WM_KILLFOCUS)
			{
				auto& Editor = *reinterpret_cast<TCellEditor*>(Data);
				Editor.CheckFocus();
			}
			if (M != WM_KEYDOWN && M != WM_CTLCOLOREDIT)
				return DefSubclassProc(H, M, W, L);
			auto& Editor = *reinterpret_cast<TCellEditor*>(Data);
			const auto Session = TNativeAccessibilityAccess::Session(*Editor.Window).lock();
			try
			{
				TDispatchScope Dispatch(Editor.Window->GetContext());

				if (M == WM_CTLCOLOREDIT)
				{
					LRESULT Result{};
					if (TNativeContentAccess::ControlColor(*Editor.Window, M, W, L, Result))
						return Result;
					return DefSubclassProc(H, M, W, L);
				}
				if (!TFormAccess::PrepareInput(*Editor.Window, H, M, W, L) || Editor.Host.Active() != Editor.Window.get() ||
					!TFormAccess::Input(*Editor.Window))
					return 0;
				// The native edit normally leaves acceptance to the dialog manager. Route it to the open list instead.
				if ((W == VK_RETURN || W == VK_ESCAPE) && Editor.Dropped() && H == Editor.TextWindow())
					return SendMessageW(Editor.Combo(), M, W, L);
				if (Editor.Leave(static_cast<UINT>(W)))
				{
					Editor.Host.EditorKey(static_cast<UINT>(W), (GetKeyState(VK_SHIFT) & 0x8000) != 0);
					return 0;
				}
				return DefSubclassProc(H, M, W, L);
			}
			catch (...)
			{
				Session->Report(std::current_exception());
				return 0;
			}
		}
	};

	namespace
	{
		void Connect(TCellEditor& E, TCustomPopupEdit& C)
		{
			E.Watch(C.GetOnChange());
			// Focus left the face when the owned popup opened. Check again when its window closes.
			C.GetOnCloseUp().BindRuntime(C,
				[&E](TComponent&, bool)
				{
					E.CheckFocus();
				});
		}

		void Connect(TCellEditor& E, TTextEdit& C)
		{
			C.SetBorder(false);
			E.Watch(C.GetOnEditChange());
		}

		void Connect(TCellEditor& E, TNumericUpDown& C)
		{
			E.Watch(C.GetOnChange());
			E.Watch(C.GetOnValueChanged());
		}

		void Connect(TCellEditor& E, TCustomEditBox& C)
		{
			E.Watch(C.GetOnChange());
		}

		void Connect(TCellEditor& E, TCustomPicker& C)
		{
			E.Watch(C.GetOnChange());
		}

		void Connect(TCellEditor& E, TColorBox& C)
		{
			E.Watch(C.GetOnChange());
		}

		template<class T>
			requires requires(T& C) {
				C.GetOnSelectionChange();
				C.GetOnEditChange();
			}
		void Connect(TCellEditor& E, T& C)
		{
			E.Watch(C.GetOnSelectionChange());
			E.Watch(C.GetOnEditChange());
		}

		HWND TextField(TTextEdit& C)
		{
			return C.GetHandle();
		}

		HWND TextField(TCustomEditBox& C)
		{
			return TEditAccess::Parts(C).Editor;
		}

		HWND TextField(TComboBox& C)
		{
			COMBOBOXINFO Info{ sizeof(Info) };
			return C.GetStyle() == TComboBoxStyle::DropDown && GetComboBoxInfo(C.GetHandle(), &Info) ? Info.hwndItem : nullptr;
		}

		HWND TextField(TComboBoxEx& C)
		{
			return reinterpret_cast<HWND>(SendMessageW(C.GetHandle(), CBEM_GETEDITCONTROL, 0, 0));
		}

		template<class T>
		class TBoundCellEditor final : public TCellEditor
		{
		public:
			TBoundCellEditor(TCellEditors& Host, TComponentPtr<T> Child)
				: TCellEditor(Host, std::move(Child))
				, Edit(static_cast<T&>(*Window))
			{
				Connect(*this, Edit);
			}

			void Write(const TCellEditorValue& V) override
			{
				WriteCell(Edit, V);
			}

			std::optional<TCellEditorValue> Read() const override
			{
				return ReadCell(Edit);
			}

			bool Dropped() const override
			{
				if constexpr (requires { Edit.GetDroppedDown(); })
					return Edit.GetDroppedDown();
				else
					return false;
			}

			void ClosePopup() override
			{
				if (!Dropped())
					return;
				if constexpr (requires { Edit.CloseUp(false); })
					Edit.CloseUp(false);
				else if constexpr (requires { Edit.SetDroppedDown(false); })
					Edit.SetDroppedDown(false);
			}

			bool WantsVertical() const override
			{
				if constexpr (requires { Edit.GetUseUpDownKeys(); })
					return Edit.GetUseUpDownKeys();
				else
					return requires { Edit.Step(1); } || Combo();
			}

			HWND Combo() const override
			{
				if constexpr (requires { ComboFace(Edit); })
					return ComboFace(Edit);
				else
					return nullptr;
			}

			HWND TextWindow() const override
			{
				if constexpr (requires { TextField(Edit); })
					return TextField(Edit);
				else
					return nullptr;
			}

		private:
			T& Edit;
		};
	}

	TCellEditors::TCellEditors(TWinControl& Host)
		: Host_(Host)
	{
	}

	TCellEditors::~TCellEditors()
	{
		Editing_ = false;
		Editors_.clear();
	}

	template<class T>
	T& TCellEditors::Prepare()
	{
		Hide();
		for (auto& E : Editors_)
			if (&E->Window->GetClassIdentity() == &T::StaticIdentity())
			{
				Current_ = E.get();
				auto& Edit = static_cast<T&>(*Current_->Window);
				if constexpr (requires { ResetDraft(Edit); })
					ResetDraft(Edit);
				return Edit;
			}

		const TConstructionContext Context(Host_.GetContext());
		auto Child = MakeComponent<T>(Context);
		Child->SetVisible(false);
		Child->SetTabStop(false);
		auto& Edit = *Child;
		auto E = std::make_unique<TBoundCellEditor<T>>(*this, std::move(Child));
		// A native combo supplies its own fixed frame. A shared viewport clips it to the cell.
		if constexpr (requires { ComboFace(Edit); })
		{
			if (!Clip_)
			{
				auto Panel = MakeComponent<TPanel>(Context);
				Panel->SetVisible(false);
				TControlAccess::AttachIntrinsic(*Panel, Host_);
				Clip_ = std::move(Panel);
			}
			TControlAccess::AttachEditor(Edit, *Clip_);
		}
		else
			TControlAccess::AttachEditor(Edit, Host_);
		Editors_.push_back(std::move(E));
		Current_ = Editors_.back().get();
		return Edit;
	}

	template DCL_API TCheckComboBox& TCellEditors::Prepare<TCheckComboBox>();
	template DCL_API TLookupComboBox& TCellEditors::Prepare<TLookupComboBox>();
	template DCL_API TPopupMemoEdit& TCellEditors::Prepare<TPopupMemoEdit>();
	template DCL_API TTextEdit& TCellEditors::Prepare<TTextEdit>();
	template DCL_API TMaskEdit& TCellEditors::Prepare<TMaskEdit>();
	template DCL_API TNumberBox& TCellEditors::Prepare<TNumberBox>();
	template DCL_API TNumericUpDown& TCellEditors::Prepare<TNumericUpDown>();
	template DCL_API TComboBox& TCellEditors::Prepare<TComboBox>();
	template DCL_API TComboBoxEx& TCellEditors::Prepare<TComboBoxEx>();
	template DCL_API TDatePicker& TCellEditors::Prepare<TDatePicker>();
	template DCL_API TTimePicker& TCellEditors::Prepare<TTimePicker>();
	template DCL_API TCalendarPicker& TCellEditors::Prepare<TCalendarPicker>();
	template DCL_API TColorBox& TCellEditors::Prepare<TColorBox>();
	template DCL_API TButtonedEdit& TCellEditors::Prepare<TButtonedEdit>();

	TWinControl* TCellEditors::Active() const noexcept
	{
		return Editing_ ? Current_->Window.get() : nullptr;
	}

	std::optional<TCellEditorValue> TCellEditors::Read() const
	{
		if (!Editing_)
			throw std::logic_error("No active cell editor.");
		return Current_->Read();
	}

	HWND TCellEditors::InputWindow() const
	{
		if (const auto Edit = Current_->TextWindow())
			return Edit;
		return Current_->Window->GetHandle();
	}

	bool TCellEditors::OwnsFocus() const
	{
		auto H = Active()->GetHandle();
		return GetFocus() == H || IsChild(H, GetFocus()) || Current_->Dropped();
	}

	std::optional<std::wstring> TCellEditors::DraftText() const
	{
		const auto H = Current_->TextWindow();
		if (!H)
			return {};
		std::wstring Text(GetWindowTextLengthW(H) + 1, wchar_t{});
		Text.resize(GetWindowTextW(H, Text.data(), static_cast<int>(Text.size())));
		return Text;
	}

	void TCellEditors::Replace(const TCellEditorValue& V)
	{
		Current_->Write(V);
	}

	void TCellEditors::Move(TPixelBounds Cell)
	{
		auto& C = *Current_->Window;
		C.SetFont(Host_.GetFont());
		if (const auto Combo = Current_->Combo())
		{
			TControlAccess::SetViewPixelBounds(*Clip_, Cell);
			const int Edge = GetSystemMetricsForDpi(SM_CXEDGE, GetDpiForWindow(Combo));
			// CB_SETITEMHEIGHT addresses the face with -1, independently of the height of list items.
			const auto Field = SendMessageW(Combo, CB_GETITEMHEIGHT, static_cast<WPARAM>(-1), 0);
			RECT R{};
			GetWindowRect(Combo, &R);
			const int Desired = std::max<int>(1, static_cast<int>(Field) + Cell.Height + 2 * Edge - (R.bottom - R.top));
			SendMessageW(Combo, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), Desired);
			TControlAccess::SetViewPixelBounds(C, { -Edge, -Edge, Cell.Width + 2 * Edge, Cell.Height + 2 * Edge });
		}
		else
			TControlAccess::SetViewPixelBounds(C, Cell);
	}

	void TCellEditors::Show(TPixelBounds Cell, const TCellEditorValue& Value)
	{
		if (!Current_ || Editing_)
			throw std::logic_error("Prepare the cell editor before showing it.");
		// Settle a pending theme or DPI change before moving focus. Otherwise the transition can restore the old grid focus.
		if (!TFormAccess::PrepareInputTarget(Host_, Host_.GetHandle()))
			return;
		auto& E = *Current_;
		auto& C = *E.Window;
		const bool Clipped = C.GetParent() == Clip_.get();
		if (Clipped && !Clip_->HandleAllocated())
			Clip_->Realize();
		if (!C.HandleAllocated())
			C.Realize();
		E.Write(Value);
		Move(Cell);
		const auto Window = C.GetHandle();
		const auto Text = E.TextWindow();
		E.Install(Window);
		if (Text && Text != Window)
			E.Install(Text);
		if (const auto Combo = E.Combo(); Combo && Combo != Window)
			E.Install(Combo);
		C.SetVisible(true);
		if (Clipped)
			Clip_->SetVisible(true);
		TFormAccess::Focus(Host_, Text ? Text : Window);
		if (Text)
			SendMessageW(Text, EM_SETSEL, 0, -1);
		Editing_ = true;
	}

	void TCellEditors::Release()
	{
		if (!std::exchange(Editing_, false))
			return;
		// Child handles and their drop-downs are released next by the host.
		// Only the visibility for the next realization needs to change here.
		const auto Retire = [](TWinControl& C)
		{
			TControlAccess::AdvanceVisible(C);
			TControlAccess::PublishVisible(C, false);
		};
		auto& C = *Current_->Window;
		Retire(C);
		if (Clip_ && C.GetParent() == Clip_.get())
			Retire(*Clip_);
	}

	void TCellEditors::Hide()
	{
		if (!Editing_)
			return;
		Editing_ = false;
		Current_->ClosePopup();
		auto& C = *Current_->Window;
		const auto Focus = GetFocus();
		if (Focus == C.GetHandle() || IsChild(C.GetHandle(), Focus))
			TFormAccess::Focus(Host_, Host_.GetHandle());
		C.SetVisible(false);
		if (C.GetParent() == Clip_.get())
			Clip_->SetVisible(false);
	}
}
