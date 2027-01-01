namespace Detail
{
	class TGridCellsDialog final : public TForm
	{
	public:
		TGridCellsDialog(TConstructionKey Key, const TPropertyDialogRequest& Request, const TGridCellsEditValue& Value)
			: TForm(Key)
			, Request_(Request)
			, Cells_(Create<TStringGrid>())
			, Status_(Create<TLabel>())
		{
			SetCaption(L"Cells Editor - " + Request.Title);
			SetGeometry(TFormGeometry{ { 0, 0 }, { 540, 340 } });
			SetPadding({ 8, 8, 8, 8 });
			auto& Footer = Create<TPanel>();
			Footer.Parent = this;
			Footer.SetGeometry(TChildGeometry{ { 0, 0 }, 300, 32 });
			Footer.Align = TAlign::Bottom;
			auto Button = [&](std::wstring_view Caption)
			{
				auto& B = Create<TButton>();
				B.Parent = &Footer;
				B.SetCaption(Caption);
				B.Align = TAlign::Right;
				B.AlignWithMargins = true;
				return &B;
			};
			auto* Cancel = Button(L"Cancel");
			Cancel->GetOnClick().BindRuntime(*this,
				[this](TComponent&)
				{
					FinishModal(TModalResult::Cancelled);
				});
			auto* Ok = Button(L"OK");
			Ok->GetOnClick().BindRuntime(*this,
				[this](TComponent&)
				{
					Accept();
				});
			SetDefaultButton(TComponentRef<TButton>(*Ok));
			SetCancelButton(TComponentRef<TButton>(*Cancel));
			Status_.Parent = &Footer;
			Status_.Align = TAlign::Client;
			Cells_.Parent = this;
			Cells_.Align = TAlign::Client;
			Cells_.SetFixedCols(0);
			Cells_.SetFixedRows(0);
			Cells_.SetColCount(Value.Columns);
			Cells_.SetRowCount(Value.Rows);
			Cells_.Options = Cells_.GetOptions() | TGridOption::Editing | TGridOption::Tabs;
			std::size_t I = 0;
			for (const auto& Text : Value.Cells.GetValues())
			{
				Cells_.SetCell(static_cast<int>(I % Value.Columns), static_cast<int>(I / Value.Columns), Text);
				++I;
			}
		}

		TPropertyDialogResult Execute(TForm& Owner)
		{
			SetBorderStyle(TFormBorderStyle::Dialog);
			SetPlacement(TFormPlacement::CenterOwner);
			SetWindowOwner(TComponentRef<TForm>(Owner));
			if (!Request_.Current())
				return { TModalResult::Aborted, {} };
			const auto Result = ShowModal(Owner, TStringListDialogAccess::Visibility());
			return { Result, Result == TModalResult::Accepted ? Candidate_ : std::nullopt };
		}

		void Abort()
		{
			if (GetDialogActive())
				TFormAccess::AbortModal(*this);
		}

	private:
		void Accept()
		{
			if (!Request_.Current())
			{
				Abort();
				return;
			}
			Cells_.EndEdit(true);
			const auto Text = std::get<TStringList>(TStringGrid::StaticClass().FindProperty("Cells")->Get(Cells_));
			TPropertyDialogValue Value = TGridCellsEditValue{ Cells_.GetColCount(), Cells_.GetRowCount(), Text };
			const TComponentRef<TGridCellsDialog> Self(*this);
			auto Result = Request_.TryAccept(Value);
			if (!Self)
				return;
			if (!Result.Accepted)
			{
				Status_.SetCaption(Result.Error);
				return;
			}
			Candidate_ = std::move(Value);
			FinishModal(TModalResult::Accepted);
		}

		TPropertyDialogRequest Request_;
		TStringGrid& Cells_;
		TLabel& Status_;
		std::optional<TPropertyDialogValue> Candidate_;
	};
} // namespace Detail
