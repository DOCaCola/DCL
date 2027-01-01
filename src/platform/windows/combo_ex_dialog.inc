namespace Detail
{
	class TComboExItemsDialog final : public TForm
	{
		using TRow = std::array<std::wstring, 5>;

	public:
		TComboExItemsDialog(TConstructionKey K, const TPropertyDialogRequest& Request, const TComboExEditValue& Value)
			: TForm(K)
			, Request_(Request)
			, Selected_(Value.ItemIndex)
		{
			Caption = L"Combo Items Editor - " + Request.Title;
			SetGeometry(TFormGeometry{ { 0, 0 }, { 520, 316 } });
			for (const auto& R : Value.Items.GetValues())
				Rows_.push_back({ R.Caption, std::to_wstring(R.ImageIndex), std::to_wstring(R.SelectedImageIndex),
					std::to_wstring(R.OverlayImageIndex), std::to_wstring(R.Indent) });
			List_ = &Add<TListBox>(L"", 12, 12, 212, 222);
			List_->SetName("Rows");
			List_->GetOnSelectionChange().BindRuntime(*this,
				[this](TComponent&)
				{
					if (!Updating_)
						Select(List_->GetCurrentIndex());
				});
			constexpr std::wstring_view Labels[]{ L"Caption", L"Image index", L"Selected image", L"Overlay image", L"Indent" };
			for (std::size_t I = 0; I < Fields_.size(); ++I)
			{
				const int Y = 12 + 34 * static_cast<int>(I);
				Add<TLabel>(Labels[I], 238, Y, 114, 24);
				auto& Field = Add<TTextEdit>(L"", 352, Y, 154, 26);
				Fields_[I] = &Field;
				constexpr const char* Names[]{ "ItemCaption", "ImageIndex", "SelectedImageIndex", "OverlayImageIndex", "Indent" };
				Field.SetName(Names[I]);
				Field.SetAccessibleName(TExplicitAccessibleText{ std::wstring(Labels[I]) });
				Field.GetOnEditChange().BindRuntime(*this,
					[this, I](TComponent&)
					{
						if (Updating_ || !Current_)
							return;
						Rows_[*Current_][I] = Fields_[I]->GetEditText();
						if (I == 0)
							Project(Current_);
					});
			}
			Button(L"Add", 238, 184,
				[this]
				{
					Rows_.push_back({ L"", L"-1", L"-1", L"-1", L"0" });
					Refresh(Rows_.size() - 1);
				});
			Remove_ = &Button(L"Remove", 375, 184,
				[this]
				{
					if (!Current_)
						return;
					auto I = *Current_;
					Rows_.erase(Rows_.begin() + I);
					if (Selected_ == I)
						Selected_ = -1;
					else if (Selected_ > static_cast<int>(I))
						--Selected_;
					Refresh(Rows_.empty() ? std::nullopt : std::optional((std::min)(I, Rows_.size() - 1)));
				});
			Up_ = &Button(L"Move up", 238, 218,
				[this]
				{
					Move(-1);
				});
			Down_ = &Button(L"Move down", 375, 218,
				[this]
				{
					Move(1);
				});
			Status_ = &Add<TLabel>(L"", 12, 252, 494, 22);
			Ok_ = &Button(L"OK", 238, 280,
				[this]
				{
					Accept();
				});
			Cancel_ = &Button(L"Cancel", 375, 280,
				[this]
				{
					FinishModal(TModalResult::Cancelled);
				});
			Ok_->ControlId = IDOK;
			Cancel_->ControlId = IDCANCEL;
		}

		TPropertyDialogResult Execute(TForm& Owner)
		{
			const TComponentRef<TComboExItemsDialog> Self(*this);
			SetWindowOwner(TComponentRef<TForm>(Owner));
			SetBorderStyle(TFormBorderStyle::Dialog);
			SetPlacement(TFormPlacement::CenterOwner);
			SetDefaultButton(TComponentRef<TButton>(*Ok_));
			SetCancelButton(TComponentRef<TButton>(*Cancel_));
			Refresh(Rows_.empty() ? std::nullopt : std::optional<std::size_t>(0));
			Visible = false;
			Realize();
			if (!Self || Aborted_ || !Request_.Current())
				return { TModalResult::Aborted, {} };
			const auto R = ShowModal(Owner, TStringListDialogAccess::Visibility());
			return { R, Self && R == TModalResult::Accepted ? Candidate_ : std::nullopt };
		}

		void Abort()
		{
			Aborted_ = true;
			if (GetDialogActive())
				TFormAccess::AbortModal(*this);
		}

	private:
		template<class C>
		C& Add(std::wstring_view Text, int X, int Y, int W, int H)
		{
			auto& Child = Create<C>();
			Child.Parent = this;
			Child.SetCaption(std::wstring(Text));
			Child.SetGeometry(TChildGeometry{ { X, Y }, W, H });
			return Child;
		}

		template<class F>
		TButton& Button(std::wstring_view Text, int X, int Y, F Action)
		{
			auto& B = Add<TButton>(Text, X, Y, 130, 28);
			B.SetName(Text == L"Move up" ? "MoveUp" : Text == L"Move down" ? "MoveDown" : Utf8(Text));
			B.GetOnClick().BindRuntime(*this,
				[Action](TComponent&)
				{
					Action();
				});
			return B;
		}

		void Project(std::optional<std::size_t> I)
		{
			std::vector<std::wstring_view> Names;
			for (auto& R : Rows_)
				Names.push_back(R[0]);
			Updating_ = true;
			List_->SetItems(Names, I);
			Updating_ = false;
		}

		void Select(std::optional<std::size_t> I)
		{
			Updating_ = true;
			Current_ = I;
			for (std::size_t J = 0; J < Fields_.size(); ++J)
			{
				Fields_[J]->Enabled = I.has_value();
				Fields_[J]->SetText(I ? Rows_[*I][J] : L"");
			}
			Remove_->Enabled = I.has_value();
			Up_->Enabled = I && *I > 0;
			Down_->Enabled = I && *I + 1 < Rows_.size();
			Updating_ = false;
		}

		void Refresh(std::optional<std::size_t> I)
		{
			Project(I);
			Select(I);
		}

		void Move(int Delta)
		{
			if (!Current_)
				return;
			const int Old = static_cast<int>(*Current_), Next = Old + Delta;
			if (Next < 0 || Next >= static_cast<int>(Rows_.size()))
				return;
			std::swap(Rows_[Old], Rows_[Next]);
			if (Selected_ == Old)
				Selected_ = Next;
			else if (Selected_ == Next)
				Selected_ = Old;
			Refresh(Next);
		}

		void Accept()
		{
			if (!Request_.Current())
			{
				Abort();
				return;
			}
			std::vector<TComboExItem> Items;
			for (const auto& R : Rows_)
			{
				std::array<int, 4> Numbers{};
				for (std::size_t I = 0; I < 4; ++I)
				{
					const auto Text = Utf8(R[I + 1]);
					const auto [End, Error] = std::from_chars(Text.data(), Text.data() + Text.size(), Numbers[I]);
					if (Error != std::errc{} || End != Text.data() + Text.size() || Numbers[I] < (I == 3 ? 0 : -1))
					{
						Status_->SetCaption(L"Use whole numbers. Images start at -1 and indent starts at 0.");
						return;
					}
				}
				Items.push_back({ R[0], Numbers[0], Numbers[1], Numbers[2], Numbers[3] });
			}
			TPropertyDialogValue Value = TComboExEditValue{ TComboExItems(Items), Selected_ };
			const TComponentRef<TComboExItemsDialog> Self(*this);
			const auto Result = Request_.TryAccept(Value);
			if (!Self)
				return;
			if (!Result.Accepted)
			{
				Status_->SetCaption(Result.Error);
				return;
			}
			Candidate_ = std::move(Value);
			FinishModal(TModalResult::Accepted);
		}

		TPropertyDialogRequest Request_;
		std::vector<TRow> Rows_;
		int Selected_;
		std::optional<std::size_t> Current_;
		std::optional<TPropertyDialogValue> Candidate_;
		bool Updating_ = false, Aborted_ = false;
		TListBox* List_;
		std::array<TTextEdit*, 5> Fields_;
		TButton *Up_, *Down_, *Remove_, *Ok_, *Cancel_;
		TLabel* Status_;
	};
} // namespace Detail
