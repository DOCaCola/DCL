namespace Detail
{
	namespace
	{
		constexpr std::array<std::string_view, 10> GridFields{ "ColCount", "RowCount", "FixedCols", "FixedRows", "DefaultColWidth",
			"DefaultRowHeight", "ColWidths", "RowHeights", "Options", "Cells" };
		constexpr std::array<std::wstring_view, 16> OptionNames{ L"FixedVertLine", L"FixedHorzLine", L"VertLine", L"HorzLine", L"RangeSelect",
			L"RowSelect", L"Editing", L"Tabs", L"ColSizing", L"RowSizing", L"ColMoving", L"RowMoving", L"ThumbTracking", L"DrawFocusSelected",
			L"FixedColClick", L"FixedRowClick" };

		TPropertyDescriptor GridSetProperty(const TPropertyDescriptor& Property, std::span<const std::wstring_view> Names)
		{
			std::vector<TPropertySetMember> Members;
			for (auto Name : Names)
			{
				Members.push_back({ Utf8(Name), std::int64_t{ 1 } << Members.size() });
			}
			return Property.WithSetMembers(std::move(Members)).WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList));
		}

		TStringList EncodeOptions(TGridOptions Options)
		{
			std::vector<std::wstring_view> Names;
			for (std::size_t I = 0; I < OptionNames.size(); ++I)
				if (Options & (1u << I))
					Names.push_back(OptionNames[I]);
			return TStringList(Names);
		}

		TGridOptions DecodeOptions(const TStringList& V)
		{
			unsigned Result = 0;
			for (auto& Name : V.GetValues())
			{
				auto It = std::ranges::find(OptionNames, Name);
				if (It == OptionNames.end())
					throw std::invalid_argument("Unknown grid option name.");
				unsigned Mask = 1u << (It - OptionNames.begin());
				if (Result & Mask)
					throw std::invalid_argument("Duplicate grid option.");
				Result |= Mask;
			}
			return Result;
		}

		TStringList EncodeSizes(const TGridAxis& A)
		{
			if (A.Overrides().empty())
				return {};
			std::vector<std::wstring> V(static_cast<std::size_t>(A.Overrides().rbegin()->first) + 1);
			for (auto [I, N] : A.Overrides())
				V[I] = std::to_wstring(N);
			return StringValues(V);
		}

		void DecodeSizes(TGridAxis& A, const TStringList& V)
		{
			if (V.GetCount() > static_cast<std::size_t>(A.Count))
				throw std::invalid_argument("Extent list exceeds the grid axis.");
			A.SetSizes();
			int I = 0;
			for (const auto& S : V.GetValues())
			{
				if (!S.empty())
				{
					int N = 0;
					for (auto Ch : S)
					{
						if (Ch < L'0' || Ch > L'9' || N > (INT_MAX - (Ch - L'0')) / 10)
							throw std::invalid_argument("Grid extents are positive integers.");
						N = N * 10 + (Ch - L'0');
					}
					if (N == 0)
						throw std::invalid_argument("Grid extents are positive integers.");
					if (N != A.DefaultSize)
						A.SetSize(I, N);
				}
				++I;
			}
		}

		TStringList EncodeCells(const TDataGridModel& M)
		{
			std::vector<std::wstring_view> Values;
			for (const auto& [Key, E] : M.Entries)
				if (!E.Text.empty())
				{
					auto I = static_cast<std::size_t>(Key.first) * M.Columns.Count + Key.second;
					Values.resize(I + 1);
					Values[I] = E.Text;
				}
			return TStringList(Values);
		}

		TPropertyValue GridField(const TDataGridModel& M, int I)
		{
			switch (I)
			{
				case 0:
					return std::int64_t{ M.Columns.Count };
				case 1:
					return std::int64_t{ M.Rows.Count };
				case 2:
					return std::int64_t{ M.Columns.Fixed };
				case 3:
					return std::int64_t{ M.Rows.Fixed };
				case 4:
					return std::int64_t{ M.Columns.DefaultSize };
				case 5:
					return std::int64_t{ M.Rows.DefaultSize };
				case 6:
					return EncodeSizes(M.Columns);
				case 7:
					return EncodeSizes(M.Rows);
				case 8:
					return EncodeOptions(M.Options);
				default:
					return EncodeCells(M);
			}
		}

		void DecodeGrid(TDataGridModel& M, std::span<const TPropertyValue> V)
		{
			auto N = [&](int I)
			{
				return CheckedIntegerCast<int>(std::get<std::int64_t>(V[I]));
			};
			for (int I = 0; I < 2; ++I)
			{
				auto& A = I ? M.Rows : M.Columns;
				A.Count = N(I);
				A.Fixed = N(I + 2);
				A.DefaultSize = N(I + 4);
				if (A.Fixed < 0 || A.Count <= A.Fixed || A.DefaultSize < 1)
					throw std::invalid_argument("Invalid grid dimensions.");
				A.First = std::clamp(A.First, A.Fixed, A.Count - 1);
				DecodeSizes(A, std::get<TStringList>(V[I + 6]));
			}
			M.Options = DecodeOptions(std::get<TStringList>(V[8]));
			std::erase_if(M.Entries,
				[&](const auto& E)
				{
					return !E.second.Object || E.first.first >= M.Rows.Count || E.first.second >= M.Columns.Count;
				});
			for (auto& [Key, E] : M.Entries)
				E.Text.clear();
			if (V.size() > 9)
			{
				const auto& Cells = std::get<TStringList>(V[9]);
				if (Cells.GetCount() > static_cast<std::size_t>(M.Columns.Count) * M.Rows.Count)
					throw std::invalid_argument("Cell list exceeds grid dimensions.");
				int R = 0, C = 0;
				for (const auto& Text : Cells.GetValues())
				{
					if (Text.find(L'\0') != Text.npos)
						throw std::invalid_argument("Grid text contains a null character.");
					if (!Text.empty())
						M.Entries[{ R, C }].Text = Text;
					if (++C == M.Columns.Count)
					{
						C = 0;
						++R;
					}
				}
			}
		}

		void PatchGrid(std::span<const TPropertyValue> Old, std::span<TPropertyValue> V, std::span<const std::string_view> Keys)
		{
			const auto Edited = [&](int I)
			{
				return std::ranges::find(Keys, GridFields[I]) != Keys.end();
			};
			for (int I = 0; I < 2; ++I)
			{
				auto Count = std::get<std::int64_t>(V[I]);
				if (Count <= 0)
					return;
				if (!Edited(I + 2) && Edited(I))
					V[I + 2] = std::min(std::get<std::int64_t>(V[I + 2]), Count - 1);
				if (!Edited(I + 6))
				{
					const auto SizeList = std::get<TStringList>(V[I + 6]);
					if (Edited(I + 4))
						V[I + 6] = TStringList{};
					else if (SizeList.GetCount() > static_cast<std::size_t>(Count))
					{
						auto Span = SizeList.GetValues().first(static_cast<std::size_t>(Count));
						std::vector<std::wstring_view> S(Span.begin(), Span.end());
						V[I + 6] = TStringList(S);
					}
				}
			}
			if (V.size() > 9 && !Edited(9) && (Edited(0) || Edited(1)))
			{
				TDataGridModel M;
				DecodeGrid(M, Old);
				M.Columns.Count = CheckedIntegerCast<int>(std::get<std::int64_t>(V[0]));
				M.Rows.Count = CheckedIntegerCast<int>(std::get<std::int64_t>(V[1]));
				std::erase_if(M.Entries,
					[&](const auto& E)
					{
						return E.first.first >= M.Rows.Count || E.first.second >= M.Columns.Count;
					});
				V[9] = EncodeCells(M);
			}
		}
	} // namespace

	struct TDrawGridAccess
	{
		struct TWrite final : TPreparedPropertyWrite
		{
			TComponentRef<TDrawGrid> Grid;
			TDataGridModel Before, After;

			TWrite(TDrawGrid& C, std::span<const TPropertyValue> V)
				: Grid(C)
				, Before(*C.Grid_)
				, After(Before)
			{
				DecodeGrid(After, V);
			}

			bool IsCurrent() const override
			{
				return Grid && static_cast<const TDataGridModel&>(*Grid.Get()->Grid_) == Before;
			}

			void Publish() noexcept override
			{
				auto& D = *Grid.Get()->Grid_;
				if (D.Rows.Count != After.Rows.Count || D.Columns.Count != After.Columns.Count || D.Rows.Fixed != After.Rows.Fixed ||
					D.Columns.Fixed != After.Columns.Fixed)
					++D.StructureRevision;
				static_cast<TDataGridModel&>(D) = std::move(After);
				D.Current.Col = std::clamp(D.Current.Col, D.Columns.Fixed, D.Columns.Count - 1);
				D.Current.Row = std::clamp(D.Current.Row, D.Rows.Fixed, D.Rows.Count - 1);
				D.Anchor = D.Current;
			}

			void Complete() override
			{
				if (Grid)
				{
					Grid.Get()->EndEdit(false);
					Grid.Get()->RefreshGrid();
				}
			}
		};

		template<int I>
		static TPropertyDescriptor Property()
		{
			using C = std::conditional_t<I == 9, TStringGrid, TDrawGrid>;
			auto P = TPropertyDescriptor(
				GridFields[I], I < 6 ? TValueKind::Integer : TValueKind::Utf16StringList,
				+[](const TComponent& O)
				{
					return GridField(*DescriptorReceiver<C>(O).Grid_, I);
				},
				+[](TComponent& O, const TPropertyValue& V)
				{
					auto& G = DescriptorReceiver<C>(O);
					std::vector<TPropertyValue> Old;
					const int Count = G.GetClassIdentity().IsA(TStringGrid::StaticIdentity()) ? 10 : 9;
					for (int K = 0; K < Count; ++K)
						Old.push_back(GridField(*G.Grid_, K));
					auto Next = Old;
					Next[I] = V;
					PatchGrid(Old, Next, std::array{ GridFields[I] });
					TWrite W(G, Next);
					W.Publish();
					W.Complete();
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
				+[](TComponent& O)
				{
					(void)DescriptorReceiver<C>(O);
				}).WithCategory(TPropertyCategory::Behavior);
			if constexpr (I >= 6)
				std::move(P).WithCompiledRead("Dcl::TCompiledFormReads::" + std::string(GridFields[I]));
			if constexpr (I == 9)
				return P.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::GridCells));
			else if constexpr (I == 8)
				return GridSetProperty(P, OptionNames);
			else if constexpr (I >= 6)
				return P.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList));
			else
				return P;
		}

		template<class C>
		static TPropertyGroupDescriptor Group(std::string_view Name, int Count)
		{
			return TPropertyGroupDescriptor(
				Name, std::span(GridFields).first(Count),
				[](std::span<const TPropertyValue> V)
				{
					TDataGridModel M;
					DecodeGrid(M, V);
				},
				[](TComponent& O, std::span<const TPropertyValue> V)
				{
					TWrite W(DescriptorReceiver<C>(O), V);
					W.Publish();
					W.Complete();
				},
				[](TComponent& O)
				{
					(void)DescriptorReceiver<C>(O);
				},
				PatchGrid, TPropertyGroupLoadPhase::Ordinary,
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					return std::make_unique<TWrite>(DescriptorReceiver<C>(O), V);
				});
		}
	};
} // namespace Detail

const TClassIdentity& TDrawGrid::StaticIdentity()
{
	static const TClassIdentity Id("TDrawGrid", &TCustomControl::StaticIdentity(),
		[]
		{
			auto Traits = TCustomControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Visual = { true, false, false, false, false };
			Traits.Layout = { 63, true, true, true, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 320, 120 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TDrawGrid::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TDrawGrid::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const auto& Layout = GetCustomControlLayoutMetadata();
		auto Props = Layout.Properties;
		auto Defaults = Layout.Defaults;
		Defaults.emplace_back("TabStop", true);
		using A = Detail::TDrawGridAccess;
		const Detail::TDataGridModel Initial;
		[&]<std::size_t... I>(std::index_sequence<I...>)
		{
			(Props.push_back(A::Property<I>()), ...);
		}(std::make_index_sequence<9>{});
		for (int I = 0; I < 9; ++I)
			Defaults.emplace_back(Detail::GridFields[I], Detail::GridField(Initial, I));
		Defaults.emplace_back("Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 320, 120 } });
		return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Props),
			{ MakeEvent<TDrawGrid, &TDrawGrid::GetOnDrawCell>("OnDrawCell", L"Draw in the cell after its background and text.")
					.WithCategory(TPropertyCategory::Appearance),
				MakeEvent<TDrawGrid, &TDrawGrid::GetOnSelectCell>("OnSelectCell", L"Allow or veto a new current cell.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<TDrawGrid, &TDrawGrid::GetOnFixedCellClick>(
					"OnFixedCellClick", L"A fixed cell enabled by FixedRowClick or FixedColClick was clicked.")
					.WithCategory(TPropertyCategory::Action),
				MakeEvent<TDrawGrid, &TDrawGrid::GetOnSelectionChange>("OnSelectionChange", L"User input changed the selected cells.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<TDrawGrid, &TDrawGrid::GetOnTopLeftChanged>("OnTopLeftChanged", L"The scroll origin changed.")
					.WithCategory(TPropertyCategory::Layout),
				MakeEvent<TDrawGrid, &TDrawGrid::GetOnColumnMoved>("OnColumnMoved", L"A column changed position.")
					.WithCategory(TPropertyCategory::Layout),
				MakeEvent<TDrawGrid, &TDrawGrid::GetOnRowMoved>("OnRowMoved", L"A row changed position.").WithCategory(TPropertyCategory::Layout),
				MakeEvent<TDrawGrid, &TDrawGrid::GetOnGetEditText>("OnGetEditText", L"Supply the initial text for the cell editor.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<TDrawGrid, &TDrawGrid::GetOnSetEditText>("OnSetEditText", L"Receive the committed cell text.")
					.WithCategory(TPropertyCategory::Behavior) },
			TClassConstruction::Concrete, std::move(Defaults), { A::Group<TDrawGrid>("GridData", 9) }, TVisualCapabilities{ true, false, false },
			nullptr, nullptr, nullptr, std::array<std::string_view, 1>{ "Caption" }, Layout.Capabilities);
	}();
	return Type;
}

const TClassIdentity& TStringGrid::StaticIdentity()
{
	static const TClassIdentity Id("TStringGrid", &TDrawGrid::StaticIdentity());
	return Id;
}

const TClassIdentity& TStringGrid::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TStringGrid::StaticClass()
{
	using A = Detail::TDrawGridAccess;
	static const TClassDescriptor Type(StaticIdentity(), &TDrawGrid::StaticClass(), { A::Property<9>() }, {}, TClassConstruction::Concrete,
		{ { "Cells", TStringList{} } }, { A::Group<TStringGrid>("StringGridData", 10) }, {}, nullptr, nullptr, nullptr, {}, {},
		std::array{ TPropertyGroupReplacement{ "GridData", "StringGridData" } });
	return Type;
}

void TCompiledFormWrites::GridData(TDrawGrid& Control, std::int64_t ColCount, std::int64_t RowCount, std::int64_t FixedCols, std::int64_t FixedRows,
	std::int64_t DefaultColWidth, std::int64_t DefaultRowHeight, const TStringList& ColWidths, const TStringList& RowHeights,
	const TStringList& Options)
{
	using namespace Detail;
	const std::array<TPropertyValue, 9> Values{ ColCount, RowCount, FixedCols, FixedRows, DefaultColWidth, DefaultRowHeight, ColWidths, RowHeights,
		Options };
	TDrawGridAccess::TWrite Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

void TCompiledFormWrites::StringGridData(TStringGrid& Control, std::int64_t ColCount, std::int64_t RowCount, std::int64_t FixedCols,
	std::int64_t FixedRows, std::int64_t DefaultColWidth, std::int64_t DefaultRowHeight, const TStringList& ColWidths, const TStringList& RowHeights,
	const TStringList& Options, const TStringList& Cells)
{
	using namespace Detail;
	const std::array<TPropertyValue, 10> Values{ ColCount, RowCount, FixedCols, FixedRows, DefaultColWidth, DefaultRowHeight, ColWidths, RowHeights,
		Options, Cells };
	TDrawGridAccess::TWrite Write(Control, Values);
	Write.Publish();
	Write.Complete();
}

TStringList TCompiledFormReads::ColWidths(const TDrawGrid& C)
{
	return std::get<TStringList>(Detail::GridField(*C.Grid_, 6));
}

TStringList TCompiledFormReads::RowHeights(const TDrawGrid& C)
{
	return std::get<TStringList>(Detail::GridField(*C.Grid_, 7));
}

TStringList TCompiledFormReads::Options(const TDrawGrid& C)
{
	return std::get<TStringList>(Detail::GridField(*C.Grid_, 8));
}

TStringList TCompiledFormReads::Cells(const TStringGrid& C)
{
	return std::get<TStringList>(Detail::GridField(*C.Grid_, 9));
}
