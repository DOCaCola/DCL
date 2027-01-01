namespace Detail
{
	struct TClassicTabAccess
	{
		static TNativeFontLease Font(TTabbedNotebook& C)
		{
			const auto& Value = std::holds_alternative<TParentFont>(C.TabFont_) ? TNativeFontAccess::Resolve(C) : C.TabFont_;
			return ExistingSession(C.GetContext())->Fonts.Prepare(Value, *C.GetWindowDpi());
		}

		static void Measure(TTabbedNotebook& C)
		{
			RECT R{};
			GetClientRect(C.GetHandle(), &R);
			const auto Dpi = C.GetWindowDpi()->GetValue();
			const auto Lease = Font(C);
			const int Height = std::abs(Lease->GetDescriptor().lfHeight) + MulDiv(10, Dpi, 96);
			const int Width = std::max(1, (static_cast<int>(R.right) - MulDiv(6, Dpi, 96)) / C.TabsPerRow_);
			SendMessageW(C.GetHandle(), TCM_SETITEMSIZE, 0, MAKELPARAM(std::min(Width, 32767), Height));
		}

		static void Draw(TTabbedNotebook& C, const DRAWITEMSTRUCT& A)
		{
			if (A.itemID >= C.GetPageCount())
				return;
			const auto FontLease = Font(C);
			const int Saved = SaveDC(A.hDC);
			SelectObject(A.hDC, FontLease->GetHandle());
			SetBkMode(A.hDC, TRANSPARENT);
			::SetTextColor(A.hDC, ::Dcl::SystemColor(COLOR_BTNTEXT));
			auto Box = A.rcItem;
			auto Text = C.GetPage(A.itemID).GetCaption();
			DrawTextW(A.hDC, Text.data(), static_cast<int>(Text.size()), &Box, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS);
			RestoreDC(A.hDC, Saved);
		}
	};
} // namespace Detail

TTabbedNotebook::TTabbedNotebook(TConstructionKey Key)
	: TNotebook(Key)
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 300, 250 });
}

const TClassIdentity& TTabbedNotebook::StaticIdentity()
{
	static const TClassIdentity Id("TTabbedNotebook", &TNotebook::StaticIdentity(),
		[]
		{
			auto Traits = TNotebook::StaticIdentity().GetTraits();
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 300, 250 };
			return Traits;
		}());
	return Id;
}

const TClassIdentity& TTabbedNotebook::GetClassIdentity() const
{
	return StaticIdentity();
}

const TClassDescriptor& TTabbedNotebook::StaticClass()
{
	using C = TTabbedNotebook;
	using A = Detail::TModernControlAccess;
	static const TClassDescriptor Type(StaticIdentity(), &TNotebook::StaticClass(),
		{ A::Property<C, &C::TabsPerRow_, &C::SetTabsPerRow>("TabsPerRow", L"Tab columns in each row.", Detail::ModernInteger<3, 32767>, {}),
			A::Property<C, &C::TabFont_, &C::SetTabFont>("TabFont", L"Font used for tab captions.", nullptr, {}) },
		{}, TClassConstruction::Concrete,
		{ { "TabsPerRow", std::int64_t{ 3 } }, { "TabFont", TFontValue{ TSystemMessageFont{} } },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 300, 250 } } } });
	return Type;
}

TStringList TTabbedNotebook::GetPages() const
{
	std::vector<std::wstring_view> Names;
	for (std::size_t I = 0; I < GetPageCount(); ++I)
		Names.push_back(GetPage(I).GetCaption());
	return TStringList(Names);
}

void TTabbedNotebook::SetPages(const TStringList& Values)
{
	CheckMutable();
	for (std::size_t I = 0; I < Values.GetCount(); ++I)
	{
		if (I < GetPageCount())
			GetPage(I).SetCaption(Values.GetItem(I));
		else
			AddPage(Values.GetItem(I));
	}
	while (GetPageCount() > Values.GetCount())
		ErasePage(GetPage(GetPageCount() - 1));
}

int TTabbedNotebook::GetTabsPerRow() const
{
	GetContext().CheckThread();
	return TabsPerRow_;
}

void TTabbedNotebook::SetTabsPerRow(int Value)
{
	CheckMutable();
	Detail::ModernInteger<3, 32767>(std::int64_t{ Value });
	TabsPerRow_ = Value;
	Refresh();
}

TFontValue TTabbedNotebook::GetTabFont() const
{
	GetContext().CheckThread();
	return TabFont_;
}

void TTabbedNotebook::SetTabFont(const TFontValue& Value)
{
	CheckMutable();
	Detail::ValidateFontValue(Value);
	TabFont_ = Value;
	Refresh();
}

void TTabbedNotebook::SizeNativeIntrinsic()
{
	if (HandleAllocated())
	{
		Detail::TClassicTabAccess::Measure(*this);
		Detail::TCollectionAccess::ArrangePages(*this);
	}
}

void TTabbedNotebook::Refresh()
{
	if (HandleAllocated())
	{
		SizeNativeIntrinsic();
		InvalidateRect(GetHandle(), nullptr, TRUE);
	}
}

std::unique_ptr<TAccessiblePeer> TTabbedNotebook::CreateAccessibilityPeer()
{
	return TPageControl::CreateAccessibilityPeer();
}

bool TTabbedNotebook::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_DRAWITEM)
	{
		Detail::TClassicTabAccess::Draw(*this, *reinterpret_cast<DRAWITEMSTRUCT*>(LParam));
		Result = TRUE;
		return true;
	}
	return TNotebook::ReflectedQuery(Message, WParam, LParam, Result);
}
