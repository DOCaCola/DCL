namespace
{
	std::optional<int> NativeListFocusIndex(const TListStamp& Stamp)
	{
		const auto& Data = *Stamp.Data;
		const auto Count = Stamp.SendNative(LVM_GETITEMCOUNT);
		if (!Count)
			return {};
		ListResult(*Count == static_cast<LRESULT>(Data.Items.GetCount()), "Native list item count differs.");
		const auto Index = Stamp.SendNative(LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_FOCUSED);
		if (!Index)
			return {};
		ListResult(*Index >= -1 && *Index < *Count, "Native list focus index differs.");
		const int Found = static_cast<int>(*Index);
		if (Found < 0 || TCollectionAccess::UsesOwnerData(*Stamp.Self.Get()))
			return Found;
		LVITEMW Row{};
		Row.mask = LVIF_PARAM | LVIF_GROUPID;
		Row.iItem = Found;
		const auto Read = Stamp.SendNative(LVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Row));
		if (!Read)
			return {};
		ListResult(*Read != FALSE, "Native list item readback failed.");
		ListResult(Row.lParam == Data.Cookies[static_cast<std::size_t>(Found)], "Native list item identity differs.");
		if (Data.ProjectedGroups)
		{
			ListResult(Row.iGroupId == ListGroupIndex(Data, static_cast<std::size_t>(Found)) + 1, "Native list group membership differs.");
			const auto Group = Stamp.SendNative(LVM_GETFOCUSEDGROUP);
			if (!Group)
				return {};
			if (*Group >= 0 && *Group != ListGroupIndex(Data, static_cast<std::size_t>(Found)))
				return -1;
		}
		return Found;
	}

	bool NativeListImages(const TListStamp& Stamp)
	{
		for (unsigned I = 0; I < 2; ++I)
		{
			const auto Kind = I == 0 ? LVSIL_SMALL : LVSIL_NORMAL;
			const auto Handle = Stamp.Leases[I] ? Stamp.Leases[I]->Handle : nullptr;
			if (!Stamp.Send(LVM_SETIMAGELIST, Kind, reinterpret_cast<LPARAM>(Handle)))
				return false;
		}
		return true;
	}

	std::optional<std::vector<std::string>> NativeListSelectedKeys(const TListStamp& Stamp)
	{
		const auto Count = Stamp.SendNative(LVM_GETITEMCOUNT);
		if (!Count)
			return {};
		ListResult(*Count == static_cast<LRESULT>(Stamp.Data->Items.GetCount()), "Native list item count differs.");
		std::vector<std::string> Keys;
		const bool OwnerData = TCollectionAccess::UsesOwnerData(*Stamp.Self.Get());
		for (int I = -1;;)
		{
			const auto Next = Stamp.SendNative(LVM_GETNEXTITEM, static_cast<WPARAM>(I), LVNI_SELECTED);
			if (!Next)
				return {};
			if (*Next == -1)
				break;
			ListResult(*Next > I && *Next < *Count, "Native selected list index differs.");
			I = static_cast<int>(*Next);
			if (!OwnerData)
			{
				LVITEMW Row{};
				Row.mask = LVIF_PARAM | LVIF_GROUPID;
				Row.iItem = I;
				const auto Read = Stamp.SendNative(LVM_GETITEMW, 0, reinterpret_cast<LPARAM>(&Row));
				if (!Read)
					return {};
				ListResult(*Read != FALSE && Row.lParam == Stamp.Data->Cookies[I], "Native selected list identity differs.");
				if (Stamp.Data->ProjectedGroups)
					ListResult(Row.iGroupId == ListGroupIndex(*Stamp.Data, I) + 1, "Native selected list group differs.");
			}
			Keys.push_back(Stamp.Data->Items.Get(I).Key);
		}
		ListResult(Stamp.Self.Get()->GetMultiSelect() || Keys.size() <= 1, "Native single-selection list has repeated state.");
		return Keys;
	}

	std::optional<int> NativeVirtualFocus(const TListStamp& Stamp)
	{
		const auto Focus = Stamp.SendNative(LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_FOCUSED);
		if (!Focus)
			return {};
		return *Focus >= 0 && *Focus < Stamp.State->VirtualCount ? static_cast<int>(*Focus) : -1;
	}

	std::optional<TListRowSelection> NativeVirtualSelection(const TListStamp& Stamp)
	{
		TListRowSelection Selected;
		const auto Count = Stamp.SendNative(LVM_GETSELECTEDCOUNT);
		if (!Count)
			return {};
		if (!*Count)
			return Selected;
		if (*Count == Stamp.State->VirtualCount)
		{
			Selected.Ranges.push_back({ 0, Stamp.State->VirtualCount });
			return Selected;
		}
		for (int Row = -1;;)
		{
			const auto Next = Stamp.SendNative(LVM_GETNEXTITEM, static_cast<WPARAM>(Row), LVNI_SELECTED);
			if (!Next)
				return {};
			if (*Next < 0 || *Next >= Stamp.State->VirtualCount)
				return Selected;
			Row = static_cast<int>(*Next);
			Selected.Append(Row);
		}
	}

	bool ReadVirtualRowState(const TListStamp& Stamp, UINT Mask)
	{
		if (Mask & LVIS_FOCUSED)
		{
			const auto Focus = NativeVirtualFocus(Stamp);
			if (!Focus)
				return false;
			Stamp.State->VirtualFocus = *Focus;
		}
		if (Mask & LVIS_SELECTED)
		{
			auto Selected = NativeVirtualSelection(Stamp);
			if (!Selected)
				return false;
			Stamp.State->VirtualSelection = std::move(*Selected);
		}
		return true;
	}

	bool SetNativeRowState(const TListStamp& Stamp, int Row, UINT Mask, UINT State)
	{
		LVITEMW Item{};
		Item.stateMask = Mask;
		Item.state = State;
		const auto Result = Stamp.SendNative(LVM_SETITEMSTATE, static_cast<WPARAM>(Row), reinterpret_cast<LPARAM>(&Item));
		if (!Result)
			return false;
		ListResult(*Result != FALSE, "Native list refused the row state.");
		return true;
	}

	template<class F>
	bool ChangeVirtualRowState(const TListStamp& Stamp, UINT Mask, F Apply)
	{
		TWidgetSuppression Quiet(Stamp.Widget);
		const auto ReadBack = [&]
		{
			if (Stamp.NativeModelCurrent())
				return ReadVirtualRowState(Stamp, Mask);
			// A count change ends this write. Read the state left on the surviving window against its new count.
			if (Stamp.NativeCurrent() && Stamp.State->OwnerData)
				ReadVirtualRowState(TListStamp(*Stamp.Self.Get()), Mask);
			return false;
		};
		bool Applied;
		try
		{
			Applied = Apply();
		}
		catch (...)
		{
			ReadBack();
			throw;
		}
		return ReadBack() && Applied;
	}

	// Native item state accepts one row or the whole list. Walk only the gaps between common runs.
	bool WriteSelectionDifference(
		const TListStamp& Stamp, std::uint64_t Write, const TListRowSelection& From, const TListRowSelection& Except, UINT State)
	{
		auto Skip = Except.Ranges.begin();
		for (const auto& Range : From.Ranges)
		{
			int Row = Range.First;
			while (Row < Range.End)
			{
				while (Skip != Except.Ranges.end() && Skip->End <= Row)
					++Skip;
				if (Skip != Except.Ranges.end() && Skip->First <= Row)
					Row = Skip->End;
				else
				{
					if (Write != Stamp.State->SelectionWrite || !SetNativeRowState(Stamp, Row, LVIS_SELECTED, State))
						return false;
					++Row;
				}
			}
		}
		return Write == Stamp.State->SelectionWrite;
	}

	bool WriteVirtualSelection(const TListStamp& Stamp, TListRowSelection Selection, TListRowSelection Previous)
	{
		const auto Write = ++Stamp.State->SelectionWrite;
		return ChangeVirtualRowState(Stamp, LVIS_SELECTED,
			[&]
			{
				const int Count = Stamp.State->VirtualCount;
				if (!Count)
					return true;
				if (!Stamp.Self.Get()->GetMultiSelect() || Selection.Ranges.empty())
				{
					if (!SetNativeRowState(Stamp, -1, LVIS_SELECTED, 0))
						return false;
					Previous.Ranges.clear();
				}
				else if (Selection.Count() == Count || (Previous.Ranges.empty() && Selection.Count() > Count / 2))
				{
					if (!SetNativeRowState(Stamp, -1, LVIS_SELECTED, LVIS_SELECTED))
						return false;
					Previous.Ranges.assign(1, { 0, Count });
				}
				return WriteSelectionDifference(Stamp, Write, Previous, Selection, 0) &&
					WriteSelectionDifference(Stamp, Write, Selection, Previous, LVIS_SELECTED);
			});
	}

	bool WriteVirtualFocus(const TListStamp& Stamp, int Focus)
	{
		const auto Previous = NativeVirtualFocus(Stamp);
		if (!Previous)
			return false;
		Stamp.State->VirtualFocus = *Previous;
		if (*Previous == Focus)
			return true;
		return ChangeVirtualRowState(Stamp, LVIS_FOCUSED,
			[&]
			{
				return SetNativeRowState(Stamp, Focus < 0 ? *Previous : Focus, LVIS_FOCUSED, Focus < 0 ? 0 : LVIS_FOCUSED);
			});
	}

	bool NativeListSelection(const TListStamp& Stamp)
	{
		const auto& Data = *Stamp.Data;
		if (Stamp.State->OwnerData)
		{
			const int Focus = Stamp.State->VirtualFocus;
			auto Previous = NativeVirtualSelection(Stamp);
			return Previous && WriteVirtualSelection(Stamp, Stamp.State->VirtualSelection, std::move(*Previous)) && WriteVirtualFocus(Stamp, Focus);
		}
		const auto Current = Stamp.State->Current;
		const auto Focused = ListIndex(Data, Current->FocusedKey);
		LVITEMW Row{};
		Row.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
		const auto Set = [&](int I) -> bool
		{
			if (TCollectionAccess::UsesOwnerData(*Stamp.Self.Get()))
			{
				const auto Result = Stamp.SendNative(LVM_SETITEMSTATE, static_cast<WPARAM>(I), reinterpret_cast<LPARAM>(&Row));
				if (!Result)
					return false;
				ListResult(*Result != FALSE, "Virtual list selection publication failed.");
				return true;
			}
			LVITEMINDEX Index{ I, -1 };
			const auto Result = Stamp.SendNative(LVM_SETITEMINDEXSTATE, reinterpret_cast<WPARAM>(&Index), reinterpret_cast<LPARAM>(&Row));
			if (!Result)
				return false;
			if (FAILED(static_cast<HRESULT>(*Result)))
				throw std::system_error(static_cast<HRESULT>(*Result), std::system_category(), "Native list indexed state publication");
			return true;
		};
		if (TCollectionAccess::UsesOwnerData(*Stamp.Self.Get()))
		{
			if (Data.Items.GetCount() && !Set(-1))
				return false;
		}
		else
		{
			for (std::size_t I = 0; I < Data.Items.GetCount(); ++I)
				if (!Set(static_cast<int>(I)))
					return false;
		}
		for (const auto& Key : Current->Keys)
		{
			Row.stateMask = Row.state = LVIS_SELECTED;
			if (!Set(ListIndex(Data, Key)))
				return false;
		}
		if (Focused >= 0)
		{
			Row.stateMask = Row.state = LVIS_FOCUSED;
			if (!Set(Focused))
				return false;
		}
		if (!Stamp.SendNative(LVM_SETSELECTIONMARK, 0, ListIndex(Data, Stamp.State->SelectionMark)))
			return false;
		const auto ActualSelected = NativeListSelectedKeys(Stamp);
		if (!ActualSelected)
			return false;
		const auto ActualFocused = NativeListFocusIndex(Stamp);
		if (!ActualFocused)
			return false;
		ListResult(*ActualSelected == Current->Keys && *ActualFocused == Focused, "Native list selected/focused keys differ.");
		return true;
	}

	bool NativeListGroups(const TListStamp& Stamp, bool Rebuild)
	{
		if (TCollectionAccess::UsesOwnerData(*Stamp.Self.Get()) || Stamp.Self.Get()->GetStyle() == TListViewStyle::List)
			return true;
		const auto& Data = *Stamp.Data;
		if (Rebuild)
		{
			if (!Stamp.SendNative(LVM_REMOVEALLGROUPS))
				return false;
			const auto Count = Stamp.SendNative(LVM_GETGROUPCOUNT);
			if (!Count)
				return false;
			ListResult(*Count == 0, "Native list group reset differs.");
		}
		for (std::size_t I = 0; I < Data.ProjectedGroups; ++I)
		{
			const auto& V = Data.Groups.Get(I);
			LVGROUP Group{ sizeof(Group) };
			Group.mask = LVGF_HEADER | LVGF_STATE | (Rebuild ? LVGF_GROUPID : 0);
			Group.iGroupId = static_cast<int>(I) + 1;
			Group.pszHeader = const_cast<wchar_t*>(V.Text.c_str());
			Group.stateMask = LVGS_COLLAPSIBLE | LVGS_COLLAPSED;
			Group.state = (V.Collapsible ? LVGS_COLLAPSIBLE : 0) | (Stamp.State->Collapsed[I] ? LVGS_COLLAPSED : 0);
			const auto Result =
				Stamp.SendNative(Rebuild ? LVM_INSERTGROUP : LVM_SETGROUPINFO, Rebuild ? I : Group.iGroupId, reinterpret_cast<LPARAM>(&Group));
			if (!Result)
				return false;
			ListResult(*Result != -1, "Native list group publication failed.");
		}
		const auto Result = Stamp.SendNative(LVM_ENABLEGROUPVIEW, Data.ProjectedGroups != 0);
		if (!Result)
			return false;
		ListResult(*Result != -1, "Native list group view failed.");
		// Enabling group view adds LVS_AUTOARRANGE, and disabling it keeps the bit.
		// A report view without groups returns to the style of a new window.
		if (!Data.ProjectedGroups && Stamp.Self.Get()->GetStyle() == TListViewStyle::Report)
		{
			const auto Style = GetWindowLongPtrW(Stamp.Window, GWL_STYLE);
			if (!Stamp.NativeModelCurrent())
				return false;
			if (Style & LVS_AUTOARRANGE)
			{
				if (!SetWindowLongPtrW(Stamp.Window, GWL_STYLE, Style & ~LVS_AUTOARRANGE))
					NativeError("List group view style");
				if (!Stamp.NativeModelCurrent())
					return false;
			}
		}
		return true;
	}

	bool NativeListContent(const TListStamp& Stamp, bool Rebuild)
	{
		if (TCollectionAccess::UsesOwnerData(*Stamp.Self.Get()))
		{
			const auto Count = Stamp.Send(LVM_SETITEMCOUNT, Stamp.Self.Get()->GetItemCount(), LVSICF_NOINVALIDATEALL | LVSICF_NOSCROLL);
			if (!Count)
				return false;
			ListResult(*Count != FALSE, "Virtual list row count publication failed.");
			return NativeListImages(Stamp);
		}
		const auto& Data = *Stamp.Data;
		if (Rebuild)
		{
			if (std::exchange(Stamp.State->EditingRow, -1) >= 0 && !Stamp.Send(LVM_CANCELEDITLABEL))
				return false;
			const auto Result = Stamp.Send(LVM_DELETEALLITEMS);
			if (!Result)
				return false;
			ListResult(*Result != FALSE, "Native list reset failed.");
		}
		if (!NativeListGroups(Stamp, Rebuild))
			return false;
		for (std::size_t I = 0; I < Data.Items.GetCount(); ++I)
		{
			const auto& V = Data.Items.Get(I);
			LVITEMW Row{};
			Row.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM | LVIF_GROUPID;
			Row.iItem = static_cast<int>(I);
			Row.pszText = const_cast<wchar_t*>(V.Text.c_str());
			Row.lParam = Data.Cookies[I];
			Row.iImage = V.ImageIndex ? static_cast<int>(*V.ImageIndex) : I_IMAGENONE;
			const auto Group = Data.Index.ItemGroups[I];
			Row.iGroupId = Group < 0 ? I_GROUPIDNONE : Group + 1;
			if (Stamp.State->CheckBoxes && !Rebuild)
			{
				Row.mask |= LVIF_STATE;
				Row.stateMask = LVIS_STATEIMAGEMASK;
				Row.state = INDEXTOSTATEIMAGEMASK(Stamp.State->CheckedKeys.contains(V.Key) ? 2 : 1);
			}
			if (Rebuild)
				WidgetFail(TWidgetFault::AddRow);
			const auto Result = Stamp.Send(Rebuild ? LVM_INSERTITEMW : LVM_SETITEMW, 0, reinterpret_cast<LPARAM>(&Row));
			if (!Result)
				return false;
			ListResult(Rebuild ? *Result == static_cast<LRESULT>(I) : *Result != FALSE, "Native list item publication failed.");
			// Inserting into a checkbox list always initializes the native state image to unchecked.
			if (Rebuild && Stamp.State->CheckBoxes && Stamp.State->CheckedKeys.contains(V.Key))
			{
				LVITEMW Check{};
				Check.stateMask = LVIS_STATEIMAGEMASK;
				Check.state = INDEXTOSTATEIMAGEMASK(2);
				const auto Applied = Stamp.Send(LVM_SETITEMSTATE, I, reinterpret_cast<LPARAM>(&Check));
				if (!Applied)
					return false;
				ListResult(*Applied != FALSE, "Native list check state failed.");
			}
			if (Stamp.Self.Get()->GetStyle() == TListViewStyle::Report)
				for (std::size_t Column = 0; Column + 1 < Data.Columns.GetCount(); ++Column)
				{
					Row.iSubItem = static_cast<int>(Column) + 1;
					Row.pszText = Column < V.SubItems.size() ? const_cast<wchar_t*>(V.SubItems[Column].c_str()) : const_cast<wchar_t*>(L"");
					const auto Cell = Stamp.Send(LVM_SETITEMTEXTW, I, reinterpret_cast<LPARAM>(&Row));
					if (!Cell)
						return false;
					ListResult(*Cell != FALSE, "Native list subitem publication failed.");
				}
		}
		const auto Count = Stamp.Send(LVM_GETITEMCOUNT);
		if (!Count)
			return false;
		ListResult(*Count == static_cast<LRESULT>(Data.Items.GetCount()), "Native list item count differs.");
		return NativeListImages(Stamp);
	}

	bool UpdateListColumn(const TListStamp& Stamp, HWND Header, int Index, const TListViewColumn* Before, bool Shifted, std::optional<int> Width)
	{
		const auto& After = Stamp.Data->Columns.Get(Index);
		LVCOLUMNW Column{};
		if (!Before || Before->Text != After.Text)
		{
			Column.mask |= LVCF_TEXT;
			Column.pszText = const_cast<wchar_t*>(After.Text.c_str());
		}
		if (!Before || Shifted)
		{
			Column.mask |= LVCF_SUBITEM;
			Column.iSubItem = Index;
		}
		if (Width)
		{
			Column.mask |= LVCF_WIDTH;
			Column.cx = *Width;
		}
		const bool Align = !Before || Before->Alignment != After.Alignment;
		const bool Sort = Before ? Before->SortIndicator != After.SortIndicator : After.SortIndicator != TListSortIndicator::None;
		HDITEMW Format{};
		Format.mask = HDI_FORMAT;
		if (Before && (Align || Sort))
		{
			const auto Ok = Header_GetItem(Header, Index, &Format);
			if (!Stamp.Current())
				return false;
			ListResult(Ok, "List header format read failed.");
		}
		if (Align)
		{
			if (Before)
			{
				LVCOLUMNW Existing{};
				Existing.mask = LVCF_FMT;
				const auto Read = Stamp.Send(LVM_GETCOLUMNW, Index, reinterpret_cast<LPARAM>(&Existing));
				if (!Read)
					return false;
				ListResult(*Read != FALSE, "List column format read failed.");
				Column.fmt = Existing.fmt & ~LVCFMT_JUSTIFYMASK;
			}
			Column.mask |= LVCF_FMT;
			Column.fmt |= static_cast<int>(After.Alignment);
		}
		if (Column.mask)
		{
			const auto Applied = Stamp.Send(Before ? LVM_SETCOLUMNW : LVM_INSERTCOLUMNW, Index, reinterpret_cast<LPARAM>(&Column));
			if (!Applied)
				return false;
			ListResult(Before ? *Applied != FALSE : *Applied == Index, "List column publication failed.");
		}
		// The native list initially forces column zero to left alignment.
		if (!Before && !Index && After.Alignment != THeaderAlignment::Left)
		{
			Column.mask = LVCF_FMT;
			const auto Applied = Stamp.Send(LVM_SETCOLUMNW, Index, reinterpret_cast<LPARAM>(&Column));
			if (!Applied)
				return false;
			ListResult(*Applied != FALSE, "List column alignment failed.");
		}
		if (Sort || (Before && Align))
		{
			if (!Before)
			{
				const auto Ok = Header_GetItem(Header, Index, &Format);
				if (!Stamp.Current())
					return false;
				ListResult(Ok, "List header format read failed.");
			}
			if (Align)
				Format.fmt = (Format.fmt & ~HDF_JUSTIFYMASK) | static_cast<int>(After.Alignment);
			if (Sort)
			{
				Format.fmt &= ~(HDF_SORTUP | HDF_SORTDOWN);
				if (After.SortIndicator == TListSortIndicator::Ascending)
					Format.fmt |= HDF_SORTUP;
				if (After.SortIndicator == TListSortIndicator::Descending)
					Format.fmt |= HDF_SORTDOWN;
			}
			const auto Ok = Header_SetItem(Header, Index, &Format);
			if (!Stamp.Current())
				return false;
			ListResult(Ok, "List header format publication failed.");
		}
		if (Before && (Align || Width))
		{
			// Header format changes repaint the heading. The list also needs to
			// redraw aligned cells, and a width change moves cells to their right.
			RECT Band{}, Client{};
			const auto Ok = Header_GetItemRect(Header, Index, &Band);
			if (!Stamp.Current())
				return false;
			ListResult(Ok, "List header rectangle read failed.");
			MapWindowPoints(Header, Stamp.Window, reinterpret_cast<POINT*>(&Band), 2);
			if (!GetClientRect(Stamp.Window, &Client))
				NativeError("List client bounds");
			Band.top = Client.top;
			Band.bottom = Client.bottom;
			if (Width)
				Band.right = Client.right;
			if (!InvalidateRect(Stamp.Window, &Band, FALSE))
				NativeError("List column invalidation");
		}
		return true;
	}

	// Inserting or removing a native column can shift the stored cell texts. The
	// public row model addresses cells by logical slot, independently of headings.
	bool ReconcileShiftedCells(const TListStamp& Stamp, const TListColumnSplice& Edit)
	{
		if (TCollectionAccess::UsesOwnerData(*Stamp.Self.Get()))
			return true;
		std::wstring Buffer;
		const auto Count = Stamp.Data->Columns.GetCount();
		for (size_t I = 0; I < Stamp.Data->Items.GetCount(); ++I)
		{
			const auto& Row = Stamp.Data->Items.Get(I);
			const auto End = std::min(Count, 1 + Row.SubItems.size() + Edit.Added);
			for (size_t J = Edit.First; J < End; ++J)
			{
				const std::wstring_view Text = !J ? Row.Text : J <= Row.SubItems.size() ? std::wstring_view(Row.SubItems[J - 1]) : L"";
				Buffer.resize(Text.size() + 2);
				LVITEMW Cell{};
				Cell.iSubItem = static_cast<int>(J);
				Cell.pszText = Buffer.data();
				Cell.cchTextMax = static_cast<int>(Buffer.size());
				const auto Read = Stamp.Send(LVM_GETITEMTEXTW, I, reinterpret_cast<LPARAM>(&Cell));
				if (!Read)
					return false;
				if (std::wstring_view(Buffer.data(), static_cast<size_t>(*Read)) == Text)
					continue;
				Cell.pszText = const_cast<wchar_t*>(Text.data());
				const auto Applied = Stamp.Send(LVM_SETITEMTEXTW, I, reinterpret_cast<LPARAM>(&Cell));
				if (!Applied)
					return false;
				ListResult(*Applied != FALSE, "Native list subitem publication failed.");
			}
		}
		return true;
	}

	bool NativeListColumns(const TListStamp& Stamp, bool KeepCells = false)
	{
		if (Stamp.Self.Get()->GetStyle() != TListViewStyle::Report)
			return !KeepCells || NativeListWidths(Stamp);
		auto& Installed = Stamp.State->InstalledColumns;
		const auto& After = Stamp.Data->Columns;
		if (Installed && *Installed == After)
			return true;
		const auto H = Stamp.Send(LVM_GETHEADER);
		if (!H)
			return false;
		const auto Header = reinterpret_cast<HWND>(*H);
		const auto Before = std::exchange(Installed, std::nullopt);
		// A nested write can supersede an incomplete projection. In that case the
		// native header, rather than either model revision, owns the current count.
		if (!Before)
		{
			auto Count = Header_GetItemCount(Header);
			if (!Stamp.Current())
				return false;
			ListResult(Count >= 0, "List header count read failed.");
			while (Count--)
			{
				const auto Removed = Stamp.Send(LVM_DELETECOLUMN, Count);
				if (!Removed)
					return false;
				ListResult(*Removed != FALSE, "List column removal failed.");
			}
		}
		const auto Old = Before.value_or(TListColumnCollection{});
		const TListColumnSplice Edit(Old, After);
		for (int I = 0; I < Edit.Removed; ++I)
		{
			const auto Removed = Stamp.Send(LVM_DELETECOLUMN, Edit.First);
			if (!Removed)
				return false;
			ListResult(*Removed != FALSE, "List column removal failed.");
		}
		const bool Structure = Edit.Removed || Edit.Added;
		bool SizeChanged = Structure;
		for (int I = 0; !SizeChanged && I < static_cast<int>(After.GetCount()); ++I)
			SizeChanged = Old.Get(I).Width != After.Get(I).Width;
		int InitialClientWidth = 0;
		std::optional<TListColumnWidthProjection> Widths;
		auto& Exact = Stamp.State->ExactColumnPixels;
		if (SizeChanged)
		{
			RECT Client{};
			if (!GetClientRect(Stamp.Window, &Client))
				NativeError("List client bounds");
			if (Stamp.State->ExactColumnDpi != Stamp.Dpi)
				Exact.clear();
			InitialClientWidth = Client.right;
			Widths.emplace(After, *Stamp.Dpi, InitialClientWidth, Exact);
		}
		for (int I = 0; I < static_cast<int>(After.GetCount()); ++I)
		{
			const auto From = Edit.Previous(I);
			std::optional<int> Width;
			if (Widths)
				Width = Widths->Advance(After.Get(I).Width, Exact.empty() ? -1 : Exact[I]);
			if (From >= 0 && Width)
			{
				// Insertions before this slot have already shifted its native index.
				const auto Actual = Stamp.Send(LVM_GETCOLUMNWIDTH, I);
				if (!Actual)
					return false;
				if (*Actual == *Width)
					Width.reset();
			}
			if (!UpdateListColumn(Stamp, Header, I, From >= 0 ? &Old.Get(From) : nullptr, From != I, Width))
				return false;
		}
		// Native insertion and deletion preserve the display order of surviving
		// columns. Only a fresh header needs to restore the saved order explicitly.
		if (!Old.GetCount() && !Stamp.State->ColumnOrder.empty())
		{
			const auto& Order = Stamp.State->ColumnOrder;
			const auto Applied = Stamp.Send(LVM_SETCOLUMNORDERARRAY, Order.size(), reinterpret_cast<LPARAM>(Order.data()));
			if (!Applied)
				return false;
			ListResult(*Applied != FALSE, "List display order publication failed.");
		}
		// A changed horizontal extent can also show or hide the vertical scrollbar.
		if (Widths &&
			std::ranges::any_of(After.GetValues(),
				[](const auto& C)
				{
					return C.Width == -1;
				}))
		{
			RECT Client{};
			if (!GetClientRect(Stamp.Window, &Client))
				NativeError("List client bounds");
			if (Client.right != InitialClientWidth && !NativeListWidths(Stamp))
				return false;
		}
		if (KeepCells && Structure && !ReconcileShiftedCells(Stamp, Edit))
			return false;
		Installed = After;
		return true;
	}

	bool NativeListWidths(const TListStamp& Stamp)
	{
		const auto Style = Stamp.Self.Get()->GetStyle();
		if (Style != TListViewStyle::Report && Style != TListViewStyle::List)
			return true;
		RECT Client{};
		if (!GetClientRect(Stamp.Window, &Client))
			NativeError("List client bounds");
		const auto Dpi = *Stamp.Self.Get()->GetWindowDpi();
		auto& Exact = Stamp.State->ExactColumnPixels;
		if (Stamp.State->ExactColumnDpi != Dpi)
			Exact.clear();
		const auto Apply = [&](std::size_t Index, int Width)
		{
			const auto Current = Stamp.Send(LVM_GETCOLUMNWIDTH, Index);
			if (!Current)
				return false;
			if (*Current == Width)
				return true;
			const auto Result = Stamp.Send(LVM_SETCOLUMNWIDTH, Index, Width);
			if (!Result)
				return false;
			ListResult(*Result != FALSE, "Native list column sizing failed.");
			return true;
		};
		const auto& Columns = Stamp.Data->Columns;
		if (Style == TListViewStyle::List)
		{
			// The native list repeats a single column of primary labels across its client.
			const int Logical = Columns.GetCount() ? Columns.Get(0).Width : -1;
			return Apply(0, Logical < 0 ? Client.right : ListColumnMeasure(Logical, Dpi, Exact.empty() ? -1 : Exact.front()).Pixels());
		}
		TListColumnWidthProjection Widths(Columns, Dpi, Client.right, Exact);
		for (std::size_t I = 0; I < Columns.GetCount(); ++I)
			if (!Apply(I, Widths.Advance(Columns.Get(I).Width, Exact.empty() ? -1 : Exact[I])))
				return false;
		return true;
	}

	bool NativeListSpacing(const TListStamp& Stamp)
	{
		auto* C = Stamp.Self.Get();
		const auto Spacing = C->GetIconSpacing();
		if (C->GetStyle() != TListViewStyle::Icon || !Spacing)
			return true;
		const auto Pixels = ProjectListIconSpacing(Spacing, *C->GetWindowDpi()).value();
		if (!Stamp.Send(LVM_SETICONSPACING, 0, MAKELPARAM(Pixels.Width, Pixels.Height)))
			return false;
		const auto Actual = Stamp.Send(LVM_GETITEMSPACING, FALSE);
		if (!Actual)
			return false;
		ListResult(TPixelSize{ LOWORD(*Actual), HIWORD(*Actual) } == Pixels, "Native icon spacing differs.");
		return true;
	}
}
