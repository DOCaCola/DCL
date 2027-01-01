class TPageOracleForm final : public TForm
{
public:
	explicit TPageOracleForm(TConstructionKey K)
		: TForm(K)
	{
	}

	DclForm_PagesOracle::Fields FormFields;
	unsigned Changes = 0, Clicks = 0;

	bool Permit = true;
	unsigned Attempts = 0;

	unsigned Shows = 0, Hides = 0;

	void Handle_FirstShown(TComponent&)
	{
		++Shows;
	}

	void Handle_FirstHidden(TComponent&)
	{
		++Hides;
	}

	void Handle_PageChanging(TComponent& Sender, bool& Allow)
	{
		CHECK(&Sender == FormFields.Field_Pages.Get() && Allow);
		++Attempts;
		Allow = Permit;
	}

	void Handle_ChildClick(TComponent&)
	{
		++Clicks;
	}

	void Handle_PageChanged(TComponent& Sender)
	{
		++Changes;
		CHECK(dynamic_cast<TPageControl*>(&Sender));
	}
};

TFormClassCatalog PageCatalog()
{
	TClassRegistry R;
	RegisterWindowsClasses(R);
	std::vector<const TClassDescriptor*> Types;
	for (std::size_t I = 0; I < R.GetClassCount(); ++I)
		if (R.GetClass(I).CanConstruct())
			Types.push_back(&R.GetClass(I));
	return TFormClassCatalog(Types);
}

struct TPageGeometryReceipt
{
	std::string Id;
	TPixelBounds Assigned;
	Dcl::TControlGeometry Configured;
	LONG ClientWidth, ClientHeight;
	bool operator==(const TPageGeometryReceipt&) const = default;
};

void PageNativeVisibility(TPageControl& Pages)
{
	for (std::size_t I = 0; I < Pages.GetPageCount(); ++I)
	{
		auto& Sheet = Pages.GetPage(I);
		if (!Sheet.HandleAllocated())
		{
			CHECK(Pages.GetMode() == TCreationMode::Runtime && Pages.GetActivePage().Get() != &Sheet);
			continue;
		}
		const bool Actual = (GetWindowLongPtrW(Sheet.GetHandle(), GWL_STYLE) & WS_VISIBLE) != 0;
		const bool Expected = Pages.GetActivePage().Get() == &Sheet;
		if (Actual != Expected)
			std::printf("7L_NATIVE_VISIBILITY_FAILURE mode=%d sheet=%zu actual=%d expected=%d hwnd=%p\n", static_cast<int>(Pages.GetMode()), I,
				Actual, Expected, Sheet.GetHandle());
		CHECK(Actual == Expected);
		if (Actual != Expected)
			throw TScenarioFailure{};
	}
}

TLoadedForm PageLoad(TUiContext& Ui, const TFormDocument& D, const TFormLoadOptions& O)
{
	try
	{
		return LoadForm(Ui, D, O);
	}
	catch (const TFormLoadError& E)
	{
		const auto& Failure = E.GetDiagnostic();
		std::printf("7L_LOAD_FAILURE phase=%d path=%s id=%s mode=%d\n", static_cast<int>(Failure.Phase), Failure.Path.c_str(),
			Failure.ComponentId.c_str(), static_cast<int>(O.Mode.GetCreationMode()));
		try
		{
			if (Failure.Cause)
				std::rethrow_exception(Failure.Cause);
		}
		catch (const std::exception& C)
		{
			std::printf("7L_LOAD_CAUSE %s\n", C.what());
		}
		throw;
	}
}

std::vector<TPageGeometryReceipt> PageGeometry(TLoadedForm& Loaded)
{
	std::vector<TPageGeometryReceipt> Result;
	for (const auto& N : Loaded.GetSource().GetData().Nodes)
	{
		auto* C = Loaded.GetReference<TWinControl>(N.Id).Get();
		CHECK(C->HandleAllocated());
		if (!C->HandleAllocated())
			throw TScenarioFailure{};
		RECT Client{};
		CHECK(GetClientRect(C->GetHandle(), &Client));
		if (N.Parent.Id)
		{
			RECT R{};
			CHECK(GetWindowRect(C->GetHandle(), &R));
			MapWindowPoints(nullptr, C->GetParent()->GetHandle(), reinterpret_cast<POINT*>(&R), 2);
			const TPixelBounds Native{ R.left, R.top, R.right - R.left, R.bottom - R.top };
			if (Native != C->GetNativeBounds().value())
				std::printf("7L_RECT id=%s native=%d,%d,%d,%d assigned=%d,%d,%d,%d\n", N.Id.c_str(), Native.Left, Native.Top, Native.Width,
					Native.Height, C->GetNativeBounds().value().Left, C->GetNativeBounds().value().Top, C->GetNativeBounds().value().Width,
					C->GetNativeBounds().value().Height);
			CHECK(Native == C->GetNativeBounds().value());
			Result.push_back({ N.Id, C->GetNativeBounds().value(), C->GetGeometry(), Client.right, Client.bottom });
		}
		else
			Result.push_back({ N.Id, { 0, 0, C->GetNativeBounds().value().Width, C->GetNativeBounds().value().Height }, C->GetGeometry(),
				Client.right, Client.bottom });
		if (auto* Pages = dynamic_cast<TPageControl*>(C))
		{
			PageNativeVisibility(*Pages);
			CHECK(NativeSendMessage(Pages->GetHandle(), TCM_GETITEMCOUNT, 0, 0) == static_cast<LRESULT>(Pages->GetPageCount()));
			RECT Body = Client;
			NativeSendMessage(Pages->GetHandle(), TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&Body));
			const TPixelBounds Expected{ Body.left, Body.top, Body.right - Body.left, Body.bottom - Body.top };
			for (std::size_t I = 0; I < Pages->GetPageCount(); ++I)
			{
				auto& Sheet = Pages->GetPage(I);
				if (Sheet.GetNativeBounds().value() != Expected)
					std::printf("7L_DISPLAY page=%zu body=%d,%d,%d,%d assigned=%d,%d,%d,%d parent_client=%ld,%ld\n", I, Expected.Left, Expected.Top,
						Expected.Width, Expected.Height, Sheet.GetNativeBounds().value().Left, Sheet.GetNativeBounds().value().Top,
						Sheet.GetNativeBounds().value().Width, Sheet.GetNativeBounds().value().Height, Client.right, Client.bottom);
				CHECK(Sheet.GetNativeBounds().value() == Expected && Sheet.GetOwner() == Pages && Sheet.GetParent() == Pages);
				std::array<wchar_t, 32768> Text{};
				TCITEMW Item{};
				Item.mask = TCIF_TEXT;
				Item.pszText = Text.data();
				Item.cchTextMax = static_cast<int>(Text.size());
				CHECK(NativeSendMessage(Pages->GetHandle(), TCM_GETITEMW, I, reinterpret_cast<LPARAM>(&Item)));
				CHECK(std::wstring_view(Text.data()) == Sheet.GetLocalCaption());
				CHECK(Sheet.GetVisible() == (Pages->GetActivePage().Get() == &Sheet));
				if (Pages->GetActivePage().Get() == &Sheet)
					CHECK(NativeSendMessage(Pages->GetHandle(), TCM_GETCURSEL, 0, 0) == static_cast<LRESULT>(I));
			}
		}
	}
	return Result;
}
