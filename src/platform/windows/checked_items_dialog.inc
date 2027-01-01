namespace Detail
{
	class TCheckedItemsDialog final : public TForm
	{
	public:
		TCheckedItemsDialog(TConstructionKey Key, const TPropertyDialogRequest& Request, const TCheckedItemsEditValue& Value)
			: TForm(Key)
			, Request_(Request)
			, Original_(Value)
			, Draft_(
				  { Value.Items, Value.SelectedIndices.value_or(TIndexSet{}), { Value.CheckedIndices, Value.GrayedIndices, Value.DisabledIndices } })
		{
			Caption = L"Checked Items Editor - " + Request.Title;
			SetGeometry(TFormGeometry{ { 0, 0 }, { 498, 296 } });
			List_ = &Add<TCheckListBox>(L"Items", 12, 12, 250, 222);
			List_->SetAllowGrayed(Value.AllowGrayed);
			Add<TLabel>(L"Label", 278, 14, 196, 20);
			Label_ = &Add<TTextEdit>(L"", 278, 38, 206, 26);
			Label_->SetAccessibleName(TExplicitAccessibleText{ L"Item label" });
			Enabled_ = &Add<TCheckBox>(L"Enabled", 278, 76, 170, 26);
			Selected_ = &Add<TCheckBox>(L"Selected", 278, 108, 170, 26);
			Selected_->Visible = Value.SelectedIndices.has_value();
			AddButton_ = &Button(L"Add", 278, 148,
				[this]
				{
					const auto I = Draft_.Count();
					Draft_.Insert(I, L"");
					Refresh(I);
				});
			Remove_ = &Button(L"Remove", 386, 148,
				[this]
				{
					if (const auto I = List_->GetCurrentIndex())
					{
						Draft_.Erase(*I);
						Refresh(Draft_.Count() ? std::optional((std::min)(*I, Draft_.Count() - 1)) : std::nullopt);
					}
				});
			Up_ = &Button(L"Move up", 278, 190,
				[this]
				{
					Move(-1);
				});
			Down_ = &Button(L"Move down", 386, 190,
				[this]
				{
					Move(1);
				});
			Status_ = &Add<TLabel>(L"", 12, 237, 472, 20);
			Ok_ = &Button(L"OK", 278, 260,
				[this]
				{
					Accept();
				});
			Ok_->ControlId = IDOK;
			Cancel_ = &Button(L"Cancel", 386, 260,
				[this]
				{
					FinishModal(TModalResult::Cancelled);
				});
			Cancel_->ControlId = IDCANCEL;
			List_->GetOnSelectionChange().BindRuntime(*this,
				[this](TComponent&)
				{
					Select();
				});
			List_->GetOnClickCheck().BindRuntime(*this,
				[this](TComponent&, int Index)
				{
					const auto I = static_cast<std::size_t>(Index);
					Draft_.Row(I).State = List_->GetCheckedIndices().Contains(I) ? TCheckBoxState::Checked
						: List_->GetGrayedIndices().Contains(I)                  ? TCheckBoxState::Grayed
																				 : TCheckBoxState::Unchecked;
				});
			Enabled_->GetOnChange().BindRuntime(*this,
				[this](TComponent&)
				{
					if (auto I = List_->GetCurrentIndex())
						Draft_.Row(*I).Enabled = Enabled_->Checked;
				});
			Selected_->GetOnChange().BindRuntime(*this,
				[this](TComponent&)
				{
					if (auto I = List_->GetCurrentIndex())
						Draft_.Row(*I).Selected = Selected_->Checked;
				});
			Label_->GetOnEditChange().BindRuntime(*this,
				[this](TComponent&)
				{
					if (Updating_)
						return;
					if (auto I = List_->GetCurrentIndex())
					{
						Draft_.Row(*I).Label = Label_->GetEditText();
						Project(I);
					}
				});
			List_->SetName("Rows");
			Label_->SetName("ItemLabel");
			Enabled_->SetName("RowEnabled");
			Selected_->SetName("RowSelected");
		}

		TPropertyDialogResult Execute(TForm& OwnerForm)
		{
			const TComponentRef<TCheckedItemsDialog> Self(*this);
			SetWindowOwner(TComponentRef<TForm>(OwnerForm));
			SetBorderStyle(TFormBorderStyle::Dialog);
			SetPlacement(TFormPlacement::CenterOwner);
			SetDefaultButton(TComponentRef<TButton>(*Ok_));
			SetCancelButton(TComponentRef<TButton>(*Cancel_));
			Refresh(Draft_.Count() ? std::optional<std::size_t>(0) : std::nullopt);
			Visible = false;
			Realize();
			if (!Self || Aborted_ || !Request_.Current())
				return { TModalResult::Aborted, {} };
			const int ShowCommand = TStringListDialogAccess::Visibility();
			if (ShowCommand != SW_HIDE)
			{
				if (!SetModalPublicationSubclass<FocusColumn>(GetHandle(), FocusMessage, reinterpret_cast<DWORD_PTR>(this)))
					NativeError("Install checked-items focus observer");
				if (!PostMessageW(GetHandle(), FocusMessage, 0, 0))
					NativeError("Post checked-items initial focus");
			}
			const auto Result = ShowModal(OwnerForm, ShowCommand);
			return { Result, Self && Result == TModalResult::Accepted ? Candidate_ : std::nullopt };
		}

		void Abort()
		{
			Aborted_ = true;
			if (GetDialogActive())
				TFormAccess::AbortModal(*this);
		}

	private:
		static constexpr UINT FocusMessage = WM_APP + 0xE79;

		static LRESULT CALLBACK FocusColumn(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			if (Message == FocusMessage || Message == WM_NCDESTROY)
			{
				if (!RemoveModalPublicationSubclass<FocusColumn>(Window, Id))
					FatalNativeCleanup();
				if (Message == FocusMessage)
				{
					auto& Dialog = *reinterpret_cast<TCheckedItemsDialog*>(Data);
					try
					{
						TWinControl* Field = Dialog.List_;
						if (!Dialog.Draft_.Count())
							Field = Dialog.AddButton_;
						else if (Dialog.Request_.Key == "property:Items")
							Field = Dialog.Label_;
						else if (Dialog.Request_.Key == "property:DisabledIndices")
							Field = Dialog.Enabled_;
						else if (Dialog.Request_.Key == "property:SelectedIndices")
							Field = Dialog.Selected_;
						TFormAccess::Focus(*Field, Field->GetHandle());
					}
					catch (...)
					{
						TCollectionAccess::Report(Dialog, std::current_exception());
					}
					return 0;
				}
			}
			return DefSubclassProc(Window, Message, W, L);
		}

		template<class T>
		T& Add(std::wstring_view Text, int X, int Y, int W, int H)
		{
			auto& Control = Create<T>();
			Control.Parent = this;
			Control.SetCaption(std::wstring(Text));
			Control.SetGeometry(TChildGeometry{ { X, Y }, W, H });
			return Control;
		}

		template<class F>
		TButton& Button(std::wstring_view Text, int X, int Y, F Action)
		{
			auto& Control = Add<TButton>(Text, X, Y, 98, 28);
			Control.SetName(Text == L"Move up" ? "MoveUp" : Text == L"Move down" ? "MoveDown" : Detail::Utf8(Text));
			Control.GetOnClick().BindRuntime(*this,
				[Action](TComponent&)
				{
					Action();
				});
			return Control;
		}

		void Project(std::optional<std::size_t> Index)
		{
			const auto Values = Draft_.Values();
			std::vector<std::wstring_view> Labels;
			Labels.reserve(Draft_.Count());
			for (const auto& Label : Values.Items.GetValues())
				Labels.push_back(Label);
			List_->SetItems(Labels, SingletonListIndex(Index), Values.Sets.Checked, Values.Sets.Grayed, {});
		}

		void Refresh(std::optional<std::size_t> Index)
		{
			Project(Index);
			Select();
		}

		void Select()
		{
			const auto I = List_->GetCurrentIndex();
			Updating_ = true;

			struct TEnd
			{
				bool& Flag;

				~TEnd()
				{
					Flag = false;
				}
			} End{ Updating_ };

			AddButton_->Enabled = Draft_.Count() < INT_MAX;
			Label_->SetMaxLength(INT_MAX);
			Label_->Enabled = I.has_value();
			Enabled_->Enabled = I.has_value();
			Selected_->Enabled = I.has_value();
			Remove_->Enabled = I.has_value();
			Up_->Enabled = I && *I > 0;
			Down_->Enabled = I && *I + 1 < Draft_.Count();
			Label_->SetText(I ? Draft_.Row(*I).Label : L"");
			Enabled_->Checked = I && Draft_.Row(*I).Enabled;
			Selected_->Checked = I && Draft_.Row(*I).Selected;
		}

		void Move(int Delta)
		{
			if (const auto I = List_->GetCurrentIndex())
			{
				const auto To = static_cast<std::size_t>(static_cast<int>(*I) + Delta);
				Draft_.Move(*I, To);
				Refresh(To);
			}
		}

		void Accept()
		{
			const TComponentRef<TCheckedItemsDialog> Self(*this);
			if (!Request_.Current())
			{
				Abort();
				return;
			}
			const auto Values = Draft_.Values();
			auto Value = Original_;
			Value.Items = Values.Items;
			Value.CheckedIndices = Values.Sets.Checked;
			Value.GrayedIndices = Values.Sets.Grayed;
			Value.DisabledIndices = Values.Sets.Disabled;
			if (Value.SelectedIndices)
				Value.SelectedIndices = Values.Selection;
			auto Candidate = TPropertyDialogValue(std::move(Value));
			auto Result = Request_.TryAccept(Candidate);
			if (!Self)
				return;
			if (!Result.Accepted)
			{
				Status_->SetCaption(std::move(Result.Error));
				return;
			}
			Candidate_ = std::move(Candidate);
			FinishModal(TModalResult::Accepted);
		}

		TPropertyDialogRequest Request_;
		TCheckedItemsEditValue Original_;
		TCheckedItemDraft Draft_;
		std::optional<TPropertyDialogValue> Candidate_;
		TCheckListBox* List_{};
		TTextEdit* Label_{};
		TCheckBox* Enabled_{};
		TCheckBox* Selected_{};
		TButton* Ok_{};
		TButton* Cancel_{};
		TButton* AddButton_{};
		TButton* Remove_{};
		TButton* Up_{};
		TButton* Down_{};
		TLabel* Status_{};
		bool Updating_ = false, Aborted_ = false;
	};
} // namespace Detail
