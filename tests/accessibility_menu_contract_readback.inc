struct TMenuPlatformKey
{
	DWORD Menu, Child;
};

struct TMenuPlatformRunState
{
	unsigned Reads = 0, Registered = 0, Missing = 0, Native = 0;
	std::vector<std::tuple<HMENU, DWORD, std::uint64_t>> Misses;
};

TMenuPlatformRunState MenuPlatformRun;

struct TMenuPlatformRunReport
{
	TMenuPlatformRunReport()
	{
		MenuPlatformRun = {};
	}

	~TMenuPlatformRunReport()
	{
		std::printf(
			"MENU_PLATFORM_RUN reads=%u registered_observations=%u missing_observations=%u distinct_missed_registrations=%zu native_observations=%u%c",
			MenuPlatformRun.Reads, MenuPlatformRun.Registered, MenuPlatformRun.Missing, MenuPlatformRun.Misses.size(), MenuPlatformRun.Native, 10);
	}
};

std::vector<TMenuPlatformKey> MenuPlatformIdentities(TForm& Form)
{
	std::vector<TMenuPlatformKey> Result;
	for (const auto& Slot : Detail::TCommandTestAccess::MenuAnnotationSlots(Form))
	{
		if (!Slot.Registered)
			continue;
		const auto Menu = static_cast<DWORD>(reinterpret_cast<ULONG_PTR>(Slot.Menu));
		wchar_t Name[38]{};
		swprintf_s(Name, L"MSAA_02000080%08lX%08lX%08lX", _byteswap_ulong(GetCurrentProcessId()), _byteswap_ulong(Menu), _byteswap_ulong(Slot.Child));
		if (GlobalFindAtomW(Name))
			Result.push_back({ Menu, Slot.Child });
	}
	return Result;
}

template<class TPredicate>
bool MenuAnnotationReadback(const std::vector<TAccessibleMenuValue>& Values, std::size_t Index, TPredicate Test)
{
	if (Index >= Values.size())
		return false;
	const auto& Value = Values[Index];
	const bool Contract = Test(Value.Contract), Proxy = Test(Value);
	if (!Contract || (!Value.PlatformMiss && !Proxy))
		std::printf("MENU_READBACK_MISMATCH index=%zu contract=%d proxy=%d platform_miss=%d%c", Index, Contract, Proxy, Value.PlatformMiss, 10);
	return Contract && (Value.PlatformMiss || Proxy);
}

void ClassifyMenuReadback(TForm& Form, std::vector<TAccessibleMenuValue>& Values, const std::vector<TMenuPlatformKey>& Identities)
{
	using A = Detail::TCommandTestAccess;
	++MenuPlatformRun.Reads;
	const auto Slots = A::MenuAnnotationSlots(Form);
	for (auto& Value : Values)
		Value.Contract = static_cast<const TAccessibleMenuFields&>(Value);
	for (const auto& Slot : Slots)
	{
		CHECK(Slot.Registered == (Slot.Mask != 0));
		CHECK((Slot.Server != nullptr) == Slot.Registered);
		CHECK(Slot.SetCalls - Slot.ClearCalls == (Slot.Registered ? 1u : 0u));
		CHECK((!Slot.SetCalls || Slot.SetResult == S_OK) && (!Slot.ClearCalls || Slot.ClearResult == S_OK));
		const auto View = A::MenuAnnotationView(Form, Slot.Menu, Slot.Child);
		CHECK(!Slot.Registered || View.Compose == S_OK);
		const std::array<const std::optional<std::wstring>*, 5> Texts{ &Slot.Name, &Slot.Description, &Slot.FullDescription, nullptr,
			&Slot.Accelerator };
		for (unsigned I = 0; I < 5; ++I)
		{
			const auto& Answer = View.Answers[I];
			const bool Expected = Slot.Registered && (I == 3 ? Slot.Role.has_value() : Texts[I]->has_value());
			CHECK(Answer.Code == S_OK && (Answer.Has != FALSE) == Expected);
			if (Expected)
			{
				if (I == 3)
					CHECK(Answer.Type == VT_I4 && Answer.Number == *Slot.Role);
				else
					CHECK(Answer.Type == VT_BSTR && Answer.Text == **Texts[I]);
			}
			else
				CHECK(Answer.Type == VT_EMPTY);
		}
		const bool Present = std::any_of(Identities.begin(), Identities.end(),
			[&](const auto& Key)
			{
				return Key.Menu == static_cast<DWORD>(reinterpret_cast<ULONG_PTR>(Slot.Menu)) && Key.Child == Slot.Child;
			});
		const bool Miss = Slot.Registered && !Present;
		if (Slot.Registered)
			++MenuPlatformRun.Registered;
		else
			++MenuPlatformRun.Native;
		if (Miss)
		{
			CHECK(Slot.SetCalls && Slot.SetResult == S_OK);
			++MenuPlatformRun.Missing;
			const auto Key = std::tuple{ Slot.Menu, Slot.Child, Slot.SetCalls };
			if (std::find(MenuPlatformRun.Misses.begin(), MenuPlatformRun.Misses.end(), Key) == MenuPlatformRun.Misses.end())
				MenuPlatformRun.Misses.push_back(Key);
		}
		std::printf(
			"MENU_SLOT_CLASSIFICATION menu=%p child=%lu mask=%u registered=%d set_calls=%llu clear_calls=%llu set_hr=%08lx clear_hr=%08lx identity=%d platform_miss=%d%c",
			Slot.Menu, Slot.Child, Slot.Mask, Slot.Registered, static_cast<unsigned long long>(Slot.SetCalls),
			static_cast<unsigned long long>(Slot.ClearCalls), static_cast<unsigned long>(Slot.SetResult),
			static_cast<unsigned long>(Slot.ClearResult), Present, Miss, 10);
		if (Slot.Menu != GetMenu(Form.GetHandle()))
			continue;
		CHECK(Slot.Child && Slot.Child <= Values.size());
		if (!Slot.Child || Slot.Child > Values.size())
			continue;
		auto& Value = Values[Slot.Child - 1];
		Value.PlatformMiss = Miss;
		auto& Expected = Value.Contract;
		Expected.Role = static_cast<DWORD>(Slot.NativeRole);
		Expected.Type = Slot.NativeRole == ROLE_SYSTEM_SEPARATOR ? UIA_SeparatorControlTypeId : UIA_MenuItemControlTypeId;
		Expected.Name = Slot.Caption;
		if (!Slot.Shortcut.empty())
			Expected.Name += L"	" + Slot.Shortcut;
		Expected.LegacyName = Expected.Name;
		Expected.Description.clear();
		Expected.LegacyDescription.clear();
		Expected.Accelerator.clear();
		if (Slot.Name)
			Expected.Name = Expected.LegacyName = *Slot.Name;
		if (Slot.FullDescription)
			Expected.Description = *Slot.FullDescription;
		if (Slot.Description)
			Expected.LegacyDescription = *Slot.Description;
		if (Slot.Accelerator)
			Expected.Accelerator = *Slot.Accelerator;
		if (Slot.Role)
		{
			Expected.Role = static_cast<DWORD>(*Slot.Role);
			Expected.Type = Detail::AccessibleControlType(Slot.RoleKind);
		}
		if (!Miss)
		{
			CHECK(Value.Name == Expected.Name && Value.LegacyName == Expected.LegacyName);
			CHECK(Value.Description == Expected.Description && Value.LegacyDescription == Expected.LegacyDescription &&
				Value.Accelerator == Expected.Accelerator);
			CHECK(Value.Role == Expected.Role && Value.Type == Expected.Type);
		}
	}
}
