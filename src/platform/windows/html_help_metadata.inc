namespace Detail
{
	bool IsHttpsHelpBase(std::wstring_view Base)
	{
		return Base.size() >= 8 && CompareStringOrdinal(Base.data(), 8, L"https://", 8, TRUE) == CSTR_EQUAL;
	}

	bool IsHelpLetter(wchar_t C)
	{
		return (C >= L'a' && C <= L'z') || (C >= L'A' && C <= L'Z');
	}

	void ValidateHelpBase(std::wstring_view Base)
	{
		if (Base.empty())
			return;
		if (std::none_of(Base.begin(), Base.end(),
				[](wchar_t C)
				{
					return C < L' ';
				}))
		{
			if (IsHttpsHelpBase(Base))
			{
				static const TSystemLibrary Library{ L"winhttp.dll" };
				static const auto CrackUrl = Library.Get<decltype(&::WinHttpCrackUrl)>("WinHttpCrackUrl");
				URL_COMPONENTS Parts{ sizeof(URL_COMPONENTS) };
				Parts.dwHostNameLength = static_cast<DWORD>(-1);
				if (Base.find_first_of(L"?#\\ \"<>|") == Base.npos && std::in_range<DWORD>(Base.size()) &&
					CrackUrl(Base.data(), static_cast<DWORD>(Base.size()), 0, &Parts) && Parts.dwHostNameLength)
					return;
			}
			else if (Base.size() >= 3 && IsHelpLetter(Base[0]) && Base[1] == L':' && (Base[2] == L'\\' || Base[2] == L'/') &&
				Base.find_first_of(L":<>\"|?*", 2) == Base.npos)
			{
				return;
			}
		}
		throw std::invalid_argument("BaseURL requires an absolute HTTPS or local drive directory.");
	}
} // namespace Detail

THTMLBrowserHelpViewer::THTMLBrowserHelpViewer(TConstructionKey Key)
	: TComponent(Key)
{
}

THTMLBrowserHelpViewer::~THTMLBrowserHelpViewer() noexcept = default;

const TClassIdentity& THTMLBrowserHelpViewer::StaticIdentity()
{
	static const TClassIdentity Id("THTMLBrowserHelpViewer", &TComponent::StaticIdentity());
	return Id;
}

const TClassDescriptor& THTMLBrowserHelpViewer::StaticClass()
{
	static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(), {}, {}, TClassConstruction::Concrete);
	return Type;
}

const TClassIdentity& THTMLBrowserHelpViewer::GetClassIdentity() const
{
	return StaticIdentity();
}

THTMLHelpDatabase::THTMLHelpDatabase(TConstructionKey Key)
	: TComponent(Key)
{
}

THTMLHelpDatabase::~THTMLHelpDatabase() noexcept = default;

const TClassIdentity& THTMLHelpDatabase::StaticIdentity()
{
	static const TClassIdentity Id("THTMLHelpDatabase", &TComponent::StaticIdentity());
	return Id;
}

const TClassIdentity& THTMLHelpDatabase::GetClassIdentity() const
{
	return StaticIdentity();
}

std::wstring_view THTMLHelpDatabase::GetBaseURL() const
{
	GetContext().CheckThread();
	return BaseURL_;
}

void THTMLHelpDatabase::SetBaseURL(std::wstring_view V)
{
	CheckMutable();
	Detail::ValidateHelpBase(V);
	BaseURL_ = V;
}

std::wstring_view THTMLHelpDatabase::GetKeywordPrefix() const
{
	GetContext().CheckThread();
	return KeywordPrefix_;
}

void THTMLHelpDatabase::SetKeywordPrefix(std::wstring_view V)
{
	CheckMutable();
	KeywordPrefix_ = V;
}

TComponentRef<THTMLBrowserHelpViewer> THTMLHelpDatabase::GetViewer() const
{
	GetContext().CheckThread();
	return Viewer_ ? Viewer_ : TComponentRef<THTMLBrowserHelpViewer>{};
}

void THTMLHelpDatabase::SetViewer(TComponentRef<THTMLBrowserHelpViewer> V)
{
	CheckMutable();
	Detail::ValidateStoredReference(*this, V);
	Viewer_ = V;
}

template<auto Field>
std::unique_ptr<TPreparedPropertyWrite> THTMLHelpDatabase::PrepareText(
	TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
{
	const auto& Value = std::get<std::wstring>(Values.front());
	if constexpr (Field == &THTMLHelpDatabase::BaseURL_)
		Detail::ValidateHelpBase(Value);
	auto& Database = Detail::DescriptorReceiver<THTMLHelpDatabase>(C);
	return std::make_unique<Detail::TPreparedStoredField<std::wstring>>(Database, Database.*Field, Value);
}

const TClassDescriptor& THTMLHelpDatabase::StaticClass()
{
	constexpr auto Stored = TPropertyRole::PersistentValue;
	using DB = THTMLHelpDatabase;
	static const TClassDescriptor Type(StaticIdentity(), &TComponent::StaticClass(),
		{ MakeProperty<DB, std::wstring, &DB::GetBaseURL, &DB::SetBaseURL>(
			  "BaseURL", nullptr, Stored,
			  [](const TPropertyValue& V)
			  {
				  Detail::ValidateHelpBase(std::get<std::wstring>(V));
			  },
			  L"Absolute HTTPS or local drive directory containing HTML help topics.", {}, PrepareText<&DB::BaseURL_>)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<DB, std::wstring, &DB::GetKeywordPrefix, &DB::SetKeywordPrefix>("KeywordPrefix", nullptr, Stored, nullptr,
				L"Literal prefix removed from each nonempty help keyword.", {}, PrepareText<&DB::KeywordPrefix_>)
				.WithCategory(TPropertyCategory::Behavior),
			Detail::StoredReferenceProperty<DB, THTMLBrowserHelpViewer, &DB::GetViewer, &DB::SetViewer,
				[](DB& C) -> auto&
				{
					return C.Viewer_;
				}>("Viewer", L"Browser viewer that opens this database's HTML topics.") },
		{}, TClassConstruction::Concrete,
		{ { "BaseURL", std::wstring{} }, { "KeywordPrefix", std::wstring{} }, { "Viewer", TComponentRef<TComponent>{} } });
	return Type;
}
