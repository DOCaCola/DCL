TListView& NativeListViewOwner(const TComponentRef<TListView>& Owner)
{
	auto* Control = Owner.Get();
	if (!Control)
		throw std::out_of_range("The accessible ListView is unavailable.");
	return *Control;
}

struct TNativeListViewRead
{
	TComponentRef<TListView> Owner;
	HWND Window;
	std::uint64_t Native, Meaning, Revision;
	std::shared_ptr<const TListAccessibleMembers> Members;
	std::shared_ptr<const TListViewSelection> Selection;
	std::shared_ptr<TNativeAccessibleOwnedWindow> Header;

	explicit TNativeListViewRead(TListView& C)
		: Owner(C)
		, Window(C.GetHandle())
		, Native(TNativeAccessibilityAccess::Generation(C))
		, Meaning(TNativeAccessibilityAccess::Meaning(C))
		, Revision(TListViewAccessibilityAccess::Revision(C))
		, Members(TListViewAccessibilityAccess::Members(C))
		, Selection(TListViewAccessibilityAccess::Selection(C))
		, Header(TListViewAccessibilityAccess::HeaderWindow(C))
	{
	}

	void Check() const
	{
		const auto* C = Owner.Get();
		if (!C || C->GetHandle() != Window || TNativeAccessibilityAccess::Generation(*C) != Native ||
			TNativeAccessibilityAccess::Meaning(*C) != Meaning || TListViewAccessibilityAccess::Revision(*C) != Revision ||
			TListViewAccessibilityAccess::Members(*C) != Members || TListViewAccessibilityAccess::Selection(*C) != Selection ||
			TListViewAccessibilityAccess::HeaderWindow(*C) != Header)
			throw std::out_of_range("The accessible ListView read was superseded.");
	}

	LRESULT SendTo(HWND Target, UINT Message, WPARAM W = 0, LPARAM L = 0) const
	{
		const auto Result = TListViewAccessibilityAccess::Query(NativeListViewOwner(Owner), Target, Message, W, L);
		Check();
		return Result;
	}

	LRESULT Send(UINT Message, WPARAM W = 0, LPARAM L = 0) const
	{
		return SendTo(Window, Message, W, L);
	}

	void RequireItem(std::size_t Index) const
	{
		if (GetWindowLongPtrW(Window, GWL_STYLE) & LVS_OWNERDATA)
		{
			if (Index >= static_cast<std::size_t>(Send(LVM_GETITEMCOUNT)))
				throw std::out_of_range("The virtual list row is unavailable.");
			return;
		}
		LVITEMW Item{};
		Item.mask = LVIF_PARAM;
		Item.iItem = static_cast<int>(Index);
		const auto Cookie = TListViewAccessibilityAccess::ItemCookie(NativeListViewOwner(Owner), Index);
		if (!Send(LVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Item)) || Item.lParam != Cookie)
			throw std::out_of_range("The native ListView item incarnation is unavailable.");
	}

	LRESULT FocusIndex() const
	{
		if (!Window || ::GetFocus() != Window)
			return -1;
		if (Owner.Get()->GetOwnerData())
			return Owner.Get()->GetFocusedRow();
		const auto Index = Send(LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_FOCUSED);
		if (Index >= 0)
		{
			if (static_cast<std::size_t>(Index) >= Members->Items.size())
				throw std::runtime_error("The native ListView caret is invalid.");
			RequireItem(static_cast<std::size_t>(Index));
		}
		return Index;
	}

	TListAccessiblePart Part(TAccessiblePartId Id) const
	{
		return TListViewAccessibilityAccess::Part(NativeListViewOwner(Owner), Id);
	}

	std::wstring Text(int Row, int Column) const
	{
		std::wstring Buffer(1024, L'\0');
		for (;;)
		{
			TListViewAccessibilityAccess::ReadData(NativeListViewOwner(Owner), Row, Column, Buffer);
			Check();
			const auto Length = Buffer.find(L'\0');
			if (Length + 1 < Buffer.size())
			{
				Buffer.resize(Length);
				return Buffer;
			}
			if (Buffer.size() > Buffer.max_size() / 2)
				throw std::length_error("List text is too long.");
			Buffer.resize(Buffer.size() * 2);
		}
	}

	size_t Rows() const
	{
		return static_cast<size_t>(NativeListViewOwner(Owner).GetItemCount());
	}

	TAccessiblePartId RowId(size_t Row) const
	{
		auto& C = NativeListViewOwner(Owner);
		return C.GetOwnerData() ? TListViewAccessibilityAccess::VirtualPart(C, static_cast<int>(Row)) : Members->Items.at(Row);
	}

	TAccessiblePartId CellId(size_t Row, size_t Column) const
	{
		auto& C = NativeListViewOwner(Owner);
		return C.GetOwnerData() ? TListViewAccessibilityAccess::VirtualPart(C, static_cast<int>(Row), static_cast<int>(Column))
								: Members->Cells.at(Row * Members->Columns.size() + Column);
	}
};

bool NativeListViewHeaderVisible(const TNativeListViewRead& Read)
{
	const auto& C = NativeListViewOwner(Read.Owner);
	return Read.Members->Report && C.GetShowColumnHeaders() && Read.Header && Read.Header->Presented;
}

void ClipNativeListViewPart(TAccessibleSnapshot& Snapshot, RECT Bounds, HWND Window, const TNativeListViewRead& Read)
{
	RECT Client{};
	RequireGeometry(GetClientRect(Window, &Client), "GetClientRect accessible ListView member");
	Read.Check();
	RECT Visible{};
	IntersectRect(&Visible, &Bounds, &Client);
	POINT Origin{};
	RequireGeometry(ClientToScreen(Window, &Origin), "ClientToScreen accessible ListView member");
	Read.Check();
	OffsetRect(&Visible, Origin.x, Origin.y);
	const RECT Host{ static_cast<LONG>(Snapshot.Bounds.X), static_cast<LONG>(Snapshot.Bounds.Y),
		static_cast<LONG>(Snapshot.Bounds.X + Snapshot.Bounds.Width), static_cast<LONG>(Snapshot.Bounds.Y + Snapshot.Bounds.Height) };
	IntersectRect(&Visible, &Visible, &Host);
	Snapshot.Offscreen = Snapshot.Offscreen || IsRectEmpty(&Visible);
	Snapshot.Bounds = Snapshot.Offscreen ? TAccessibleBounds{}
										 : TAccessibleBounds{ static_cast<double>(Visible.left), static_cast<double>(Visible.top),
											   static_cast<double>(Visible.right) - Visible.left, static_cast<double>(Visible.bottom) - Visible.top };
}

class TNativeListViewSourceAdapter final : public TNativeAccessibleSourceAdapter
{
public:
	explicit TNativeListViewSourceAdapter(TListView& C)
		: TNativeAccessibleSourceAdapter(true)
		, Owner_(C)
	{
	}

	bool Current(const TNativeAccessiblePresentationSource& Source) const override
	{
		const auto* C = Owner_.Get();
		if (!C || Source.Owner.Get() != C || !TNativeAccessibleSourceAdapter::Current(Source))
			return false;
		const auto Members = TListViewAccessibilityAccess::Members(*C);
		return !Source.RootPart || Source.RootPart == TListViewAccessibilityAccess::Header(*C) || Members->Parts.contains(Source.RootPart);
	}

	std::optional<long> NativeChildCount(TAccessiblePartId Container) const override
	{
		if (Container)
			return {};
		return NativeListViewOwner(Owner_).GetItemCount();
	}

	TAccessibleLookup NativeChild(TAccessiblePartId Container, long Id) const override
	{
		const auto Count = NativeChildCount(Container);
		if (!Count)
			return {};
		if (Id < 1 || Id > *Count)
			return { true, {} };
		const TNativeListViewRead Read(NativeListViewOwner(Owner_));
		return { true, TAccessibleReference{ Owner_, Read.RowId(Id - 1) } };
	}

	std::optional<TNativeChildAddress> NativeChildAddress(TAccessiblePartId Id) const override
	{
		auto& C = NativeListViewOwner(Owner_);
		if (!Id || Id == TListViewAccessibilityAccess::Header(C))
			return {};
		const auto Part = TListViewAccessibilityAccess::Part(C, Id);
		if (Part.Kind != TListAccessiblePartKind::Item)
			return {};
		return TNativeChildAddress{ 0, static_cast<long>(Part.Index) + 1 };
	}

	TAccessibleLookup Sibling(TAccessiblePartId Id, bool Next) const override
	{
		auto& C = NativeListViewOwner(Owner_);
		if (!Id || !C.GetOwnerData())
			return {};
		const TNativeListViewRead Read(C);
		const auto Header = TListViewAccessibilityAccess::Header(C);
		if (Id == Header)
		{
			if (Next)
			{
				const int Row = TListViewAccessibilityAccess::AdjacentRow(C, TListViewAccessibilityAccess::Viewport(C), -1, true);
				if (Row >= 0)
					return { true, TAccessibleReference{ Owner_, Read.RowId(Row) } };
			}
			return { true, {} };
		}
		const auto Part = Read.Part(Id);
		if (Part.Kind == TListAccessiblePartKind::Column)
			return {};
		if (Part.Kind == TListAccessiblePartKind::Cell)
		{
			const int Column = static_cast<int>(Part.Column) + (Next ? 1 : -1);
			if (Column >= 0 && static_cast<size_t>(Column) < Read.Members->Columns.size())
				return { true, TAccessibleReference{ Owner_, Read.CellId(Part.Index, Column) } };
		}
		else
		{
			const int Row =
				TListViewAccessibilityAccess::AdjacentRow(C, TListViewAccessibilityAccess::Viewport(C), static_cast<int>(Part.Index), Next);
			if (Row >= 0)
				return { true, TAccessibleReference{ Owner_, Read.RowId(static_cast<size_t>(Row)) } };
			if (!Next && NativeListViewHeaderVisible(Read))
				return { true, TAccessibleReference{ Owner_, Header } };
		}
		return { true, {} };
	}

	bool LocalMember(const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const override
	{
		return Reference.Owner.GetIdentity() == Owner_.GetIdentity() &&
			(Reference.Part == Source.RootPart ||
				(Owner_.Get()->GetOwnerData() && Source.Kind == TNativeAccessibleSourceKind::WindowRoot && Reference.Part &&
					Reference.Part != TListViewAccessibilityAccess::Header(*Owner_.Get()) &&
					!TListViewAccessibilityAccess::Members(*Owner_.Get())->Parts.contains(Reference.Part)));
	}

	void ValidateRequest(const TNativeAccessiblePresentationSource& Source, const TAccessibleRequest& Request) const override
	{
		if (Request.Operation == TAccessibleOperation::FocusInternal && Request.Part == Source.RootPart &&
			Source.Kind != TNativeAccessibleSourceKind::Windowless && std::holds_alternative<std::monostate>(Request.Argument))
			return;
		TListViewAccessibilityAccess::ValidateRequest(NativeListViewOwner(Owner_), Request);
	}

	TNativeAccessiblePresentationReference Resolve(
		const TNativeAccessiblePresentationSource& Source, const TAccessibleReference& Reference) const override
	{
		if (Reference.Owner.GetIdentity() != Owner_.GetIdentity())
			return TNativeAccessibleSourceAdapter::Resolve(Source, Reference);
		auto& C = NativeListViewOwner(Owner_);
		const TNativeListViewRead Read(C);
		const auto Root = Source.Kind == TNativeAccessibleSourceKind::WindowRoot ? Source.shared_from_this() : Source.FragmentRoot.lock();
		if (!Root || !Root->Current())
			throw std::out_of_range("The accessible ListView source is unavailable.");
		const auto Header = TListViewAccessibilityAccess::Header(C);
		if (!Reference.Part)
			return { Root, 0 };
		if (Reference.Part == Header || Read.Part(Reference.Part).Kind == TListAccessiblePartKind::Column)
		{
			if (!NativeListViewHeaderVisible(Read))
				throw std::out_of_range("The accessible ListView header is absent.");
			const auto HeaderSource = TNativeAccessibilityAccess::ChildSource(*Root, { Owner_, Header }, Header, Root->Adapter, Read.Header);
			if (Reference.Part == Header)
				return { HeaderSource, Header };
			return { TNativeAccessibilityAccess::ChildSource(*HeaderSource, Reference, Reference.Part, Root->Adapter, {}, Root), Reference.Part };
		}
		if (C.GetOwnerData())
			return { Root, Reference.Part };
		return { TNativeAccessibilityAccess::ChildSource(*Root, Reference, Reference.Part, Root->Adapter), Reference.Part };
	}

	std::optional<TAccessibleReference> OwnedWindow(const TNativeAccessiblePresentationSource&, HWND Window) const override
	{
		auto& C = NativeListViewOwner(Owner_);
		const TNativeListViewRead Read(C);
		if (NativeListViewHeaderVisible(Read) && Read.Header->Window == Window)
			return TAccessibleReference{ Owner_, TListViewAccessibilityAccess::Header(C) };
		return {};
	}

	std::optional<TNativeAccessiblePresentationReference> HitTarget(
		const TNativeAccessiblePresentationSource& Source, TAccessiblePartId Part, double X, double Y) const override
	{
		auto& C = NativeListViewOwner(Owner_);
		const TNativeListViewRead Read(C);
		if (X < LONG_MIN || X > LONG_MAX || Y < LONG_MIN || Y > LONG_MAX)
			return {};
		LVHITTESTINFO Hit{};
		Hit.pt = { static_cast<LONG>(X), static_cast<LONG>(Y) };
		const bool Header = Part == TListViewAccessibilityAccess::Header(C);
		if (!Part && NativeListViewHeaderVisible(Read))
		{
			RECT Bounds{};
			RequireGeometry(GetWindowRect(Read.Header->Window, &Bounds), "GetWindowRect accessible ListView header hit");
			Read.Check();
			const POINT Point{ static_cast<LONG>(X), static_cast<LONG>(Y) };
			if (PtInRect(&Bounds, Point))
				return HitTarget(Source, TListViewAccessibilityAccess::Header(C), X, Y);
		}
		const auto Window = Header && NativeListViewHeaderVisible(Read) ? Read.Header->Window : Read.Window;
		if (Part && !Header)
			return {};
		RequireGeometry(ScreenToClient(Window, &Hit.pt), "ScreenToClient accessible ListView hit");
		Read.Check();
		if (Header)
		{
			HDHITTESTINFO HeaderHit{};
			HeaderHit.pt = Hit.pt;
			const auto Index = Read.SendTo(Window, HDM_HITTEST, 0, reinterpret_cast<LPARAM>(&HeaderHit));
			if (Index < 0 || static_cast<std::size_t>(Index) >= Read.Members->Columns.size())
				return {};
			return Resolve(Source, { Owner_, Read.Members->Columns[static_cast<std::size_t>(Index)] });
		}

		const auto Index = Read.Send(LVM_SUBITEMHITTEST, 0, reinterpret_cast<LPARAM>(&Hit));
		if (Index < 0 || !(Hit.flags & LVHT_ONITEM))
			return {};
		if (static_cast<std::size_t>(Index) >= Read.Rows())
			throw std::runtime_error("The native ListView hit is invalid.");
		if (!C.GetOwnerData())
			Read.RequireItem(static_cast<std::size_t>(Index));
		const auto Id = Read.Members->Report && Hit.iSubItem >= 0 && static_cast<std::size_t>(Hit.iSubItem) < Read.Members->Columns.size()
			? Read.CellId(Index, Hit.iSubItem)
			: Read.RowId(Index);
		return Resolve(Source, { Owner_, Id });
	}

private:
	TComponentRef<TListView> Owner_;
};

class TNativeListViewPeer final : public TNativePassivePeer
{
public:
	explicit TNativeListViewPeer(TListView& C)
		: TNativePassivePeer(C, TAccessibleRole::DataGrid, true)
		, Owner_(C)
	{
		TNativeAccessibleSourceConfiguration Configuration;
		Configuration.Owner = Owner_;
		Configuration.Adapter = std::make_shared<const TNativeListViewSourceAdapter>(C);
		TNativeAccessibilityAccess::SourceConfiguration(C) = std::move(Configuration);
	}

	TAccessibleLookup FindItem(TAccessiblePartId Container, std::optional<TAccessiblePartId> After, const TAccessibleItemQuery& Query) const override
	{
		auto& C = NativeListViewOwner(Owner_);
		if (Container || !C.GetOwnerData() || C.GetStyle() != TListViewStyle::Report)
			return {};
		const TNativeListViewRead Read(C);
		int First = 0;
		if (After)
		{
			const auto Part = Read.Part(*After);
			if (Part.Kind != TListAccessiblePartKind::Item)
				return {};
			First = static_cast<int>(Part.Index) + 1;
		}
		const int Count = C.GetItemCount();
		if (Query.Property == TAccessibleItemProperty::AutomationId)
		{
			const int Index = AccessibleRowIndex(Query.Text);
			if (Index >= First && Index < Count)
				return { true, TAccessibleReference{ Owner_, Read.RowId(Index) } };
			return { true, {} };
		}
		const int Focus = Query.Property == TAccessibleItemProperty::HasKeyboardFocus ? static_cast<int>(Read.FocusIndex()) : -1;
		if (Query.Property == TAccessibleItemProperty::HasKeyboardFocus && Query.Flag)
		{
			if (Focus < First)
				return { true, {} };
			return { true, TAccessibleReference{ Owner_, Read.RowId(Focus) } };
		}
		for (int Row = First; Row < Count; ++Row)
		{
			if (Query.Property == TAccessibleItemProperty::HasKeyboardFocus && Query.Flag != (Focus == Row))
				continue;
			if (Query.Property == TAccessibleItemProperty::IsSelected && Query.Flag != TListViewAccessibilityAccess::Selected(C, Row))
				continue;
			if (Query.Property == TAccessibleItemProperty::Name)
			{
				const auto Text = Read.Text(Row, 0);
				if (C.GetItemCount() != Count)
					throw std::out_of_range("The accessible ListView search was superseded.");
				if (Text != Query.Text)
					continue;
			}
			return { true, TAccessibleReference{ Owner_, Read.RowId(Row) } };
		}
		return { true, {} };
	}

	TAccessibleLookup GridCell(TAccessiblePartId Part, int Row, int Column) const override
	{
		const TNativeListViewRead Read(NativeListViewOwner(Owner_));
		if (Part || !Read.Members->Report)
			return {};
		if (Row < 0 || Column < 0 || static_cast<std::size_t>(Row) >= Read.Rows() || static_cast<std::size_t>(Column) >= Read.Members->Columns.size())
			throw std::out_of_range("Unavailable grid cell.");
		return { true, TAccessibleReference{ Owner_, Read.CellId(Row, Column) } };
	}

	TAccessibleLookup FocusedPart(TAccessiblePartId Part) const override
	{
		auto& C = NativeListViewOwner(Owner_);
		const TNativeListViewRead Read(C);
		const auto Header = TListViewAccessibilityAccess::Header(C);
		if ((!Part || Part == Header) && NativeListViewHeaderVisible(Read) && ::GetFocus() == Read.Header->Window)
		{
			const auto Index = Read.SendTo(Read.Header->Window, HDM_GETFOCUSEDITEM);
			if (C.GetHeaderTabStop() && Index >= 0 && static_cast<std::size_t>(Index) < Read.Members->Columns.size())
				return { true, TAccessibleReference{ Owner_, Read.Members->Columns[Index] } };
			if (!Part)
				return { true, TAccessibleReference{ Owner_, Header } };
		}
		if (Part)
			return { true, {} };
		const auto Index = Read.FocusIndex();
		if (Index < 0)
			return { true, {} };
		return { true, TAccessibleReference{ Owner_, Read.RowId(Index) } };
	}

	TAccessiblePatternSet GetPatterns(TAccessiblePartId Id) const override
	{
		auto& C = NativeListViewOwner(Owner_);
		const TNativeListViewRead View(C);
		const bool Runtime = C.GetMode() == TCreationMode::Runtime;
		if (!Id)
		{
			auto Patterns = TWinControlAccessiblePeer::GetPatterns(0);
			if (Runtime)
			{
				Patterns.Add(TAccessiblePattern::Selection);
				Patterns.Add(TAccessiblePattern::Scroll);
				Patterns.Add(TAccessiblePattern::MultipleView);
				if (View.Members->Report)
				{
					Patterns.Add(TAccessiblePattern::Grid);
					Patterns.Add(TAccessiblePattern::Table);
					if (C.GetOwnerData())
						Patterns.Add(TAccessiblePattern::ItemContainer);
				}
			}
			return Patterns;
		}
		if (Id == TListViewAccessibilityAccess::Header(C))
		{
			if (!NativeListViewHeaderVisible(View))
				throw std::out_of_range("The accessible ListView header is absent.");
			return { TAccessiblePattern::Legacy };
		}
		const auto Part = View.Part(Id);
		TAccessiblePatternSet Patterns{ TAccessiblePattern::Legacy };
		switch (Part.Kind)
		{
			case TListAccessiblePartKind::Column:
				if (!NativeListViewHeaderVisible(View))
					throw std::out_of_range("The accessible ListView column is absent.");
				if (Runtime)
					Patterns.Add(TAccessiblePattern::Invoke);
				break;
			case TListAccessiblePartKind::Group:
				if (Runtime && C.GetGroups().Get(Part.Index).Collapsible)
					Patterns.Add(TAccessiblePattern::ExpandCollapse);
				break;
			case TListAccessiblePartKind::Item:
				if (Runtime || C.GetOwnerData())
				{
					Patterns.Add(TAccessiblePattern::SelectionItem);
					Patterns.Add(TAccessiblePattern::ScrollItem);
					Patterns.Add(TAccessiblePattern::Invoke);
				}
				if (C.GetOwnerData())
					Patterns.Add(TAccessiblePattern::VirtualizedItem);
				break;
			case TListAccessiblePartKind::Cell:
				if (Runtime || C.GetOwnerData())
				{
					Patterns.Add(TAccessiblePattern::GridItem);
					Patterns.Add(TAccessiblePattern::TableItem);
				}
				if (C.GetOwnerData())
					Patterns.Add(TAccessiblePattern::Value);
				break;
		}
		return Patterns;
	}

	TAccessibleSnapshot ReadState(TAccessiblePartId Id) const override
	{
		auto& C = NativeListViewOwner(Owner_);
		const TNativeListViewRead Read(C);
		if (Id && C.GetOwnerData() && Id != TListViewAccessibilityAccess::Header(C))
		{
			const auto Part = Read.Part(Id);
			if (Part.Kind == TListAccessiblePartKind::Item || Part.Kind == TListAccessiblePartKind::Cell)
			{
				const bool Cell = Part.Kind == TListAccessiblePartKind::Cell;
				const int Row = static_cast<int>(Part.Index), Column = static_cast<int>(Part.Column);
				TAccessibleSnapshot S;
				S.Enabled = C.GetEnabled();
				auto Text = Read.Text(Row, Column);
				(void)Read.Part(Id);
				if (Cell)
				{
					S.Role = TAccessibleRole::Text;
					S.Name = C.GetColumns().Get(Column).Text;
					S.Value = std::move(Text);
					S.ReadOnly = true;
					S.GridItem = TAccessibleGridItem{ { Owner_, 0 }, Row, Column, 1, 1 };
					if (NativeListViewHeaderVisible(Read))
						S.ColumnHeaders.push_back({ Owner_, Read.Members->Columns[Column] });
				}
				else
				{
					S.Role = TAccessibleRole::DataItem;
					S.Name = std::move(Text);
					S.AutomationId = std::to_wstring(Row);
					S.Focusable = true;
					S.Selected = TListViewAccessibilityAccess::Selected(C, Row);
				}
				if (Read.Window)
				{
					S = ReadNativeAccessibleWindow(Read.Window, std::move(S));
					S.Focused = !Cell && S.Focused && C.GetFocusedRow() == Row;
					const RECT R = TListViewAccessibilityAccess::VirtualBounds(C, Row, Cell ? Column : -1);
					ClipNativeListViewPart(S, R, Read.Window, Read);
				}
				return S;
			}
		}
		auto S = TNativePassivePeer::ReadState(0);
		Read.Check();
		const bool Runtime = C.GetMode() == TCreationMode::Runtime;
		const auto Header = TListViewAccessibilityAccess::Header(C);
		if (!Id)
		{
			S.Role = Read.Members->Report ? TAccessibleRole::DataGrid : TAccessibleRole::List;
			S.Focused = S.Focused && Read.FocusIndex() < 0;
			if (Runtime)
			{
				S.SelectionPolicy = { C.GetMultiSelect(), false };
				S.Scroll = TListViewAccessibilityAccess::Scroll(C);
				Read.Check();
				S.Views = TAccessibleViews{ { ListViewId(C.GetStyle()) },
					{ { { 1 }, L"Report" }, { { 0 }, L"Icon" }, { { 2 }, L"Small icon" }, { { 3 }, L"List" } } };
				if (Read.Members->Report)
				{
					S.Grid = TAccessibleGrid{ static_cast<int>(Read.Rows()), static_cast<int>(Read.Members->Columns.size()) };
					S.TableOrder = TAccessibleTableOrder::RowMajor;
					if (NativeListViewHeaderVisible(Read))
						for (auto Part : Read.Members->Columns)
							S.ColumnHeaders.push_back({ Owner_, Part });
				}
			}
			return S;
		}
		S.Name.clear();
		S.Focused = false;
		S.Focusable = false;
		S.Selected = false;
		if (Id == Header)
		{
			if (!NativeListViewHeaderVisible(Read))
				throw std::out_of_range("The accessible ListView header is absent.");
			S.Role = TAccessibleRole::Header;
			const int Length = GetWindowTextLengthW(Read.Header->Window);
			if (Length)
			{
				S.Name.resize(Length + 1);
				S.Name.resize(GetWindowTextW(Read.Header->Window, S.Name.data(), Length + 1));
			}
			else
			{
				if (NamedHeader_.lock() != Read.Header)
				{
					DefaultHeaderName_ = DefaultHeaderName(Read.Header->Window);
					NamedHeader_ = Read.Header;
				}
				S.Name = DefaultHeaderName_;
			}
			S = ReadNativeAccessibleWindow(Read.Header->Window, std::move(S));
			S.Focusable = Runtime && C.GetHeaderTabStop() && S.Enabled;
			if (S.Focused && S.Focusable)
				S.Focused = Read.SendTo(Read.Header->Window, HDM_GETFOCUSEDITEM) < 0;
			Read.Check();
			return S;
		}
		const auto Part = Read.Part(Id);
		RECT Bounds{};
		switch (Part.Kind)
		{
			case TListAccessiblePartKind::Column:
				if (!NativeListViewHeaderVisible(Read))
					throw std::out_of_range("The accessible ListView column is absent.");
				S.Role = TAccessibleRole::HeaderItem;
				S.Name = C.GetColumns().Get(Part.Index).Text;
				S = ReadNativeAccessibleWindow(Read.Header->Window, std::move(S));
				Read.Check();
				S.Focusable = Runtime && C.GetHeaderTabStop() && S.Enabled;
				S.Focused = S.Focused && S.Focusable && Read.SendTo(Read.Header->Window, HDM_GETFOCUSEDITEM) == static_cast<LRESULT>(Part.Index);
				RequireGeometry(static_cast<BOOL>(Read.SendTo(Read.Header->Window, HDM_GETITEMRECT, Part.Index, reinterpret_cast<LPARAM>(&Bounds))),
					"HDM_GETITEMRECT accessible ListView column");
				ClipNativeListViewPart(S, Bounds, Read.Header->Window, Read);
				return S;
			case TListAccessiblePartKind::Group:
			{
				const auto Groups = C.GetGroups();
				const auto& Group = Groups.Get(Part.Index);
				S.Role = TAccessibleRole::Group;
				S.Name = Group.Text;
				if (Runtime && Group.Collapsible)
				{
					S.Expand = C.GetGroupCollapsed(Group.Key) ? TAccessibleExpandState::Collapsed : TAccessibleExpandState::Expanded;
					Read.Check();
				}
				const auto Items = C.GetItems();
				const bool Empty = std::none_of(Items.GetValues().begin(), Items.GetValues().end(),
					[&](const auto& Item)
					{
						return Item.GroupKey == Group.Key;
					});
				if (Read.Window && !Empty)
				{
					Bounds.top = S.Expand == TAccessibleExpandState::Collapsed ? LVGGR_HEADER : LVGGR_GROUP;
					RequireGeometry(static_cast<BOOL>(Read.Send(LVM_GETGROUPRECT, Part.Index + 1, reinterpret_cast<LPARAM>(&Bounds))),
						"LVM_GETGROUPRECT accessible ListView group");
				}
				break;
			}
			case TListAccessiblePartKind::Item:
			case TListAccessiblePartKind::Cell:
			{
				const auto Items = C.GetItems();
				const auto& Item = Items.Get(Part.Index);
				S.Enabled = S.Enabled && Item.Enabled;
				if (Read.Window)
					Read.RequireItem(Part.Index);
				const auto Group = TListViewAccessibilityAccess::ItemGroup(C, Part.Index);
				const bool Collapsed = Group >= 0 && C.GetGroupCollapsed(C.GetGroups().Get(static_cast<std::size_t>(Group)).Key);
				Read.Check();
				if (Part.Kind == TListAccessiblePartKind::Cell)
				{
					S.Role = TAccessibleRole::Text;
					S.Name = Part.Column ? Part.Column <= Item.SubItems.size() ? Item.SubItems[Part.Column - 1] : L"" : Item.Text;
					if (Runtime)
					{
						S.GridItem = TAccessibleGridItem{ { Owner_, 0 }, static_cast<int>(Part.Index), static_cast<int>(Part.Column), 1, 1 };
						if (NativeListViewHeaderVisible(Read))
							S.ColumnHeaders.push_back({ Owner_, Read.Members->Columns[Part.Column] });
					}
					Bounds.top = static_cast<LONG>(Part.Column);
					Bounds.left = LVIR_BOUNDS;
					if (Read.Window && !Collapsed)
						RequireGeometry(static_cast<BOOL>(Read.Send(LVM_GETSUBITEMRECT, Part.Index, reinterpret_cast<LPARAM>(&Bounds))),
							"LVM_GETSUBITEMRECT accessible ListView cell");
					if (Read.Window && !Collapsed && !Part.Column)
						Bounds.right = Bounds.left + static_cast<LONG>(Read.Send(LVM_GETCOLUMNWIDTH, 0));
				}
				else
				{
					S.Role = Read.Members->Report ? TAccessibleRole::DataItem : TAccessibleRole::ListItem;
					S.Name = Item.Text;
					S.Focusable = S.Enabled;
					S.Focused = Read.FocusIndex() == static_cast<LRESULT>(Part.Index);
					S.Selected = std::find(Read.Selection->Keys.begin(), Read.Selection->Keys.end(), Item.Key) != Read.Selection->Keys.end();
					Bounds.left = LVIR_BOUNDS;
					if (Read.Window && !Collapsed && (!Read.Members->Report || !Read.Members->Columns.empty()))
						RequireGeometry(static_cast<BOOL>(Read.Send(LVM_GETITEMRECT, Part.Index, reinterpret_cast<LPARAM>(&Bounds))),
							"LVM_GETITEMRECT accessible ListView row");
				}
				if (Collapsed)
				{
					S.Bounds = {};
					S.Offscreen = true;
					return S;
				}
				break;
			}
		}
		if (Read.Window)
			ClipNativeListViewPart(S, Bounds, Read.Window, Read);
		else
		{
			S.Bounds = {};
			S.Offscreen = true;
		}
		Read.Check();
		return S;
	}

	std::vector<TAccessibleReference> Children(TAccessiblePartId Id) const override
	{
		auto& C = NativeListViewOwner(Owner_);
		const TNativeListViewRead Read(C);
		std::vector<TAccessibleReference> Result;
		const auto Add = [&](TAccessiblePartId Part)
		{
			Result.push_back({ Owner_, Part });
		};
		if (Id == TListViewAccessibilityAccess::Header(C))
		{
			if (!NativeListViewHeaderVisible(Read))
				throw std::out_of_range("The accessible ListView header is absent.");
			Result.reserve(Read.Members->Columns.size());
			for (auto Part : Read.Members->Columns)
				Add(Part);
			return Result;
		}
		std::optional<TListAccessiblePart> Parent;
		if (Id)
			Parent = Read.Part(Id);
		if (Parent && Parent->Kind == TListAccessiblePartKind::Item)
		{
			if (Read.Members->Report)
			{
				Result.reserve(Read.Members->Columns.size());
				for (std::size_t Column = 0; Column < Read.Members->Columns.size(); ++Column)
					Add(Read.CellId(Parent->Index, Column));
			}
			return Result;
		}
		if (Parent && Parent->Kind != TListAccessiblePartKind::Group)
			return {};
		if (!Id)
		{
			if (!C.GetOwnerData())
				Result.reserve(1 + Read.Members->Groups.size() + Read.Rows());
			if (NativeListViewHeaderVisible(Read))
				Add(TListViewAccessibilityAccess::Header(C));
			if (!C.GetOwnerData())
				for (auto Part : Read.Members->Groups)
					Add(Part);
		}
		else if (C.GetGroupCollapsed(C.GetGroups().Get(Parent->Index).Key))
		{
			Read.Check();
			return {};
		}
		if (C.GetOwnerData())
		{
			const auto View = TListViewAccessibilityAccess::Viewport(C);
			for (int I = -1; (I = TListViewAccessibilityAccess::AdjacentRow(C, View, I, true)) >= 0;)
				Add(Read.RowId(I));
			return Result;
		}
		for (std::size_t I = 0; I < Read.Rows(); ++I)
		{
			const auto Group = TListViewAccessibilityAccess::ItemGroup(C, I);
			if ((!Id && Group < 0) || (Id && Group == static_cast<int>(Parent->Index)))
				Add(Read.Members->Items[I]);
		}
		Read.Check();
		return Result;
	}

	std::optional<TAccessibleReference> Parent(TAccessiblePartId Id) const override
	{
		auto& C = NativeListViewOwner(Owner_);
		if (!Id)
			return TNativePassivePeer::Parent(0);
		if (Id == TListViewAccessibilityAccess::Header(C))
			return TAccessibleReference{ Owner_, 0 };
		const auto Members = TListViewAccessibilityAccess::Members(C);
		const TNativeListViewRead Read(C);
		const auto Part = Read.Part(Id);
		if (Part.Kind == TListAccessiblePartKind::Column)
			return TAccessibleReference{ Owner_, TListViewAccessibilityAccess::Header(C) };
		if (Part.Kind == TListAccessiblePartKind::Cell)
			return TAccessibleReference{ Owner_, Read.RowId(Part.Index) };
		if (Part.Kind == TListAccessiblePartKind::Item && !C.GetOwnerData())
		{
			const auto Group = TListViewAccessibilityAccess::ItemGroup(C, Part.Index);
			if (Group >= 0)
				return TAccessibleReference{ Owner_, Members->Groups[static_cast<std::size_t>(Group)] };
		}
		return TAccessibleReference{ Owner_, 0 };
	}

	std::vector<TAccessibleReference> Selection(TAccessiblePartId Id) const override
	{
		auto& C = NativeListViewOwner(Owner_);
		const TNativeListViewRead Read(C);
		if (Id)
		{
			if (Id != TListViewAccessibilityAccess::Header(C))
				(void)Read.Part(Id);
			return {};
		}
		std::vector<TAccessibleReference> Result;
		if (C.GetOwnerData())
		{
			for (const auto& Range : TListViewAccessibilityAccess::SelectedRanges(C))
			{
				for (int Row = Range.First; Row < Range.End; ++Row)
					Result.push_back({ Owner_, Read.RowId(Row) });
			}
			return Result;
		}
		Result.reserve(Read.Selection->Keys.size());
		for (const auto& Key : Read.Selection->Keys)
		{
			const auto Index = TListViewAccessibilityAccess::ItemIndex(C, Key);
			if (Index < 0)
				throw std::out_of_range("The accessible ListView selection is unavailable.");
			Result.push_back({ Owner_, Read.RowId(Index) });
		}
		return Result;
	}

	void Execute(const TAccessibleRequest& Request) override
	{
		TListViewAccessibilityAccess::Execute(NativeListViewOwner(Owner_), Request);
	}

private:
	mutable std::weak_ptr<TNativeAccessibleOwnedWindow> NamedHeader_;
	mutable std::wstring DefaultHeaderName_;
	TComponentRef<TListView> Owner_;
};
