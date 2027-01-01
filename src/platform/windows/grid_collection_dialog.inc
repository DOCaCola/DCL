namespace Detail
{
	class TGridCollectionDialog final : public TForm
	{
		struct TRow
		{
			std::string Id;
			std::wstring Name;
			TGridSizeStyle Style = TGridSizeStyle::Percent;
			std::array<std::wstring, 4> Values{};
		};

	public:
		TGridCollectionDialog(TConstructionKey K, const TPropertyDialogRequest& Request, const TPropertyDialogValue& Value)
			: TForm(K)
			, Request_(Request)
			, Tracks_(std::holds_alternative<TGridTracks>(Value))
		{
			Caption = !Tracks_ ? L"Control Collection" : Request.Key.ends_with("RowCollection") ? L"Row Collection" : L"Column Collection";
			SetGeometry(TFormGeometry{ { 0, 0 }, { 520, 316 } });
			if (Tracks_)
			{
				for (const auto& Track : std::get<TGridTracks>(Value).GetValues())
				{
					TRow Row;
					Row.Style = Track.SizeStyle;
					Row.Values[0] = Wide(GridTrackText(Track.Value));
					Rows_.push_back(std::move(Row));
				}
			}
			else
			{
				for (const auto& Child : std::get<TGridChildEdits>(Value).GetValues())
				{
					const auto& Cell = Child.Cell;
					Rows_.push_back({ Child.Id, Child.Name, {},
						{ std::to_wstring(Cell.Column), std::to_wstring(Cell.Row), std::to_wstring(Cell.ColumnSpan),
							std::to_wstring(Cell.RowSpan) } });
				}
			}
			List_ = &Add<TListBox>(L"", 12, 12, 212, 222);
			List_->SetName("Rows");
			List_->GetOnSelectionChange().BindRuntime(*this,
				[this](TComponent&)
				{
					if (!Updating_)
						Select(List_->GetCurrentIndex());
				});
			if (Tracks_)
			{
				Add<TLabel>(L"Size style", 238, 12, 110, 24);
				Style_ = &Add<TComboBox>(L"", 350, 12, 150, 26);
				Style_->SetName("SizeStyle");
				Style_->SetAccessibleName(TExplicitAccessibleText{ L"Size style" });
				Style_->GetOnSelectionChange().BindRuntime(*this,
					[this](TComponent&)
					{
						if (!Updating_ && Current_)
							Rows_[*Current_].Style = static_cast<TGridSizeStyle>(Style_->GetCurrentIndex().value());
					});
				Button(L"Add", 238, 184,
					[this]
					{
						TRow Row;
						Row.Values[0] = L"50";
						Rows_.push_back(std::move(Row));
						Refresh(Rows_.size() - 1);
					});
				Remove_ = &Button(L"Remove", 375, 184,
					[this]
					{
						auto I = *Current_;
						Rows_.erase(Rows_.begin() + I);
						Refresh(std::min(I, Rows_.size() - 1));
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
			}
			constexpr std::array Labels{ L"Column", L"Row", L"Column span", L"Row span" };
			for (std::size_t I = 0; I < (Tracks_ ? 1 : 4); ++I)
			{
				const int Y = 12 + 36 * static_cast<int>(I + (Tracks_ ? 1 : 0));
				const auto Label = Tracks_ ? L"Value" : Labels[I];
				Add<TLabel>(Label, 238, Y, 110, 24);
				auto& Field = Add<TTextEdit>(L"", 350, Y, 150, 26);
				Fields_[I] = &Field;
				Field.SetAccessibleName(TExplicitAccessibleText{ Label });
				constexpr std::array Names{ "Column", "Row", "ColumnSpan", "RowSpan" };
				Field.SetName(Tracks_ ? "Value" : Names[I]);
				Field.GetOnEditChange().BindRuntime(*this,
					[this, I](TComponent&)
					{
						if (!Updating_ && Current_)
							Rows_[*Current_].Values[I] = Fields_[I]->GetEditText();
					});
			}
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
		}

		TPropertyDialogResult Execute(TForm& Owner)
		{
			const TComponentRef<TGridCollectionDialog> Self(*this);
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
			auto Geometry = std::get<TChildGeometry>(Child.GetGeometry());
			Geometry.Position = { X, Y };
			if (Geometry.Width)
				Geometry.Width = W;
			if (Geometry.Height)
				Geometry.Height = H;
			Child.SetGeometry(Geometry);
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

		void Refresh(std::optional<std::size_t> Index)
		{
			std::vector<std::wstring> Labels;
			for (const auto& Row : Rows_)
				Labels.push_back(Tracks_ ? L"Track " + std::to_wstring(Labels.size() + 1) : Row.Name);
			std::vector<std::wstring_view> Views(Labels.begin(), Labels.end());
			Updating_ = true;
			List_->SetItems(Views, Index);
			Select(Index);
		}

		void Select(std::optional<std::size_t> Index)
		{
			Updating_ = true;
			Current_ = Index;
			for (std::size_t I = 0; I < (Tracks_ ? 1 : 4); ++I)
			{
				Fields_[I]->Enabled = Index.has_value();
				Fields_[I]->SetText(Index ? Rows_[*Index].Values[I] : L"");
			}
			if (Tracks_)
			{
				constexpr std::array<std::wstring_view, 3> Modes{ L"Absolute", L"Percent", L"Auto" };
				Style_->SetItems(Modes, Index ? std::optional{ static_cast<std::size_t>(Rows_[*Index].Style) } : std::nullopt);
				Remove_->Enabled = Rows_.size() > 1;
				Up_->Enabled = Index && *Index > 0;
				Down_->Enabled = Index && *Index + 1 < Rows_.size();
			}
			Updating_ = false;
		}

		void Move(int Delta)
		{
			const auto Next = static_cast<std::size_t>(static_cast<std::ptrdiff_t>(*Current_) + Delta);
			std::swap(Rows_[*Current_], Rows_[Next]);
			Refresh(Next);
		}

		void Accept()
		{
			if (!Request_.Current())
			{
				Abort();
				return;
			}
			TPropertyDialogValue Value;
			try
			{
				if (Tracks_)
				{
					std::vector<TGridTrack> Tracks;
					for (const auto& Row : Rows_)
						Tracks.push_back({ Row.Style, ParseGridTrackValue(Utf8(Row.Values[0])) });
					Value = TGridTracks(Tracks);
				}
				else
				{
					std::vector<TGridChildEdit> Children;
					for (const auto& Row : Rows_)
					{
						std::array<int, 4> Bounds{};
						for (std::size_t I = 0; I < 4; ++I)
						{
							const auto Text = Utf8(Row.Values[I]);
							const auto [End, Error] = std::from_chars(Text.data(), Text.data() + Text.size(), Bounds[I]);
							if (Error != std::errc{} || End != Text.data() + Text.size() || Bounds[I] < (I < 2 ? 0 : 1))
								throw std::invalid_argument("Use nonnegative cells and positive spans.");
						}
						Children.push_back({ Row.Id, Row.Name, { Bounds[0], Bounds[1], Bounds[2], Bounds[3] } });
					}
					Value = TGridChildEdits(Children);
				}
			}
			catch (const std::invalid_argument& Error)
			{
				Status_->SetCaption(Wide(Error.what()));
				return;
			}
			const TComponentRef<TGridCollectionDialog> Self(*this);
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
		bool Tracks_, Updating_ = false, Aborted_ = false;
		std::vector<TRow> Rows_;
		std::optional<std::size_t> Current_;
		std::optional<TPropertyDialogValue> Candidate_;
		TListBox* List_;
		TComboBox* Style_{};
		std::array<TTextEdit*, 4> Fields_{};
		TButton *Ok_, *Cancel_, *Up_{}, *Down_{}, *Remove_{};
		TLabel* Status_;
	};
} // namespace Detail
