namespace Detail
{
	struct TTabAccess
	{
		// Undocumented extended tab style, verified on comctl32 6.10: draw the strip and its joining edge only.
		static constexpr DWORD StripOnly = 0x4;

		static void CheckMinTabWidth(std::int64_t Value)
		{
			if (Value < -1 || Value > INT_MAX)
				throw std::out_of_range("MinTabWidth must be -1 or a nonnegative width.");
		}

		static void ApplyWidth(TTabControl& Tabs, TDpi Dpi)
		{
			const int Width = Tabs.MinTabWidth_;
			const int Pixels = Width < 0 ? -1 : LogicalToPixels(TLogicalSize{ Width, 0 }, Dpi).Width;
			SendMessageW(Tabs.GetHandle(), TCM_SETMINTABWIDTH, 0, Pixels);
		}

		static void WidthChanged(TComponent& Owner)
		{
			auto& Tabs = static_cast<TTabControl&>(Owner);
			if (const auto Dpi = Tabs.GetWindowDpi())
			{
				ApplyWidth(Tabs, *Dpi);
				Tabs.Realign();
			}
		}

		static void BorderChanged(TComponent& Owner)
		{
			auto& Tabs = static_cast<TTabControl&>(Owner);
			if (const auto Window = Tabs.GetHandle())
			{
				SendMessageW(Window, TCM_SETEXTENDEDSTYLE, StripOnly, Tabs.ShowPaneBorder_ ? 0 : StripOnly);
				InvalidateRect(Window, nullptr, TRUE);
			}
		}

		static DWORD Placement(TTabPosition Position) noexcept
		{
			DWORD Style = WS_CLIPCHILDREN;
			if (Position == TTabPosition::Bottom || Position == TTabPosition::Right)
				Style |= TCS_BOTTOM;
			if (Position == TTabPosition::Left || Position == TTabPosition::Right)
				Style |= TCS_VERTICAL | TCS_MULTILINE;
			return Style;
		}

		static size_t InstallImages(TTabControl& Tabs)
		{
			std::optional<TNativeImageView> View;
			if (auto* List = Tabs.Images_.Get())
				View.emplace(List->AcquireNativeView(*Tabs.GetWindowDpi()));
			SendMessageW(Tabs.GetHandle(), TCM_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(View ? View->GetHandle() : nullptr));
			Tabs.View_ = std::move(View);
			return Tabs.Images_ ? Tabs.Images_.Get()->GetCount() : 0;
		}

		static void RefreshImages(TTabControl& Tabs)
		{
			const auto Window = Tabs.GetHandle();
			if (!Window)
				return;
			const auto OldSize = Tabs.View_ ? Tabs.View_->GetPixelSize() : TPixelSize{};
			// Tabs use their position as the image index, so only the end of the image-bearing prefix can change.
			const auto Count = Tabs.Tabs_.GetCount();
			const auto Before = Tabs.View_ ? std::min(Count, static_cast<size_t>(ImageList_GetImageCount(Tabs.View_->GetHandle()))) : 0;
			const auto After = std::min(Count, InstallImages(Tabs));
			for (size_t I = std::min(Before, After); I < std::max(Before, After); ++I)
			{
				TCITEMW Item{};
				Item.mask = TCIF_IMAGE;
				Item.iImage = I < After ? static_cast<int>(I) : -1;
				if (!SendMessageW(Window, TCM_SETITEMW, I, reinterpret_cast<LPARAM>(&Item)))
					NativeError("Update tab image");
			}
			const auto NewSize = Tabs.View_ ? Tabs.View_->GetPixelSize() : TPixelSize{};
			if (Before != After || OldSize != NewSize)
				Tabs.Realign();
			InvalidateRect(Window, nullptr, FALSE);
		}

		static void Project(TCustomTabs& Tabs)
		{
			const auto Window = Tabs.GetHandle();
			if (!Window)
				return;
			const auto Images = Tabs.InstallTabImages();
			SendMessageW(Window, TCM_DELETEALLITEMS, 0, 0);
			const auto Values = Tabs.Tabs_.GetValues();
			for (std::size_t I = 0; I < Values.size(); ++I)
			{
				TCITEMW Item{};
				Item.mask = TCIF_TEXT | TCIF_IMAGE;
				Item.pszText = const_cast<wchar_t*>(Values[I].c_str());
				Item.iImage = I < Images ? static_cast<int>(I) : -1;
				if (SendMessageW(Window, TCM_INSERTITEMW, I, reinterpret_cast<LPARAM>(&Item)) == -1)
					NativeError("Insert tab");
			}
			SendMessageW(Window, TCM_SETCURSEL, Tabs.Index_, 0);
			Tabs.Realign();
		}

		static void Validate(const TStringList& Tabs, int Index)
		{
			if (Tabs.GetCount() > INT_MAX || Index < -1 || (Index >= 0 && static_cast<std::size_t>(Index) >= Tabs.GetCount()))
				throw std::out_of_range("Tab index or count exceeds the available tabs.");
			for (const auto& Text : Tabs.GetValues())
				ValidatePageCaption(Text);
		}

		static bool Allow(TCustomTabs& Tabs, int Proposed)
		{
			const TComponentRef<TCustomTabs> Self(Tabs);
			const auto Before = Tabs.Tabs_;
			TTabChangingArgs Args{ Tabs.Index_, Proposed, true };
			ApplicationCallback(
				[&]
				{
					Tabs.Changing_.Invoke(Args);
				});
			return Args.Allow && Self && Tabs.Index_ == Args.Previous && Tabs.Tabs_ == Before;
		}

		static void SelectionChanged(TCustomTabs& Tabs, int Index, bool Signal)
		{
			TAccessiblePublicationBatch Batch(Tabs.GetContext());
			Tabs.Index_ = Index;
			if (const auto* Dock = TDockProjection::Get(Tabs))
				Dock->SelectTab(Tabs);
			TAccessibilityAccess::Changed(Tabs, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
			if (Signal)
				Tabs.TabChanged();
		}

		static bool Notify(TCustomTabs& Tabs, UINT Code, LRESULT& Result)
		{
			if (Code != TCN_SELCHANGING && Code != TCN_SELCHANGE)
				return false;
			if (Code == TCN_SELCHANGING)
			{
				const auto Candidate = static_cast<int>(SendMessageW(Tabs.GetHandle(), TCM_GETCURFOCUS, 0, 0));
				if (Tabs.ValidateSelectedIndex())
					Result = !Tabs.IsApplicationReady();
				else
					Result = !Tabs.IsApplicationReady() || !Allow(Tabs, Candidate == Tabs.Index_ ? -1 : Candidate);
			}
			else
			{
				Result = 0;
				if (!Tabs.IsApplicationReady())
				{
					SendMessageW(Tabs.GetHandle(), TCM_SETCURSEL, Tabs.Index_, 0);
					return true;
				}
				const auto Selected = static_cast<int>(SendMessageW(Tabs.GetHandle(), TCM_GETCURSEL, 0, 0));
				if (Tabs.ValidateSelectedIndex())
				{
					const TComponentRef<TCustomTabs> Live(Tabs);
					if (!Allow(Tabs, Selected))
					{
						if (Live && Tabs.GetHandle())
							SendMessageW(Tabs.GetHandle(), TCM_SETCURSEL, Tabs.Index_, 0);
						return true;
					}
				}
				SelectionChanged(Tabs, Selected, true);
			}
			return true;
		}

		static void Draw(TTabSet&, const DRAWITEMSTRUCT&);
		template<class C>
		static const TClassDescriptor& Descriptor();
		template<class C>
		struct TAppearanceWrite;
		struct TItemsWrite;
		struct TImagesWrite;
	};

	bool HasTabPaneBorder(HWND Window)
	{
		return !(TabCtrl_GetExtendedStyle(Window) & TTabAccess::StripOnly);
	}

	void SelectAccessibleTab(TTabControl& Tabs, int Index)
	{
		if (Tabs.GetTabIndex() == Index || !TTabAccess::Allow(Tabs, Index))
			return;
		SendMessageW(Tabs.GetHandle(), TCM_SETCURSEL, Index, 0);
		TTabAccess::SelectionChanged(Tabs, Index, true);
	}
} // namespace Detail

TCustomTabs::TCustomTabs(TConstructionKey Key, TTabPosition Position)
	: TWinControl(Key, TNativeKind::TabControl, TConstructionModes::RuntimeAndDesign)
	, Position_(Position)
	, Changing_(*this)
{
}

const wchar_t* TCustomTabs::NativeCreationText() const
{
	return L"";
}

void TCustomTabs::ApplyCaption(const std::wstring&)
{
}

const TStringList& TCustomTabs::GetTabs() const
{
	GetContext().CheckThread();
	return Tabs_;
}

int TCustomTabs::GetTabIndex() const
{
	GetContext().CheckThread();
	return Index_;
}

TTabPosition TCustomTabs::GetTabPosition() const
{
	GetContext().CheckThread();
	return Position_;
}

void TCustomTabs::SetTabs(const TStringList& Value)
{
	CheckMutable();
	if (Value == Tabs_)
		return;
	const int Next = Value.GetCount() ? std::clamp(Index_, 0, static_cast<int>(Value.GetCount()) - 1) : -1;
	Detail::TTabAccess::Validate(Value, Next);
	const TComponentRef<TCustomTabs> Self(*this);
	Detail::TAccessiblePublicationBatch Batch(GetContext());
	Tabs_ = Value;
	Index_ = Next;
	Detail::TTabAccess::Project(*this);
	if (Self)
		Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
}

void TCustomTabs::SetTabIndex(int Value)
{
	CheckMutable();
	Detail::TTabAccess::Validate(Tabs_, Value);
	if (Value == Index_)
		return;
	const bool Signal = ValidateSelectedIndex() && IsApplicationReady();
	if (Signal && !Detail::TTabAccess::Allow(*this, Value))
		return;
	Detail::TAccessiblePublicationBatch Batch(GetContext());
	Index_ = Value;
	if (GetHandle())
		SendMessageW(GetHandle(), TCM_SETCURSEL, Value, 0);
	if (const auto* Dock = Detail::TDockProjection::Get(*this))
		Dock->SelectTab(*this);
	Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
	if (Signal)
		Detail::ApplicationCallback(
			[&]
			{
				GetOnClick().Invoke();
			});
}

TTabControl::TTabControl(TConstructionKey Key)
	: TCustomTabs(Key, TTabPosition::Top)
	, Change_(*this)

{
	SetGeometry(TChildGeometry{ { 0, 0 }, 200, 120 });
}

TTabSet::TTabSet(TConstructionKey Key)
	: TCustomTabs(Key, TTabPosition::Bottom)
{
	Detail::TControlInputAccess::Route(*this, Detail::TControlClickRoute::Selection);
	SetGeometry(TChildGeometry{ { 0, 0 }, 200, 32 });
}

DWORD TTabControl::AdditionalWindowStyle() const noexcept
{
	DWORD Flags = Detail::TTabAccess::Placement(Position_);
	if (Multiline_)
		Flags |= TCS_MULTILINE;
	if (Style_ != TTabControlStyle::Tabs)
		Flags |= TCS_BUTTONS;
	if (Style_ == TTabControlStyle::FlatButtons)
		Flags |= TCS_FLATBUTTONS;
	return Flags;
}

DWORD TTabSet::AdditionalWindowStyle() const noexcept
{
	return Detail::TTabAccess::Placement(Position_) | TCS_OWNERDRAWFIXED;
}

void TTabControl::TabChanged()
{
	Detail::ApplicationCallback(
		[&]
		{
			Change_.Invoke();
		});
}

void TTabSet::TabChanged()
{
	Detail::TControlInputAccess::Click(*this);
}

void TTabControl::PreparePosition(TTabPosition Value)
{
	if (Value != TTabPosition::Top && Style_ != TTabControlStyle::Tabs)
		throw std::invalid_argument("Button tabs require the top position.");
	if (Value == TTabPosition::Left || Value == TTabPosition::Right)
		Multiline_ = true;
}

size_t TTabControl::InstallTabImages()
{
	return Detail::TTabAccess::InstallImages(*this);
}

void TTabControl::NativeHandleCreated()
{
	Detail::TTabAccess::ApplyWidth(*this, *GetWindowDpi());
	if (!ShowPaneBorder_)
		Detail::TTabAccess::BorderChanged(*this);
	TCustomTabs::NativeHandleCreated();
}

void TCustomTabs::SetTabPosition(TTabPosition Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) > 3)
		throw std::invalid_argument("Invalid tab TabPosition.");
	if (Position_ == Value)
		return;
	PreparePosition(Value);
	Position_ = Value;
	if (GetHandle())
		RecreateHandle();
}

bool TTabControl::GetMultiline() const
{
	GetContext().CheckThread();
	return Multiline_;
}

void TTabControl::SetMultiline(bool Value)
{
	CheckMutable();
	if (!Value && (GetTabPosition() == TTabPosition::Left || GetTabPosition() == TTabPosition::Right))
		throw std::invalid_argument("Vertical tabs require multiple lines.");
	if (Multiline_ == Value)
		return;
	Multiline_ = Value;
	if (GetHandle())
		RecreateHandle();
}

TTabControlStyle TTabControl::GetStyle() const
{
	GetContext().CheckThread();
	return Style_;
}

void TTabControl::SetStyle(TTabControlStyle Value)
{
	CheckMutable();
	if (Value != TTabControlStyle::Tabs && GetTabPosition() != TTabPosition::Top)
		throw std::invalid_argument("Button tabs require the top position.");
	if (static_cast<unsigned>(Value) > 2)
		throw std::invalid_argument("Invalid tab Style.");
	if (Style_ == Value)
		return;
	Style_ = Value;
	if (GetHandle())
		RecreateHandle();
}

bool TTabSet::GetSoftTop() const
{
	GetContext().CheckThread();
	return SoftTop_;
}

void TTabSet::SetSoftTop(bool Value)
{
	CheckMutable();
	if (SoftTop_ == Value)
		return;
	SoftTop_ = Value;
	if (GetHandle())
		InvalidateRect(GetHandle(), nullptr, TRUE);
}

TTabSetStyle TTabSet::GetStyle() const
{
	GetContext().CheckThread();
	return Style_;
}

void TTabSet::SetStyle(TTabSetStyle Value)
{
	CheckMutable();
	if (static_cast<unsigned>(Value) > 5)
		throw std::invalid_argument("Invalid tab Style.");
	if (Style_ == Value)
		return;
	Style_ = Value;
	if (Value == TTabSetStyle::SoftTabs)
		SoftTop_ = true;
	if (GetHandle())
		InvalidateRect(GetHandle(), nullptr, TRUE);
}

TEvent<>& TTabControl::GetOnChange()
{
	return Change_;
}

TEvent<TTabChangingArgs&>& TTabControl::GetOnChanging()
{
	return Changing_;
}

TEvent<TTabChangingArgs&>& TTabSet::GetOnChange()
{
	return Changing_;
}

TTabControl::~TTabControl() noexcept
{
	if (GetHandle())
		SendMessageW(GetHandle(), TCM_SETIMAGELIST, 0, 0);
}

TComponentRef<TImageList> TTabControl::GetImages() const
{
	GetContext().CheckThread();
	return Images_;
}

int TTabControl::GetMinTabWidth() const
{
	GetContext().CheckThread();
	return MinTabWidth_;
}

void TTabControl::SetMinTabWidth(int Value)
{
	CheckMutable();
	Detail::TTabAccess::CheckMinTabWidth(Value);
	if (Value == MinTabWidth_)
		return;
	MinTabWidth_ = Value;
	Detail::TTabAccess::WidthChanged(*this);
}

bool TTabControl::GetShowPaneBorder() const
{
	GetContext().CheckThread();
	return ShowPaneBorder_;
}

void TTabControl::SetShowPaneBorder(bool Value)
{
	CheckMutable();
	if (Value == ShowPaneBorder_)
		return;
	ShowPaneBorder_ = Value;
	Detail::TTabAccess::BorderChanged(*this);
}

void TTabControl::PresentationChanged(const TPresentationChange& Change)
{
	TWinControl::PresentationChanged(Change);
	if (GetHandle() && (Change.Flags & TPresentationChangeFlags::Dpi) != TPresentationChangeFlags::None)
		Detail::TTabAccess::ApplyWidth(*this, Change.Dpi);
	if (GetHandle() && Images_ && (!View_ || View_->GetDpi() != *GetWindowDpi()))
		Detail::TTabAccess::RefreshImages(*this);
}

std::shared_ptr<Detail::TPreparedImageClient> TTabControl::PrepareImageSourceChange(Detail::TImageSourceChange& Change)
{
	if (!Change.Data(Images_))
		return {};

	struct TRefresh final : Detail::TPreparedImageClient
	{
		TComponentRef<TTabControl> Target;
		TComponentRef<TImageList> List;

		explicit TRefresh(TTabControl& Tabs)
			: Target(Tabs)
			, List(Tabs.GetImages())
		{
		}

		Detail::TImageClientPhase Phase() const noexcept override
		{
			return Detail::TImageClientPhase::Lists;
		}

		bool IsCurrent() const override
		{
			return Target && Target.Get()->GetImages().Get() == List.Get();
		}

		void PrepareNative() override
		{
		}

		void Publish() noexcept override
		{
		}

		void Complete() override
		{
			if (Target)
				Detail::TTabAccess::RefreshImages(*Target.Get());
		}
	};

	return std::make_shared<TRefresh>(*this);
}

void Detail::TTabAccess::Draw(TTabSet& Strip, const DRAWITEMSTRUCT& Item)
{
	if (Item.itemID >= Strip.GetTabs().GetCount())
		return;
	const bool Selected = (Item.itemState & ODS_SELECTED) != 0;
	const bool Focused = (Item.itemState & ODS_FOCUS) != 0;
	if (Strip.GetStyle() == TTabSetStyle::OwnerDraw && Strip.IsApplicationReady())
	{
		Detail::ApplicationCallback(
			[&]
			{
				Strip.DrawTab(Item.hDC, Item.rcItem, Item.itemID, Selected, Focused);
			});
	}
	else
	{
		Strip.TTabSet::DrawTab(Item.hDC, Item.rcItem, Item.itemID, Selected, Focused);
	}
}

void TTabSet::DrawTab(HDC Dc, RECT R, int Index, bool Selected, bool Focused)
{
	const auto TabStyle = GetStyle();
	Detail::TCanvasDcScope Save(Dc);
	const auto TabFont = reinterpret_cast<HFONT>(SendMessageW(GetHandle(), WM_GETFONT, 0, 0));
	if (TabFont)
		SelectObject(Dc, TabFont);
	const bool Modern = TabStyle == TTabSetStyle::ModernTabs || TabStyle == TTabSetStyle::ModernPopout || TabStyle == TTabSetStyle::IDETabs;
	const int Background = Selected ? (Modern ? COLOR_HIGHLIGHT : COLOR_BTNFACE) : COLOR_WINDOW;
	FillRect(Dc, &R, ::Dcl::SystemColorBrush(Background));
	auto Theme = (TabStyle == TTabSetStyle::Standard && GetTabPosition() == TTabPosition::Top)
		? ExistingSession(GetContext())->Themes.Prepare(*GetWindowDpi(), L"TAB")
		: nullptr;
	if (Theme)
	{
		const int State = !GetEnabled() ? TIS_DISABLED : Selected ? TIS_SELECTED : TIS_NORMAL;
		if (FAILED(DrawThemeBackground(Theme->GetHandle(), Dc, TABP_TABITEM, State, &R, nullptr)))
			throw std::runtime_error("Could not draw tab theme.");
	}
	else if (TabStyle == TTabSetStyle::Standard || TabStyle == TTabSetStyle::OwnerDraw || (Selected && TabStyle == TTabSetStyle::ModernPopout))
		DrawEdge(Dc, &R, Selected ? EDGE_RAISED : EDGE_ETCHED, BF_RECT);
	else if (TabStyle == TTabSetStyle::SoftTabs || TabStyle == TTabSetStyle::IDETabs)
	{
		const auto Edge = GetTabPosition();
		const UINT Side = Edge == TTabPosition::Left ? BF_LEFT
			: Edge == TTabPosition::Right            ? BF_RIGHT
			: Edge == TTabPosition::Bottom           ? BF_BOTTOM
													 : BF_TOP;
		DrawEdge(Dc, &R, GetSoftTop() ? BDR_RAISEDINNER : EDGE_SUNKEN, Side);
	}
	if (GetSoftTop() && TabStyle != TTabSetStyle::SoftTabs)
		DrawEdge(Dc, &R, BDR_RAISEDINNER, BF_TOP);
	SetBkMode(Dc, TRANSPARENT);
	::SetTextColor(Dc, ::Dcl::SystemColor(!GetEnabled() ? COLOR_GRAYTEXT : Selected && Modern ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
	const auto Text = GetTabs().GetItem(Index);
	const bool Vertical = GetTabPosition() == TTabPosition::Left || GetTabPosition() == TTabPosition::Right;
	if (Vertical)
	{
		const bool Left = GetTabPosition() == TTabPosition::Left;
		SetGraphicsMode(Dc, GM_ADVANCED);
		const XFORM Transform{ 0, Left ? -1.0f : 1.0f, Left ? 1.0f : -1.0f, 0, static_cast<float>(Left ? R.left : R.right),
			static_cast<float>(Left ? R.bottom : R.top) };
		SetWorldTransform(Dc, &Transform);
		R = { 0, 0, R.bottom - R.top, R.right - R.left };
	}
	DrawTextW(Dc, Text.data(), static_cast<int>(Text.size()), &R, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
	if (Focused)
	{
		InflateRect(&R, -2, -2);
		DrawFocusRect(Dc, &R);
	}
}

bool TCustomTabs::NativeMessage(UINT Message, WPARAM W, LPARAM L, LRESULT& Result)
{
	return Detail::DarkTabMessage(GetHandle(), Message, W, L, Result) || TWinControl::NativeMessage(Message, W, L, Result);
}

bool TCustomTabs::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_NOTIFY && Detail::TTabAccess::Notify(*this, reinterpret_cast<NMHDR*>(LParam)->code, Result))
		return true;
	return TWinControl::ReflectedQuery(Message, WParam, LParam, Result);
}

bool TTabSet::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_DRAWITEM)
	{
		Detail::TTabAccess::Draw(*this, *reinterpret_cast<DRAWITEMSTRUCT*>(LParam));
		Result = TRUE;
		return true;
	}
	return TCustomTabs::ReflectedQuery(Message, WParam, LParam, Result);
}
