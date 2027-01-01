struct TDataGridRows::TStorage
{
	struct TTextRange
	{
		std::uint32_t Offset{}, Length{};
	};

	struct TField
	{
		using K = TDataGridColumnKind;
		template<class T>
		using TArray = std::vector<T>;
		K Kind;
		std::variant<TArray<std::int64_t>, TArray<double>, TArray<std::uint32_t>, TArray<TTextRange>> Values;
		std::vector<bool> Present;
		std::wstring Buffer;
		std::size_t Retired = 0;

		TField(K Type, int Count)
			: Kind(Type)
			, Present(Count)
		{
			switch (Kind)
			{
				case K::Text:
					Values.emplace<TArray<TTextRange>>(Count);
					break;
				case K::Float:
					Values.emplace<TArray<double>>(Count);
					break;
				case K::Date:
				case K::Time:
					Values.emplace<TArray<std::uint32_t>>(Count);
					break;
				default:
					Values.emplace<TArray<std::int64_t>>(Count);
			}
		}

		template<class T>
		auto& At(int Row)
		{
			return std::get<TArray<T>>(Values)[Row];
		}

		template<class T>
		const auto& At(int Row) const
		{
			return std::get<TArray<T>>(Values)[Row];
		}

		static std::uint32_t Date(TCivilDate V)
		{
			return (V.GetYear() << 9) | (V.GetMonth() << 5) | V.GetDay();
		}

		static TCivilDate Unpack(std::uint32_t N)
		{
			return { int(N >> 9), int((N >> 5) & 15), int(N & 31) };
		}

		void Read(int Row, TDataGridValue& V) const
		{
			if (!Present[Row])
			{
				V.Clear();
				return;
			}
			switch (Kind)
			{
				case K::Text:
				{
					const auto R = At<TTextRange>(Row);
					V.SetText(std::wstring_view(Buffer).substr(R.Offset, R.Length));
					break;
				}
				case K::Integer:
					V.SetInteger(At<std::int64_t>(Row));
					break;
				case K::Float:
					V.SetFloat(At<double>(Row));
					break;
				case K::Currency:
					V.SetCurrency(TDecimal(At<std::int64_t>(Row), 4));
					break;
				case K::Date:
					V.SetDate(Unpack(At<std::uint32_t>(Row)));
					break;
				case K::Time:
					V.SetTime(std::chrono::milliseconds(At<std::uint32_t>(Row)));
					break;
				case K::DateTime:
				{
					const auto N = At<std::int64_t>(Row);
					const auto Clock = GridClock(std::chrono::milliseconds(N % 86400000));
					V.SetDateTime({ Unpack(static_cast<std::uint32_t>(N / 86400000)), Clock.GetHour(), Clock.GetMinute(), Clock.GetSecond(),
						Clock.GetMillisecond() });
					break;
				}
			}
		}

		void Compact()
		{
			std::wstring Packed;
			Packed.reserve(Buffer.size() - Retired);
			for (auto& Range : std::get<TArray<TTextRange>>(Values))
			{
				const auto Start = Packed.size();
				Packed.append(Buffer, Range.Offset, Range.Length);
				Range.Offset = static_cast<std::uint32_t>(Start);
			}
			Buffer.swap(Packed);
			Retired = 0;
		}

		void WriteText(int Row, std::wstring_view Text)
		{
			auto& R = At<TTextRange>(Row);
			if (Text.size() <= R.Length)
			{
				std::copy(Text.begin(), Text.end(), Buffer.begin() + R.Offset);
				Retired += R.Length - Text.size();
				R.Length = static_cast<std::uint32_t>(Text.size());
			}
			else
			{
				if (Text.size() > UINT32_MAX - Buffer.size())
				{
					if (Text.size() > UINT32_MAX - (Buffer.size() - Retired))
						throw std::length_error("Stored grid text column is too large.");
					Compact();
				}
				const auto Start = Buffer.size();
				Buffer.append(Text);
				Retired += R.Length;
				R = { static_cast<std::uint32_t>(Start), static_cast<std::uint32_t>(Text.size()) };
			}
			if (Retired > 4096 && Retired > Buffer.size() / 2)
				Compact();
		}

		void Write(int Row, const TDataGridValue& V)
		{
			if (Kind == K::Text)
				WriteText(Row, V.IsEmpty() ? std::wstring_view{} : V.GetText());
			else if (!V.IsEmpty())
			{
				switch (Kind)
				{
					case K::Integer:
						At<std::int64_t>(Row) = V.GetInteger();
						break;
					case K::Float:
						At<double>(Row) = V.GetFloat();
						break;
					case K::Currency:
						At<std::int64_t>(Row) = V.GetCurrency().GetCoefficient();
						break;
					case K::Date:
						At<std::uint32_t>(Row) = Date(V.GetDate());
						break;
					case K::Time:
						At<std::uint32_t>(Row) = static_cast<std::uint32_t>(V.GetTime().count());
						break;
					case K::DateTime:
						At<std::int64_t>(Row) = Date(V.GetDateTime().GetDate()) * 86400000LL + GridTime(V.GetDateTime()).count();
						break;
					case K::Text:
						break;
				}
			}
			Present[Row] = !V.IsEmpty();
		}
	};

	std::map<int, TField> Fields;
	std::vector<std::uint64_t> Ids;
	std::uint64_t Next = 1;

	bool Matches(const TDataGridColumns& Columns) const
	{
		const auto Schema = Detail::StoredGridFields(Columns);
		if (Fields.size() != Schema.size())
			return false;
		for (auto [Field, Definition] : Schema)
		{
			const auto It = Fields.find(Field);
			if (It == Fields.end() || It->second.Kind != Definition.Kind)
				return false;
		}
		return true;
	}

	void SetFields(const TDataGridColumns& Columns)
	{
		auto Indices = Detail::StoredGridFields(Columns);
		if (Indices.empty())
			throw std::invalid_argument("Clear the stored rows before removing the last field.");
		std::map<int, TField> Added;
		for (auto [Field, Definition] : Indices)
		{
			const auto Kind = Definition.Kind;
			auto It = Fields.find(Field);
			if (It != Fields.end())
			{
				if (It->second.Kind == Kind)
					continue;
				if (std::ranges::find(It->second.Present, true) != It->second.Present.end())
					throw std::invalid_argument("Clear the stored field before changing its type.");
			}
			Added.try_emplace(Field, Kind, static_cast<int>(Ids.size()));
		}
		std::erase_if(Fields,
			[&](const auto& Entry)
			{
				return !Indices.contains(Entry.first) || Added.contains(Entry.first);
			});
		Fields.merge(Added);
	}

	void Check(int Row) const
	{
		if (Row < 0 || Row >= static_cast<int>(Ids.size()))
			throw std::out_of_range("Stored row index is out of range.");
	}
};

TDataGridRows::TDataGridRows(const TDataGridColumns& Columns, int Count)
	: Data_(std::make_unique<TStorage>())
{
	ValidateDataGridColumns(Columns);
	if (Count < 0 || Count == INT_MAX || !Columns.GetCount())
		throw std::invalid_argument("Stored rows require columns and a valid row count.");
	for (auto [Field, Definition] : Detail::StoredGridFields(Columns))
		Data_->Fields.try_emplace(Field, Definition.Kind, Count);
	Data_->Ids.resize(Count);
	std::iota(Data_->Ids.begin(), Data_->Ids.end(), Data_->Next);
	Data_->Next += Count;
}

TDataGridRows::~TDataGridRows() = default;

int TDataGridRows::GetRowCount() const
{
	return static_cast<int>(Data_->Ids.size());
}

std::uint64_t TDataGridRows::GetRowId(int Row) const
{
	Data_->Check(Row);
	return Data_->Ids[Row];
}

void TDataGridRows::GetValue(int Row, int Field, TDataGridValue& Value) const
{
	Data_->Check(Row);
	Data_->Fields.at(Field).Read(Row, Value);
}

std::optional<std::uint64_t> TDataGridRows::GetNewRowId() const
{
	if (GetRowCount() >= INT_MAX - 1)
		return {};
	return Data_->Next;
}

bool TDataGridRows::SetValue(int Row, int Field, const TDataGridValue& Value)
{
	auto& S = *Data_;
	auto& Target = S.Fields.at(Field);
	if (!Value.IsEmpty() && Value.GetKind() != Target.Kind)
		throw std::invalid_argument("Stored cell type does not match the field.");
	if (Row != GetRowCount())
	{
		S.Check(Row);
		Target.Write(Row, Value);
		return true;
	}
	if (!GetNewRowId())
		return false;
	for (auto& [Id, C] : S.Fields)
	{
		C.Present.resize(Row + 1);
		std::visit(
			[Row](auto& A)
			{
				A.resize(Row + 1);
			},
			C.Values);
	}
	Target.Write(Row, Value);
	S.Ids.push_back(S.Next++);
	return true;
}

void TDataGridRows::DeleteRow(int Row)
{
	Data_->Check(Row);
	for (auto& [Field, C] : Data_->Fields)
	{
		if (C.Kind == TDataGridColumnKind::Text)
			C.WriteText(Row, {});
		C.Present.erase(C.Present.begin() + Row);
		std::visit(
			[Row](auto& A)
			{
				A.erase(A.begin() + Row);
			},
			C.Values);
	}
	Data_->Ids.erase(Data_->Ids.begin() + Row);
}

void TDataGridRows::DeleteRows(std::span<const int> SourceRows)
{
	if (SourceRows.empty())
		return;
	std::vector<int> Removed(SourceRows.begin(), SourceRows.end());
	std::sort(Removed.begin(), Removed.end());
	Data_->Check(Removed.front());
	Data_->Check(Removed.back());
	if (std::adjacent_find(Removed.begin(), Removed.end()) != Removed.end())
		throw std::invalid_argument("Repeated stored row index.");

	// Move each surviving run once, starting at the first gap.
	const auto Pack = [&](auto& Values)
	{
		auto Write = Values.begin() + Removed.front();
		auto Read = Write;
		for (const int I : Removed)
		{
			const auto Gap = Values.begin() + I;
			if (Read != Gap)
				Write = std::move(Read, Gap, Write);
			Read = Gap + 1;
		}
		std::move(Read, Values.end(), Write);
		Values.resize(Values.size() - Removed.size());
	};
	for (auto& [Id, C] : Data_->Fields)
	{
		if (C.Kind == TDataGridColumnKind::Text)
			for (int Row : Removed)
				C.Retired += C.At<TStorage::TTextRange>(Row).Length;
		Pack(C.Present);
		std::visit(Pack, C.Values);
	}
	Pack(Data_->Ids);
}

void TDataGridRows::Compact()
{
	for (auto& [Id, C] : Data_->Fields)
	{
		if (C.Kind == TDataGridColumnKind::Text)
			C.Compact();
		C.Present.shrink_to_fit();
		std::visit(
			[](auto& Values)
			{
				Values.shrink_to_fit();
			},
			C.Values);
	}
	Data_->Ids.shrink_to_fit();
}

#ifdef DCL_RUNTIME_INSTRUMENTED
std::size_t Detail::TStoredGridTestAccess::Capacity(const TDataGridRows& Rows)
{
	return Rows.Data_->Ids.capacity();
}
#endif

void TDataGridRows::Clear()
{
	for (auto& [Field, C] : Data_->Fields)
		C = TStorage::TField(C.Kind, 0);
	Data_->Ids.clear();
}

std::shared_ptr<TDataGridRows> TDataGrid::GetStoredRows() const
{
	GetContext().CheckThread();
	return Data_->Stored;
}

void TDataGrid::UseRows(std::shared_ptr<TDataGridRows> Storage)
{
	const TComponentRef<TDataGrid> Self(*this);
	SetSource(Storage);
	if (Self && Data_->Source == Storage)
		Data_->Stored = std::move(Storage);
}

std::shared_ptr<TDataGridRows> TDataGrid::CreateRows(int Count)
{
	CheckMutable();
	auto Storage = std::make_shared<TDataGridRows>(Data_->Columns, Count);
	UseRows(Storage);
	return Storage;
}

namespace
{
	// An empty entry denotes null. Escape the empty string and leading backslashes
	// to keep null, empty text and literal text distinct in the flat cell list.
	std::wstring StoredGridText(const TDataGridValue& V)
	{
		auto Text = GridEditText(V);
		if (V.GetKind() == TDataGridColumnKind::Text && (Text.empty() || Text.front() == L'\\'))
			Text.insert(Text.begin(), L'\\');
		return Text;
	}
}

TStringList TDataGrid::GetRows() const
{
	return EncodeRows(GetStoredRows());
}

TStringList TDataGrid::EncodeRows(const std::shared_ptr<TDataGridRows>& Storage)
{
	if (!Storage)
		return {};
	std::vector<std::wstring> Cells;
	Cells.reserve(Storage->Data_->Fields.size() * Storage->GetRowCount());
	TDataGridValue Value;
	for (int Row = 0; Row < Storage->GetRowCount(); ++Row)
		for (const auto& [Field, C] : Storage->Data_->Fields)
		{
			C.Read(Row, Value);
			Cells.push_back(StoredGridText(Value));
		}
	return TStringList(std::vector<std::wstring_view>(Cells.begin(), Cells.end()));
}

std::shared_ptr<TDataGridRows> TDataGrid::DecodeRows(const TDataGridColumns& Schema, const TStringList& Cells)
{
	if (!Cells.GetCount())
		return {};
	const auto Width = Detail::StoredGridFields(Schema).size();
	if (!Width || Cells.GetCount() % Width || Cells.GetCount() / Width >= INT_MAX)
		throw std::invalid_argument("Stored rows must have one entry per distinct field.");
	const int Count = static_cast<int>(Cells.GetCount() / Width);
	auto Storage = std::make_shared<TDataGridRows>(Schema, Count);
	std::size_t Index = 0;
	for (int Row = 0; Row < Count; ++Row)
		for (auto& [Field, C] : Storage->Data_->Fields)
		{
			auto Text = Cells.GetItem(Index++);
			if (Text.empty())
				continue;
			if (C.Kind == TGridValueKind::Text && Text.front() == L'\\' && (Text.size() == 1 || Text[1] == L'\\'))
				Text.remove_prefix(1);
			const auto Value = ParseGridEdit(C.Kind, Text);
			C.Write(Row, Value);
		}
	return Storage;
}

void TDataGrid::SetRows(const TStringList& Values)
{
	CheckMutable();
	UseRows(DecodeRows(Data_->Columns, Values));
}

void TCompiledFormWrites::DataGridData(TDataGrid& Grid, const TDataGridColumns& Columns, const TStringList& Rows)
{
	Grid.SetColumns(Columns);
	if (Rows.GetCount())
		Grid.SetRows(Rows);
}
