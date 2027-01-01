namespace Detail
{
	class TGridRecordFields final : public TStringGrid
	{
	public:
		using TStringGrid::TStringGrid;
		bool Records = false;
		bool Columns = false;
		bool Header = false;
		bool Gesture = false;
		bool Series = false;
		bool Scale = false;
		bool Reference = false;
		inline static constexpr std::array<std::wstring_view, 4> ColumnAlignments{ L"Left", L"Right", L"Center", L"Automatic" };
		inline static constexpr std::array<std::wstring_view, 3> Alignments{ L"Left", L"Right", L"Center" };
		inline static constexpr std::array<std::wstring_view, 3> EditStyles{ L"Simple", L"PickList", L"Ellipsis" };

	protected:
		HWND CreateCellEditor(TGridCoord Cell, const RECT& Bounds, const std::wstring& Text) override
		{
			if (Columns)
			{
				if (Cell.Col == 3)
					return CreatePickEditor(Bounds, TStringList(ColumnAlignments), Text, true);
				if (Cell.Col == 12)
					return CreatePickEditor(Bounds, TStringList(DataGridFooterNames), Text, true);
				if (Cell.Col == 11)
					return CreatePickEditor(Bounds, TStringList(DataGridPresentationNames), Text, true);
				if (Cell.Col == 10)
					return CreatePickEditor(Bounds, TStringList(DataGridEditorNames), Text, true);
				if (Cell.Col == 7)
					return CreatePickEditor(Bounds, TStringList(DataGridKindNames), Text, true);
				if (Cell.Col == 4 || Cell.Col == 5 || Cell.Col == 9 || (Cell.Col >= 14 && Cell.Col <= 18))
					return CreatePickEditor(Bounds, TStringList(std::array<std::wstring_view, 2>{ L"True", L"False" }), Text, true);
				return TStringGrid::CreateCellEditor(Cell, Bounds, Text);
			}
			if (Series || Scale)
			{
				if (Series && Cell.Col == 2)
					return CreatePickEditor(Bounds, TStringList(std::array<std::wstring_view, 2>{ L"True", L"False" }), Text, true);
				if (Series && Cell.Col == 3)
					return CreatePickEditor(Bounds, TStringList(std::array<std::wstring_view, 2>{ L"Solid", L"Dashed" }), Text, true);
				if (Scale && Cell.Col == 0)
					return CreatePickEditor(Bounds, TStringList(std::array<std::wstring_view, 2>{ L"Fixed", L"Automatic" }), Text, true);
				return TStringGrid::CreateCellEditor(Cell, Bounds, Text);
			}
			if (Records || Gesture || Reference)
				return TStringGrid::CreateCellEditor(Cell, Bounds, Text);
			if (Cell.Col == (Header ? 4 : 2))
				return CreatePickEditor(Bounds, TStringList(Header ? Alignments : EditStyles), Text, true);
			if (Cell.Col == (Header ? 6 : 3))
				return CreatePickEditor(Bounds, TStringList(std::array<std::wstring_view, 2>{ L"True", L"False" }), Text, true);
			return TStringGrid::CreateCellEditor(Cell, Bounds, Text);
		}
	};

	class TGridRecordsDialog final : public TForm
	{
	public:
		TGridRecordsDialog(TConstructionKey K, const TPropertyDialogRequest& Request, const TPropertyDialogValue& Value)
			: TForm(K)
			, Request_(Request)
			, Headers_(std::holds_alternative<TGridCellsEditValue>(Value) ? std::get<TGridCellsEditValue>(Value).Headers : TStringList{})
			, Columns_(std::holds_alternative<TDataGridColumns>(Value))
			, Header_(std::holds_alternative<THeaderSections>(Value))
			, Gesture_(std::holds_alternative<TGestureDefinitions>(Value))
			, Series_(std::holds_alternative<TTrendSeries>(Value))
			, Scale_(std::holds_alternative<TTrendScale>(Value))
			, Reference_(std::holds_alternative<TOptionalTrendReferenceLine>(Value))
			, Grid_(Create<TGridRecordFields>())
			, Status_(Create<TLabel>())
		{
			Caption = std::wstring(Headers_.GetCount() ? L"Rows Editor"
							  : Reference_             ? L"Reference Line Editor"
							  : Series_                ? L"Trend Series Editor"
							  : Scale_                 ? L"Trend Scale Editor"
							  : Gesture_               ? L"Custom Gesture Editor"
							  : Columns_               ? L"Columns Editor"
							  : Header_                ? L"Sections Editor"
													   : L"Item Properties Editor") +
				L" - " + Request.Title;
			SetGeometry(TFormGeometry{ { 0, 0 }, { 750, 330 } });
			SetPadding({ 8, 8, 8, 8 });
			auto& Footer = Create<TPanel>();
			Footer.Parent = this;
			Footer.SetGeometry(TChildGeometry{ { 0, 0 }, 700, 30 });
			Footer.Align = TAlign::Bottom;
			auto Button = [&](const wchar_t* Label, TAlign Align, auto Action)
			{
				auto& B = Create<TButton>();
				B.Parent = &Footer;
				B.Caption = Label;
				B.Align = Align;
				B.AlignWithMargins = true;
				B.GetOnClick().BindRuntime(*this,
					[Action](TComponent&)
					{
						Action();
					});
				return &B;
			};
			auto* Cancel = Button(L"Cancel", TAlign::Right,
				[this]
				{
					FinishModal(TModalResult::Cancelled);
				});
			auto* Ok = Button(L"OK", TAlign::Right,
				[this]
				{
					Accept();
				});
			SetDefaultButton(TComponentRef<TButton>(*Ok));
			SetCancelButton(TComponentRef<TButton>(*Cancel));
			if (!Scale_)
			{
				Button(L"Add", TAlign::Left,
					[this]
					{
						Add();
					});
				Button(L"Remove", TAlign::Left,
					[this]
					{
						Remove();
					});
			}
			if (Headers_.GetCount() || Columns_ || Header_ || Series_)
			{
				Button(L"Move up", TAlign::Left,
					[this]
					{
						Move(-1);
					});
				Button(L"Move down", TAlign::Left,
					[this]
					{
						Move(1);
					});
			}
			else if (!Gesture_ && !Scale_ && !Reference_)
				Button(L"Pick list...", TAlign::Left,
					[this]
					{
						EditList();
					});
			Status_.Parent = this;
			Status_.Align = TAlign::Bottom;
			Grid_.Parent = this;
			Grid_.Align = TAlign::Client;
			Grid_.Records = Headers_.GetCount() != 0;
			Grid_.Columns = Columns_;
			Grid_.Header = Header_;
			Grid_.Gesture = Gesture_;
			Grid_.Series = Series_;
			Grid_.Scale = Scale_;
			Grid_.Reference = Reference_;
			Grid_.FixedCols = 0;
			Grid_.ColCount = Grid_.Records ? static_cast<int>(Headers_.GetCount())
				: Scale_                   ? 3
				: Series_                  ? 6
				: Gesture_                 ? 5
				: Columns_                 ? 21
				: Header_                  ? 7
										   : 4;
			Grid_.DefaultColWidth = Grid_.Records ? 150 : 96;
			Grid_.Options = Grid_.GetOptions() | TGridOption::Editing | TGridOption::Tabs | TGridOption::ColSizing;
			if (Grid_.Records)
			{
				const auto& Records = std::get<TGridCellsEditValue>(Value);
				Grid_.Rows[0] = Headers_;
				Count_ = Records.Rows;
				Grid_.RowCount = std::max(2, Count_ + 1);
				for (int R = 1; R <= Count_; ++R)
					for (int C = 0; C < Records.Columns; ++C)
						Grid_.SetCell(C, R, Records.Cells.GetValues()[static_cast<size_t>(R - 1) * Records.Columns + C]);
			}
			else if (Reference_)
			{
				Grid_.Rows[0] = TStringList(std::array<std::wstring_view, 4>{ L"Percent", L"Line color", L"Label", L"Label color" });
				if (const auto& Ref = std::get<TOptionalTrendReferenceLine>(Value))
				{
					Add();
					SetFields(std::array{
						Wide(TrendNumberText(Ref->Percent)), ColorValueText(Ref->LineColor), Ref->Label, ColorValueText(Ref->LabelColor) });
				}
			}
			else if (Series_)
			{
				Grid_.Rows[0] = TStringList(
					std::array<std::wstring_view, 6>{ L"Line color", L"Fill color", L"Filled", L"Line style", L"Width", L"Fill opacity (%)" });
				for (const auto& Style : std::get<TTrendSeries>(Value))
				{
					Add();
					SetFields(std::array<std::wstring, 6>{ ColorValueText(Style.LineColor), ColorValueText(Style.FillColor),
						Style.Filled ? L"True" : L"False", Style.LineStyle == TTrendLineStyle::Solid ? L"Solid" : L"Dashed",
						std::to_wstring(Style.LineWidth), std::to_wstring(Style.FillOpacity) });
				}
			}
			else if (Scale_)
			{
				Grid_.Rows[0] = TStringList(std::array<std::wstring_view, 3>{ L"Mode", L"Minimum", L"Maximum" });
				const auto& Scale = std::get<TTrendScale>(Value);
				Add();
				SetFields(std::array<std::wstring, 3>{ Scale.Mode == TTrendScaleMode::Fixed ? L"Fixed" : L"Automatic",
					Wide(TrendNumberText(Scale.Minimum)), Wide(TrendNumberText(Scale.Maximum)) });
			}
			else if (Gesture_)
			{
				Grid_.Rows[0] = TStringList(std::array<std::wstring_view, 5>{ L"ID", L"Name", L"Deviation", L"Error margin", L"Path (x,y pairs)" });
				Grid_.SetColWidth(4, 300);
				for (const auto& G : std::get<TGestureDefinitions>(Value).GetValues())
				{
					Add();
					std::wstring Path;
					for (auto P : G.Points)
					{
						if (!Path.empty())
							Path += L' ';
						Path += std::to_wstring(P.X) + L"," + std::to_wstring(P.Y);
					}
					SetFields(std::array{ std::to_wstring(G.GestureID), G.Name, std::to_wstring(G.Deviation), std::to_wstring(G.ErrorMargin), Path });
				}
			}
			else if (Columns_)
			{
				constexpr std::array Widths{ 106, 58, 76, 86, 56, 56, 46, 90, 120, 78, 118, 120, 105, 110, 78, 88, 72, 115, 98, 96, 220 };
				for (int I = 0; I < static_cast<int>(Widths.size()); ++I)
					Grid_.SetColWidth(I, Widths[I]);
				Grid_.Rows[0] = TStringList(std::array<std::wstring_view, 21>{ L"Caption", L"Width", L"Min width", L"Alignment", L"Visible",
					L"Frozen", L"Field", L"Kind", L"Format", L"Wrap text", L"Editor", L"Presentation", L"Footer", L"Footer text", L"Enabled",
					L"Selectable", L"Empty", L"Vertical header", L"Allow filter", L"Image field", L"Hint" });
				for (const auto& C : std::get<TDataGridColumns>(Value).GetValues())
				{
					Add();
					SetFields(std::array<std::wstring, 21>{ C.Caption, std::to_wstring(C.Width), std::to_wstring(C.MinWidth),
						C.Alignment ? std::wstring(Alignment.at(static_cast<unsigned>(*C.Alignment))) : L"Automatic", C.Visible ? L"True" : L"False",
						C.Frozen ? L"True" : L"False", std::to_wstring(C.Field), std::wstring(DataGridKindNames.at(static_cast<unsigned>(C.Kind))),
						C.Format, C.WordWrap ? L"True" : L"False", std::wstring(DataGridEditorNames.at(static_cast<unsigned>(C.Editor))),
						std::wstring(DataGridPresentationNames.at(static_cast<unsigned>(C.Presentation))),
						std::wstring(DataGridFooterNames.at(static_cast<unsigned>(C.Footer))), C.FooterText, C.Enabled ? L"True" : L"False",
						C.Selectable ? L"True" : L"False", C.Empty ? L"True" : L"False", C.VerticalHeader ? L"True" : L"False",
						C.AllowFilter ? L"True" : L"False", std::to_wstring(C.ImageField), C.Hint });
				}
			}
			else if (Header_)
			{
				Grid_.Rows[0] = TStringList(
					std::array<std::wstring_view, 7>{ L"Text", L"Width", L"Min width", L"Max width", L"Alignment", L"Image index", L"Allow click" });
				for (const auto& S : std::get<THeaderSections>(Value).GetValues())
				{
					Add();
					const std::array<std::wstring, 7> Fields{ S.Text, std::to_wstring(S.Width), std::to_wstring(S.MinWidth),
						std::to_wstring(S.MaxWidth), std::wstring(Alignment.at(static_cast<unsigned>(S.Alignment))), std::to_wstring(S.ImageIndex),
						S.AllowClick ? L"True" : L"False" };
					SetFields(Fields);
				}
			}
			else
			{
				Grid_.Rows[0] = TStringList(std::array<std::wstring_view, 4>{ L"Key", L"Edit mask", L"Edit style", L"Read only" });
				for (const auto& P : std::get<TValueItemProps>(Value).GetValues())
				{
					Add();
					const std::array<std::wstring, 4> Fields{ P.Key, P.EditMask, std::wstring(Styles.at(static_cast<unsigned>(P.EditStyle))),
						P.ReadOnly ? L"True" : L"False" };
					SetFields(Fields);
					Lists_.back() = P.PickList;
				}
			}
			Grid_.RowCount = std::max(2, Count_ + 1);
			Grid_.Enabled = Count_ != 0;
			if (Count_)
				Grid_.SelectCell({ 0, 1 });
		}

		TPropertyDialogResult Execute(TForm& Owner)
		{
			SetBorderStyle(TFormBorderStyle::Dialog);
			SetPlacement(TFormPlacement::CenterOwner);
			SetWindowOwner(TComponentRef<TForm>(Owner));
			if (!Request_.Current())
				return { TModalResult::Aborted, {} };
			auto Result = ShowModal(Owner, TStringListDialogAccess::Visibility());
			return { Result, Result == TModalResult::Accepted ? Candidate_ : std::nullopt };
		}

		void Abort()
		{
			if (GetDialogActive())
				TFormAccess::AbortModal(*this);
		}

	private:
		static constexpr auto& Alignment = TGridRecordFields::Alignments;
		static constexpr auto& Styles = TGridRecordFields::EditStyles;

		template<std::size_t N>
		void SetFields(const std::array<std::wstring, N>& Fields)
		{
			std::array<std::wstring_view, N> V;
			std::ranges::copy(Fields, V.begin());
			Grid_.SetRowValues(Count_, TStringList(V));
		}

		void Add()
		{
			if (Reference_ && Count_)
				return;
			Grid_.EndEdit(true);
			++Count_;
			Grid_.Enabled = true;
			Grid_.RowCount = Count_ + 1;
			Grid_.SelectCell({ 0, Count_ });
			if (Reference_)
			{
				const TTrendReferenceLine Ref;
				SetFields(std::array{ Wide(TrendNumberText(Ref.Percent)), ColorValueText(Ref.LineColor), Ref.Label, ColorValueText(Ref.LabelColor) });
				return;
			}
			if (Scale_ || Grid_.Records)
				return;
			if (Series_)
			{
				Grid_.Rows[Count_] =
					TStringList(std::array<std::wstring_view, 6>{ L"System: Window text", L"System: Light", L"False", L"Solid", L"1", L"100" });
			}
			else if (Gesture_)
			{
				int Id = -1;
				for (int R = 1; R < Count_; ++R)
				{
					if (Grid_.GetCell(0, R) == std::to_wstring(Id))
					{
						--Id;
						R = 0;
					}
				}
				SetFields(std::array<std::wstring, 5>{ std::to_wstring(Id), L"Gesture" + std::to_wstring(-Id), L"20", L"20", L"0,0 100,0" });
			}
			else if (Columns_)
				Grid_.Rows[Count_] = TStringList(std::array<std::wstring_view, 21>{ L"", L"100", L"24", L"Automatic", L"True", L"False", L"-1",
					L"Text", L"", L"False", L"Automatic", L"Text", L"None", L"", L"True", L"True", L"False", L"False", L"True", L"-1", L"" });
			else if (Header_)
				Grid_.Rows[Count_] = TStringList(std::array<std::wstring_view, 7>{ L"", L"50", L"0", L"10000", L"Left", L"-1", L"True" });
			else
			{
				Grid_.Rows[Count_] = TStringList(std::array<std::wstring_view, 4>{ L"", L"", L"Simple", L"False" });
				Lists_.emplace_back();
			}
		}

		void Remove()
		{
			if (!Count_)
				return;
			Grid_.EndEdit(false);
			int I = Grid_.GetRow();
			if (!Grid_.Records && !Columns_ && !Header_ && !Gesture_ && !Series_ && !Scale_ && !Reference_)
				Lists_.erase(Lists_.begin() + I - 1);
			for (int R = I; R < Count_; ++R)
				Grid_.SetRowValues(R, Grid_.GetRowValues(R + 1));
			Grid_.SetRowValues(Count_, {});
			--Count_;
			Grid_.RowCount = std::max(2, Count_ + 1);
			Grid_.Enabled = Count_ != 0;
		}

		void Move(int By)
		{
			const int R = Grid_.GetRow();
			if (R + By >= 1 && R + By <= Count_)
			{
				Grid_.EndEdit(true);
				Grid_.MoveRow(R, R + By);
			}
		}

		void EditList()
		{
			if (!Count_)
				return;
			const auto I = Grid_.GetRow() - 1;
			auto Editor = MakeComponent<TStringListDialog>(TConstructionContext(GetContext()));
			TStringListDialogOptions O;
			O.Title = L"Pick List";
			O.Value = Lists_.at(I);
			O.Current = Request_.Current;
			const auto Result = Editor->Execute(*this, O, TStringListDialogAccess::Visibility());
			if (Result.Value)
				Lists_[I] = *Result.Value;
		}

		void Accept()
		{
			if (!Request_.Current())
			{
				Abort();
				return;
			}
			Grid_.EndEdit(true);
			try
			{
				TOptionalTrendReferenceLine Reference;
				TTrendScale Scale;
				TTrendSeries Series;
				std::vector<TGestureDefinition> Gestures;
				std::vector<TDataGridColumn> Columns;
				std::vector<THeaderSection> Sections;
				std::vector<TValueItemProp> Props;
				std::vector<std::wstring> Text;
				for (int R = 1; R <= Count_; ++R)
				{
					auto S = [&](int C)
					{
						return Grid_.GetCell(C, R);
					};
					if (Grid_.Records)
					{
						for (int I = 0; I < Grid_.GetColCount(); ++I)
							Text.push_back(S(I));
						continue;
					}
					auto N = [&](int C)
					{
						const auto T = S(C);
						std::size_t Used = 0;
						int V = std::stoi(T, &Used);
						if (Used != T.size())
							throw std::invalid_argument("Expected an integer");
						return V;
					};
					auto B = [&](int C)
					{
						auto T = S(C);
						if (T == L"True")
							return true;
						if (T == L"False")
							return false;
						throw std::invalid_argument("Expected True or False");
					};
					auto Choice = [&](int C, const auto& Choices)
					{
						auto It = std::ranges::find(Choices, S(C));
						if (It == Choices.end())
							throw std::invalid_argument("Invalid choice");
						return static_cast<int>(It - Choices.begin());
					};
					const auto Color = [&](int Col) -> TColorValue
					{
						const auto Text = S(Col);
						if (auto Rgb = ColorHexInput(Text))
							return *Rgb;
						for (const auto& Role : ColorRoleChoices)
							if (Text == Role.Label || Text == ColorValueText(Role.Value))
								return Role.Value;
						throw std::invalid_argument("Enter #RRGGBB or a system color name.");
					};
					if (Reference_)
					{
						Reference = TTrendReferenceLine{ ParseTrendNumber(Utf8(S(0))), Color(1), S(2), Color(3) };
					}
					else if (Series_)
					{
						const auto Line = Choice(3, std::array<std::wstring_view, 2>{ L"Solid", L"Dashed" });
						Series.push_back({ Color(0), Color(1), B(2), static_cast<TTrendLineStyle>(Line), N(4), N(5) });
					}
					else if (Scale_)
					{
						const auto Number = [&](int Col)
						{
							return ParseTrendNumber(Utf8(S(Col)));
						};
						Scale.Mode = static_cast<TTrendScaleMode>(Choice(0, std::array<std::wstring_view, 2>{ L"Fixed", L"Automatic" }));
						Scale.Minimum = Number(1);
						Scale.Maximum = Number(2);
					}
					else if (Gesture_)
					{
						TGestureDefinition G{ N(0), S(1), N(2), N(3) };
						std::wistringstream Path(S(4));
						while (Path >> std::ws && !Path.eof())
						{
							int X, Y;
							wchar_t Comma;
							if (!(Path >> X >> Comma >> Y) || Comma != L',')
								throw std::invalid_argument("Enter space-separated x,y pairs.");
							G.Points.push_back({ X, Y });
						}
						Gestures.push_back(std::move(G));
					}
					else if (Columns_)
					{
						const auto A = Choice(3, TGridRecordFields::ColumnAlignments);
						Columns.push_back({ S(0), N(1), N(2), A == 3 ? std::nullopt : std::optional{ static_cast<THeaderAlignment>(A) }, B(4), B(5),
							N(6), static_cast<TDataGridColumnKind>(Choice(7, DataGridKindNames)), S(8), B(9),
							static_cast<TDataGridEditor>(Choice(10, DataGridEditorNames)),
							static_cast<TDataGridPresentation>(Choice(11, DataGridPresentationNames)),
							static_cast<TDataGridFooter>(Choice(12, DataGridFooterNames)), S(13), B(14), B(15), B(16), B(17), B(18), N(19), S(20) });
					}
					else if (Header_)
						Sections.push_back({ S(0), N(1), N(2), N(3), static_cast<THeaderAlignment>(Choice(4, Alignment)), N(5), B(6) });
					else
						Props.push_back({ S(0), S(1), static_cast<TValueEditStyle>(Choice(2, Styles)), Lists_[R - 1], B(3) });
				}
				TPropertyDialogValue V = Grid_.Records ? TPropertyDialogValue(TGridCellsEditValue{ Grid_.GetColCount(), Count_,
															 TStringList(std::vector<std::wstring_view>(Text.begin(), Text.end())), Headers_ })
					: Reference_                       ? TPropertyDialogValue(Reference)
					: Series_                          ? TPropertyDialogValue(std::move(Series))
					: Scale_                           ? TPropertyDialogValue(Scale)
					: Gesture_                         ? TPropertyDialogValue(TGestureDefinitions(Gestures))
					: Columns_                         ? TPropertyDialogValue(TDataGridColumns(Columns))
					: Header_                          ? TPropertyDialogValue(THeaderSections(Sections))
													   : TPropertyDialogValue(TValueItemProps(Props));
				const TComponentRef<TGridRecordsDialog> Self(*this);
				auto Result = Request_.TryAccept(V);
				if (!Self)
					return;
				if (!Result.Accepted)
				{
					Status_.Caption = Result.Error;
					return;
				}
				Candidate_ = std::move(V);
				FinishModal(TModalResult::Accepted);
			}
			catch (const std::invalid_argument& E)
			{
				Status_.Caption = Wide(E.what());
			}
			catch (const std::out_of_range&)
			{
				Status_.Caption = L"A number is outside its valid range.";
			}
		}

		TPropertyDialogRequest Request_;
		TStringList Headers_;
		bool Columns_;
		bool Header_;
		bool Gesture_;
		bool Series_;
		bool Scale_;
		bool Reference_;
		int Count_ = 0;
		TGridRecordFields& Grid_;
		TLabel& Status_;
		std::vector<TStringList> Lists_;
		std::optional<TPropertyDialogValue> Candidate_;
	};
} // namespace Detail
