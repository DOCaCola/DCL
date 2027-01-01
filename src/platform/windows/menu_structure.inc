struct TMenuOwnershipView
{
	TComponent* Source = nullptr;
	TComponent* Destination = nullptr;
	std::span<const TComponentRef<TComponent>> Moving;
	std::size_t Position = 0;
	const TMenuOverride* Value = nullptr;
	std::span<const TMenuOverride> Departures;

	const TMenuOverride* Find(TMenuItem& Item) const
	{
		if (Value && Value->Item == &Item)
			return Value;
		for (const auto& Entry : Departures)
			if (Entry.Item == &Item)
				return &Entry;
		return nullptr;
	}

	std::vector<TComponentRef<TMenuItem>> Children(TComponent& Owner) const
	{
		std::vector<TComponentRef<TMenuItem>> Result;
		Result.reserve(Owner.GetComponentCount() + Moving.size());
		for (std::size_t I = 0; I < Owner.GetComponentCount(); ++I)
		{
			auto& Child = Item(Owner, I);
			if (&Owner == Source &&
				std::any_of(Moving.begin(), Moving.end(),
					[&](const auto& R)
					{
						return R.Get() == &Child;
					}))
				continue;
			Result.emplace_back(Child);
		}
		if (&Owner == Destination)
		{
			auto At = Result.begin() + Position;
			for (const auto& Ref : Moving)
				At = Result.insert(At, TComponentRef<TMenuItem>(*static_cast<TMenuItem*>(Ref.Get()))) + 1;
		}
		return Result;
	}
};

struct TMenuStructure final : TMenuStructureWork
{
	struct TBinding
	{
		std::shared_ptr<TFormCommands> Commands;
		TNativeCommandReservation Ids;
		std::uint64_t Revision;
		HWND Window;
		std::vector<TIssuedMenuCommand> Issued;
	};

	struct TRoot
	{
		std::shared_ptr<TMenuState> Menu;
		std::shared_ptr<TFormCommands> Commands;
		std::shared_ptr<TNativeMenu> Before;
		std::uint64_t Meaning;
		bool Changed = false, Main = false;
	};

	struct TNewMenu
	{
		HMENU Handle;
		std::unique_ptr<TNativeMenuStorage> Storage;
	};

	std::vector<TMenuInputChange> InputChanges;
	std::vector<std::shared_ptr<TMenuStructure>> Previous;
	std::vector<std::shared_ptr<TMenuState>> Affected;
	std::vector<TBinding> Bindings;
	std::vector<TRoot> Roots;

	struct TNativeRoot
	{
		std::shared_ptr<TNativeMenu> Native;
		std::vector<TMenuNativeBranch> Branches, EmptyBranches;
		std::vector<TMenuNativeRow> Rows;
		std::vector<std::shared_ptr<const TMenuImage>> Images;
		std::vector<bool> ChangedRows, InsertedRows;
		std::vector<TMenuEntry> Entries;
		std::vector<TMenuAnnotationSlot> Slots;
		std::optional<TDpi> Dpi;
		std::unique_ptr<std::optional<TFormAccess::TClientFrameUpdate>> Frame;
	};

	struct TBranchEdit
	{
		std::size_t Owner, Branch;
		std::size_t Destination = SIZE_MAX, Target = SIZE_MAX;
		HMENU Handle;
		UINT First = UINT_MAX;
		std::vector<TMenuNativeMember> Before;
		std::vector<std::size_t> Remove;
	};

	struct TNativePayload
	{
		std::vector<TNativeRoot> Roots;
		std::vector<TComponentId> ExplicitMoves;
		std::vector<std::shared_ptr<TNewMenu>> NewMenus;
		std::vector<std::unique_ptr<TNativeMenuStorage>> Detached;
		std::vector<TBranchEdit> Edits;
	};

	std::unique_ptr<TNativePayload> Reconciliation;

	TNativeRoot& NativeOf(const TRoot& Root) const noexcept
	{
		return Reconciliation->Roots[static_cast<std::size_t>(&Root - Roots.data())];
	}

	void PrepareNativePayload()
	{
		const bool Required =
			std::any_of(Roots.begin(), Roots.end(),
				[](const auto& Root)
				{
					return Root.Before ||
						(Root.Commands && Root.Menu->Source && Root.Commands->Window && (Root.Main || Root.Menu->StructureRecovery));
				}) ||
			std::any_of(Previous.begin(), Previous.end(),
				[](const auto& Prior)
				{
					return bool(Prior->Reconciliation);
				});
		if (!Required)
			return;
		Reconciliation = std::make_unique<TNativePayload>();
		Reconciliation->Roots.reserve(Roots.size());
		for (const auto& Root : Roots)
			Reconciliation->Roots.push_back({ Root.Before });
		DCL_MENU_STRUCTURE_COUNT(NativePayloadCreated);
	}

	bool Published = false, Finished = false, SharedRetired = false;

	void AddMenu(const std::shared_ptr<TMenuState>& Menu, bool Changed)
	{
		if (!Menu)
			return;
		const auto At = std::find(Affected.begin(), Affected.end(), Menu);
		if (At != Affected.end())
		{
			Roots[At - Affected.begin()].Changed |= Changed;
			return;
		}
		Affected.push_back(Menu);
		const auto Commands = Menu->Form ? State(*Menu->Form.Get()) : nullptr;
		Roots.push_back({ Menu, Commands, Menu->Native, Menu->Meaning, Changed, Commands && Commands->Main == Menu });
	}

	TBinding& Binding(const std::shared_ptr<TFormCommands>& Commands)
	{
		const auto At = std::find_if(Bindings.begin(), Bindings.end(),
			[&](const auto& B)
			{
				return B.Commands == Commands;
			});
		if (At != Bindings.end())
			return *At;
		ReserveRevision(Commands);
		Bindings.push_back({ Commands, ReserveIds(Commands), Commands->Revision, Commands->Window });
		return Bindings.back();
	}

	HMENU Existing(TComponentId Source, const std::shared_ptr<TFormCommands>& Commands) const
	{
		if (Reconciliation)
			for (const auto& Root : Roots)
				if (Root.Commands == Commands && NativeOf(Root).Native)
					for (const auto& B : NativeOf(Root).Native->Branches)
						if (B.Source.GetIdentity() == Source)
							return B.Handle;
		for (const auto& Prior : Previous)
			if (auto Handle = Prior->Existing(Source, Commands))
				return Handle;
		return nullptr;
	}

	TNativeMenuStorage* Storage(HMENU Handle) const noexcept
	{
		if (Reconciliation)
			for (const auto& Root : Roots)
				if (NativeOf(Root).Native && NativeOf(Root).Native->Root)
					if (auto* Result = NativeOf(Root).Native->Root->Find(Handle))
						return Result;
		if (Reconciliation)
			for (const auto& New : Reconciliation->NewMenus)
				if (New->Storage)
					if (auto* Result = New->Storage->Find(Handle))
						return Result;
		if (Reconciliation)
			for (const auto& Node : Reconciliation->Detached)
				if (Node)
					if (auto* Result = Node->Find(Handle))
						return Result;
		for (const auto& Prior : Previous)
			if (auto* Result = Prior->Storage(Handle))
				return Result;
		return nullptr;
	}

	void PrepareBranch(std::size_t RootIndex, TComponent& Owner, HMENU Handle, HMENU Parent, const TMenuOwnershipView& View,
		TNativeCommandIds::TReservation& Ids, TDpi Dpi)
	{
		DCL_MENU_STRUCTURE_COUNT(BranchPreparation);
		auto& Root = Roots[RootIndex];
		const auto BranchIndex = NativeOf(Root).Branches.size();
		NativeOf(Root).Branches.push_back({ TComponentRef<TComponent>(Owner), Handle, Parent, {} });
		const auto Children = View.Children(Owner);
		NativeOf(Root).Branches[BranchIndex].Members.reserve(Children.size());
		for (const auto& Ref : Children)
		{
			auto& Node = *Ref.Get();
			const auto* Value = View.Find(Node);
			if (!(Value ? Value->Visible : Node.Visible_))
				continue;
			const auto Kind = Value ? Value->Kind : Node.Kind_;
			const auto Presentation =
				MenuPresentation(Node, { Root.Commands->Actions.Get(), Root.Menu->Source.Get(), Root.Commands->Form.Get() }, Value);
			const auto Action = Presentation.Action;
			const auto Caption = Presentation.Caption;
			const bool Enabled = Presentation.Enabled, Checked = Presentation.Checked;
			auto Shortcut = Presentation.Shortcut;
			const auto Position = static_cast<UINT>(NativeOf(Root).Branches[BranchIndex].Members.size());
			const auto Slot = NativeOf(Root).Slots.size();
			NativeOf(Root).Slots.push_back({ Handle, Position + 1, Ref, Kind, ParseCaption(Caption).Text, Shortcut, {}, 0 });
			NativeOf(Root).Slots.back().NativeRole =
				Kind == TMenuItemKind::Separator && !(Root.Main && !Parent) ? ROLE_SYSTEM_SEPARATOR : ROLE_SYSTEM_MENUITEM;
			HMENU Submenu = nullptr;
			std::uint16_t Id = 0;
			if (Kind == TMenuItemKind::Submenu)
			{
				Submenu = Existing(Node.GetIdentity(), Root.Commands);
				if (!Submenu)
				{
					auto StorageOwner = std::make_unique<TNativeMenuStorage>(false, &NativeOf(Root).Native->Annotations.Slots);
					Submenu = StorageOwner->Handle();
					Reconciliation->NewMenus.push_back(std::make_shared<TNewMenu>(Submenu, std::move(StorageOwner)));
				}
				PrepareBranch(RootIndex, Node, Submenu, Handle, View, Ids, Dpi);
			}
			else if (Kind == TMenuItemKind::Command)
				Id = Ids.Relocate(Node, *Root.Menu->Source.Get(), Root.Menu);
			NativeOf(Root).Branches[BranchIndex].Members.push_back(
				{ Ref, Kind, Id, Submenu, Kind == TMenuItemKind::Separator ? MFT_SEPARATOR | MenuItemType(Node, Value) : MFT_SEPARATOR });
			if (Kind == TMenuItemKind::Separator)
				continue;
			std::shared_ptr<const TMenuInputIdentity> Lifetime;
			if (Id)
			{
				for (const auto& Before : Roots)
					if (Before.Commands == Root.Commands && Before.Before)
						for (const auto& Old : Before.Menu->Entries)
							if (Old.Item.GetIdentity() == Node.GetIdentity() && Old.Id == Id)
								Lifetime = Old.Lifetime;
				if (!Lifetime)
					Lifetime = std::make_shared<TMenuInputIdentity>();
			}
			NativeOf(Root).Entries.push_back({ Id, Ref, Action, Handle, Position, Slot, std::move(Lifetime) });
			std::wstring Text(Caption);
			if (!Shortcut.empty())
				Text += L"\t" + Shortcut;
			NativeOf(Root).Rows.push_back({ std::move(Text),
				static_cast<UINT>((Enabled ? MFS_ENABLED : MFS_DISABLED) | (Checked ? MFS_CHECKED : MFS_UNCHECKED)), MenuItemType(Node, Value) });
			NativeOf(Root).Images.push_back(PrepareMenuImage(MenuImageRequest(Root.Menu->Images, Node, Presentation), Dpi));
			bool Changed = true;
			for (const auto& Before : Roots)
				if (Before.Before)
					for (std::size_t I = 0; I < Before.Menu->Entries.size(); ++I)
						if (Before.Menu->Entries[I].Item.GetIdentity() == Node.GetIdentity())
						{
							const auto& Row = NativeOf(Root).Rows.back();
							const auto& Old = Before.Before->Rows[I];
							const auto Image = NativeOf(Root).Images.back(), OldImage = Before.Before->Images[I];
							Changed = Row.Caption != Old.Caption || Row.State != Old.State || Row.Type != Old.Type ||
								(Image ? Image->Bitmap : nullptr) != (OldImage ? OldImage->Bitmap : nullptr);
						}
			NativeOf(Root).ChangedRows.push_back(Changed);
			NativeOf(Root).InsertedRows.push_back(false);
			if (!Root.Menu->Source || !Root.Commands->Form || Root.Menu->Meaning != Root.Meaning)
				throw std::logic_error("Menu row preparation was superseded.");
		}
	}

	static bool SameMember(const TMenuNativeMember& A, const TMenuNativeMember& B) noexcept
	{
		return A.Item.GetIdentity() == B.Item.GetIdentity() && A.Kind == B.Kind && A.Id == B.Id && A.Submenu == B.Submenu &&
			A.SeparatorType == B.SeparatorType;
	}

	std::pair<std::size_t, std::size_t> Desired(HMENU Handle) const noexcept
	{
		for (std::size_t R = 0; R < Roots.size(); ++R)
			for (std::size_t B = 0; B < NativeOf(Roots[R]).Branches.size(); ++B)
				if (NativeOf(Roots[R]).Branches[B].Handle == Handle)
					return { R, B };
		return { SIZE_MAX, SIZE_MAX };
	}

	void PrepareEdits()
	{
		DCL_MENU_STRUCTURE_COUNT(EditPreparation);
		std::size_t Capacity = Reconciliation->NewMenus.size();
		for (const auto& Root : Roots)
			if (Root.Before)
				Capacity += Root.Before->Branches.size();
		Reconciliation->Detached.reserve(Capacity);
		for (std::size_t R = 0; R < Roots.size(); ++R)
			if (Roots[R].Before)
			{
				auto& Native = *Roots[R].Before;
				for (std::size_t B = 0; B < Native.Branches.size(); ++B)
				{
					auto& Old = Native.Branches[B];
					const auto [D, T] = Desired(Old.Handle);
					TBranchEdit Edit{ R, B, D, T, Old.Handle, UINT_MAX, Old.Members, {} };
					Edit.Remove.reserve(Old.Members.size());
					if (D == SIZE_MAX)
					{
						Edit.First = 0;
						for (std::size_t I = 0; I < Old.Members.size(); ++I)
							if (Old.Members[I].Submenu && Desired(Old.Members[I].Submenu).first != SIZE_MAX)
								Edit.Remove.push_back(I);
					}
					else
					{
						const auto& Next = NativeOf(Roots[D]).Branches[T].Members;
						Old.Members.reserve(std::max(Old.Members.size(), Next.size()));
						std::unordered_map<TComponentId, std::size_t> Positions;
						Positions.reserve(Next.size());
						for (std::size_t I = 0; I < Next.size(); ++I)
							Positions.emplace(Next[I].Item.GetIdentity(), I);
						std::vector<std::size_t> Ends, EndIndices, Predecessors(Old.Members.size(), SIZE_MAX);
						Ends.reserve(Old.Members.size());
						EndIndices.reserve(Old.Members.size());
						for (std::size_t I = 0; I < Old.Members.size(); ++I)
						{
							const auto At = Positions.find(Old.Members[I].Item.GetIdentity());
							if (At == Positions.end() || !SameMember(Old.Members[I], Next[At->second]) ||
								std::find(Reconciliation->ExplicitMoves.begin(), Reconciliation->ExplicitMoves.end(),
									Old.Members[I].Item.GetIdentity()) != Reconciliation->ExplicitMoves.end())
								continue;
							const auto P = static_cast<std::size_t>(std::lower_bound(Ends.begin(), Ends.end(), At->second) - Ends.begin());
							if (P)
								Predecessors[I] = EndIndices[P - 1];
							if (P == Ends.size())
							{
								Ends.push_back(At->second);
								EndIndices.push_back(I);
							}
							else
							{
								Ends[P] = At->second;
								EndIndices[P] = I;
							}
						}
						std::vector<bool> Keep(Old.Members.size());
						for (auto I = EndIndices.empty() ? SIZE_MAX : EndIndices.back(); I != SIZE_MAX; I = Predecessors[I])
							Keep[I] = true;
						for (std::size_t I = 0; I < Old.Members.size(); ++I)
							if (!Keep[I])
								Edit.Remove.push_back(I);
						std::size_t Common = 0;
						while (Common < Old.Members.size() && Common < Next.size() && SameMember(Old.Members[Common], Next[Common]))
							++Common;
						if (Common != Old.Members.size() || Common != Next.size())
							Edit.First = static_cast<UINT>(Common);
						if (R != D)
							Edit.First = 0;
					}
					Reconciliation->Edits.push_back(std::move(Edit));
				}
			}
		for (auto& Root : Roots)
			for (const auto& Branch : NativeOf(Root).Branches)
			{
				Storage(Branch.Handle)->ReserveChildren(Branch.Members.size());
				if (!Installed(Branch.Handle))
				{
					TMenuNativeBranch Empty{ Branch.Source, Branch.Handle, Branch.Parent, {} };
					Empty.Members.reserve(Branch.Members.size());
					NativeOf(Root).EmptyBranches.push_back(std::move(Empty));
				}
			}
	}

	bool Current() const noexcept override
	{
		if (!Published)
			return false;
		for (const auto& B : Bindings)
			if (!B.Commands->Form || B.Commands->Window != B.Window || B.Commands->StructurePending.lock().get() != this ||
				B.Commands->Revision != B.Revision + 1)
				return false;
		for (const auto& R : Roots)
			if (R.Menu->ContentPending.lock().get() != this || R.Menu->Meaning != R.Meaning + (R.Changed ? 1u : 0u) || R.Menu->Native != R.Before ||
				(R.Commands && !R.Menu->Source))
				return false;
		return true;
	}

	TMenuNativeBranch* Installed(HMENU Handle) const noexcept
	{
		if (Reconciliation)
			for (const auto& R : Roots)
				if (NativeOf(R).Native)
					for (auto& B : NativeOf(R).Native->Branches)
						if (B.Handle == Handle)
							return &B;
		return nullptr;
	}

	std::unique_ptr<TNativeMenuStorage> TakeStorage(HMENU Handle)
	{
		if (Reconciliation)
			for (auto& Entry : Reconciliation->Detached)
				if (Entry && Entry->Handle() == Handle)
					return std::move(Entry);
		if (Reconciliation)
			for (auto& Entry : Reconciliation->NewMenus)
				if (Entry->Storage && Entry->Handle == Handle)
					return std::move(Entry->Storage);
		for (auto& Prior : Previous)
			if (auto Result = Prior->TakeStorage(Handle))
				return Result;
		return nullptr;
	}

	void RemoveRow(TMenuNativeBranch& Branch, std::size_t Position)
	{
		const auto Member = Branch.Members[Position];
		if (!RemoveMenu(Branch.Handle, static_cast<UINT>(Position), MF_BYPOSITION))
			NativeError("Remove structural menu row");
		if (Member.Submenu)
			Reconciliation->Detached.push_back(Storage(Branch.Handle)->Detach(Member.Submenu));
		Branch.Members.erase(Branch.Members.begin() + Position);
	}

	void InsertRow(TRoot& Root, TMenuNativeBranch& Branch, std::size_t Position, const TMenuNativeMember& Member)
	{
		MENUITEMINFOW Info{};
		Info.cbSize = sizeof(Info);
		Info.fMask = MIIM_FTYPE | MIIM_STATE;
		if (Member.Kind == TMenuItemKind::Separator)
			Info.fType = Member.SeparatorType;
		else
		{
			const auto Entry = std::find_if(NativeOf(Root).Entries.begin(), NativeOf(Root).Entries.end(),
				[&](const auto& E)
				{
					return E.Item.GetIdentity() == Member.Item.GetIdentity();
				});
			const auto I = static_cast<std::size_t>(Entry - NativeOf(Root).Entries.begin());
			NativeOf(Root).InsertedRows[I] = true;
			Info.fType = NativeOf(Root).Rows[I].Type;
			Info.fMask |= MIIM_STRING | MIIM_BITMAP | MIIM_CHECKMARKS;
			Info.dwTypeData = NativeOf(Root).Rows[I].Caption.data();
			Info.fState = NativeOf(Root).Rows[I].State;
			Info.hbmpItem = NativeOf(Root).Images[I] ? NativeOf(Root).Images[I]->Bitmap : nullptr;
			Info.hbmpChecked = Info.hbmpItem;
			if (Member.Submenu)
			{
				Info.fMask |= MIIM_SUBMENU;
				Info.hSubMenu = Member.Submenu;
			}
			else
			{
				Info.fMask |= MIIM_ID;
				Info.wID = Member.Id;
			}
		}
		CommandCall(TCommandFault::MenuInsert);
		if (!InsertMenuItemW(Branch.Handle, static_cast<UINT>(Position), TRUE, &Info))
			NativeError("Insert structural menu row");
		if (Member.Submenu)
		{
			auto Node = TakeStorage(Member.Submenu);
			if (!Node)
				std::terminate();
			Node->SetAnnotationOwner(&NativeOf(Root).Native->Annotations.Slots);
			Storage(Branch.Handle)->Attach(std::move(Node));
		}
		Branch.Members.insert(Branch.Members.begin() + Position, Member);
	}

	void Retire() noexcept override
	{
		if (Finished)
			return;
		try
		{
			for (auto& Root : Roots)
				if (Root.Menu->ContentPending.lock().get() == this &&
					(Root.Menu->Native == Root.Before || (Reconciliation && Root.Menu->Native == NativeOf(Root).Native)))
				{
					Root.Menu->Failed = true;
					Root.Menu->Dirty = true;
					ReleaseMenu(Root.Menu);
					if (!Root.Menu->Native && Root.Menu->Source && Root.Menu->Form)
						Root.Menu->StructureRecovery = true;
				}
			for (auto& Root : Roots)
				if (Root.Menu->ContentPending.lock().get() == this)
					Root.Menu->ContentPending.reset();
			for (auto& B : Bindings)
				if (B.Commands->StructurePending.lock().get() == this)
					B.Commands->StructurePending.reset();
		}
		catch (...)
		{
			FatalNativeCleanup();
		}
		Finished = true;
	}

	void RetireShared() noexcept override
	{
		if (SharedRetired)
			return;
		SharedRetired = true;
		Retire();
		try
		{
			for (const auto& B : Bindings)
				RetireCommandState(B.Commands, B.Commands->Session.lock(), TProjectionContext::Reporting);
		}
		catch (...)
		{
			FatalNativeCleanup();
		}
	}

	bool Run() override
	{
		const auto Result = RunPrepared();
		if (Result && !Finished)
			for (const auto& B : Bindings)
				if (B.Commands->Form && B.Commands->StructurePending.lock().get() == this && B.Commands->Revision != B.Revision + 1)
					return CompleteMenuRefresh(B.Commands);
		return Result;
	}

	bool RunPrepared()
	{
		if (Finished || !Current())
			return true;
		TNativeCommandDrain::TNativeLoop NativeBoundary(NativeCommandDrain);

		struct TFrames
		{
			TMenuStructure& Work;

			~TFrames()
			{
				if (Work.Reconciliation)
					for (auto& Root : Work.Reconciliation->Roots)
						if (Root.Frame)
							Root.Frame->reset();
			}
		} Frames{ *this };

		try
		{
			TCallbackFailureScope Callbacks(TProjectionContext::Reporting);
			if (Reconciliation)
			{
				for (const auto& Edit : Reconciliation->Edits)
				{
					const auto& Root = Roots[Edit.Owner];
					if (Root.Main && Edit.First != UINT_MAX && Edit.Handle == Root.Before->Handle())
					{
						if (auto* Frame = TEmbeddedFrame::Get(Root.Commands->Window))
							Frame->ReleaseMenu();
						if (!Current())
							return true;
					}
				}
				for (auto& Root : Roots)
					if (NativeOf(Root).Frame)
						NativeOf(Root).Frame->emplace(*Root.Commands->Form.Get());
				for (const auto& Edit : Reconciliation->Edits)
					if (Edit.First != UINT_MAX)
					{
						auto& Ledger = Roots[Edit.Owner].Before->Annotations;
						if (!Ledger.ClearPositions(Edit.Handle, Edit.First + 1, MAXDWORD,
								[&]
								{
									return Current();
								}))
						{
							if (!Current())
								return true;
							throw std::logic_error("Menu structural completion entered an active annotation publication.");
						}
					}
				for (const auto& Edit : Reconciliation->Edits)
					for (const auto Position : Edit.Remove)
					{
						const auto Handle = Edit.Before[Position].Submenu;
						const auto Commands = Roots[Edit.Owner].Commands;
						if (Handle && Commands->Tracking && Commands->ActiveMenu && Storage(Handle)->Find(Commands->ActiveMenu))
						{
							const auto [TargetRoot, TargetBranch] = Desired(Handle);
							if (TargetRoot == SIZE_MAX || NativeOf(Roots[TargetRoot]).Branches[TargetBranch].Parent != Edit.Handle)
							{
								EndTracking(Commands);
								if (!Current())
									return true;
							}
						}
					}
				// Add prepared empty branch mirrors before an outbound row operation.
				// Nested preparation can then find every prospective submenu owner.
				for (auto& Root : Roots)
					if (NativeOf(Root).Native)
						for (auto& Branch : NativeOf(Root).EmptyBranches)
							if (!Installed(Branch.Handle))
								NativeOf(Root).Native->Branches.push_back(std::move(Branch));
				for (auto E = Reconciliation->Edits.rbegin(); E != Reconciliation->Edits.rend(); ++E)
				{
					auto* Branch = Installed(E->Handle);
					if (!Branch)
						throw std::logic_error("Installed structural menu branch vanished.");
					const bool Exact = Branch->Members.size() == E->Before.size() &&
						std::equal(Branch->Members.begin(), Branch->Members.end(), E->Before.begin(), SameMember);
					if (Exact)
					{
						for (auto I = E->Remove.rbegin(); I != E->Remove.rend(); ++I)
						{
							RemoveRow(*Branch, *I);
							if (!Current())
								return true;
						}
					}
					else
					{
						// The prior completion changed this parent during a native callback.
						// Rebuild only this parent's contents from the newest prepared rows.
						for (std::size_t I = Branch->Members.size(); I > 0; --I)
						{
							RemoveRow(*Branch, I - 1);
							if (!Current())
								return true;
						}
					}
				}
				for (auto& Root : Roots)
					if (NativeOf(Root).Native)
						for (auto B = NativeOf(Root).Branches.rbegin(); B != NativeOf(Root).Branches.rend(); ++B)
						{
							auto* Branch = Installed(B->Handle);
							if (!Branch)
								throw std::logic_error("Prepared structural menu branch vanished.");
							for (std::size_t I = 0; I < B->Members.size(); ++I)
							{
								if (I < Branch->Members.size() && SameMember(Branch->Members[I], B->Members[I]))
									continue;
								InsertRow(Root, *Branch, I, B->Members[I]);
								if (!Current())
									return true;
							}
						}
				for (auto& Root : Roots)
					if (NativeOf(Root).Native)
						for (std::size_t I = 0; I < NativeOf(Root).Entries.size(); ++I)
							if (NativeOf(Root).ChangedRows[I] && !NativeOf(Root).InsertedRows[I])
							{
								const auto& Entry = NativeOf(Root).Entries[I];
								auto& Row = NativeOf(Root).Rows[I];
								MENUITEMINFOW Info{};
								Info.cbSize = sizeof(Info);
								Info.fMask = MIIM_FTYPE | MIIM_STRING | MIIM_STATE | MIIM_BITMAP | MIIM_CHECKMARKS;
								Info.fType = Row.Type;
								Info.dwTypeData = Row.Caption.data();
								Info.fState = Row.State;
								Info.hbmpItem = NativeOf(Root).Images[I] ? NativeOf(Root).Images[I]->Bitmap : nullptr;
								Info.hbmpChecked = Info.hbmpItem;
								CommandCall(TCommandFault::MenuPresent);
								if (!SetMenuItemInfoW(Entry.Parent, Entry.Position, TRUE, &Info))
									NativeError("Set structural menu presentation");
								if (Root.Main && Entry.Parent == NativeOf(Root).Native->Handle())
									if (auto* Frame = TEmbeddedFrame::Get(Root.Commands->Window))
										Frame->UpdateMenuItem(Entry.Parent, Entry.Position, Info);
								DCL_MENU_PRESENT_COUNT(Writes);
								if (!Current())
									return true;
							}
				for (auto& Root : Roots)
					if (NativeOf(Root).Native)
					{
						for (const auto& Branch : NativeOf(Root).Branches)
							ApplyMenuDefault(Branch);
						auto& Ledger = NativeOf(Root).Native->Annotations;
						for (auto& Slot : NativeOf(Root).Slots)
							for (auto& Old : Ledger.Slots)
								if (Slot.Menu == Old.Menu && Slot.Child == Old.Child && Slot.Item.GetIdentity() == Old.Item.GetIdentity())
								{
									Slot.Applied = std::move(Old.Applied);
									Slot.Registered = std::exchange(Old.Registered, false);
									Slot.Server = std::exchange(Old.Server, nullptr);
#ifdef DCL_RUNTIME_INSTRUMENTED
									Slot.SetCalls = Old.SetCalls;
									Slot.ClearCalls = Old.ClearCalls;
									Slot.SetResult = Old.SetResult;
									Slot.ClearResult = Old.ClearResult;
#endif
									break;
								}
						Ledger.Clear();
						Ledger.Slots.swap(NativeOf(Root).Slots);
						NativeOf(Root).Native->Branches.swap(NativeOf(Root).Branches);
						NativeOf(Root).Native->Rows.swap(NativeOf(Root).Rows);
						NativeOf(Root).Native->Images.swap(NativeOf(Root).Images);
						Root.Menu->Entries.swap(NativeOf(Root).Entries);
						NativeOf(Root).Native->Dpi = NativeOf(Root).Dpi;
					}
			}
			for (auto& B : Bindings)
				B.Commands->Issued.swap(B.Issued);
			if (Reconciliation)
			{
				for (auto& Root : Roots)
					if (NativeOf(Root).Native)
					{
						if (!Annotate(NativeOf(Root).Native, Root.Commands,
								[&]
								{
									return Current();
								}))
							return true;
						if (!Root.Before)
						{
							Root.Menu->Native = NativeOf(Root).Native;
							Root.Before = NativeOf(Root).Native;
							if (Root.Main && Root.Commands->Form.Get()->NeedsMainMenuAttachment(Root.Commands->Window, Root.Before->Handle()))
							{
								CommandCall(TCommandFault::MenuAttach);
								Root.Commands->Form.Get()->InstallMainMenu(Root.Commands->Window, Root.Before->Handle());
								if (!Current())
									return true;
							}
						}
						Root.Menu->Dirty = false;
						Root.Menu->StateDirty = false;
						Root.Menu->Failed = false;
						Root.Menu->Unavailable = false;
						Root.Menu->StructureRecovery = false;
					}
				for (auto& Root : Roots)
					if (Root.Main && NativeOf(Root).Native)
						Root.Commands->Form.Get()->RefreshMainMenu();
				Reconciliation->Detached.clear();
				for (auto& Root : Roots)
					if (NativeOf(Root).Native && Root.Main)
					{
						CommandCall(TCommandFault::MenuDraw);
						if (!::Dcl::Detail::CallbackNative(
								[&]
								{
									return DrawMenuBar(Root.Commands->Window);
								}))
							NativeError("Draw structural menu");
						NativeOf(Root).Frame->value().Complete();
						NativeOf(Root).Frame->reset();
						if (!Current())
							return true;
						NativeOf(Root).Native->Basis = TMenuFrameBasis::Read(Root.Commands->Window);
					}
			}
			for (auto& Root : Roots)
				if (Root.Menu->ContentPending.lock().get() == this)
					Root.Menu->ContentPending.reset();
			for (auto& B : Bindings)
				if (B.Commands->StructurePending.lock().get() == this)
					B.Commands->StructurePending.reset();
			Finished = true;
			return true;
		}
		catch (...)
		{
			const auto Error = std::current_exception();
			if (!Bindings.empty())
				ReportCommandProjectionFailure(
					Bindings.front().Commands->Session.lock(), Error, TProjectionContext::Reporting, TDeferredFailureSource::Menus);
			Retire();
			return false;
		}
	}
};

struct TMenuOwnershipPlan final : TMenuItem::TPreparedOwnershipChange
{
	std::shared_ptr<TMenuStructure> Work = std::make_shared<TMenuStructure>();

	explicit TMenuOwnershipPlan(const TMenuItem::TOwnershipChange& Change, const TMenuOverride* Value = nullptr,
		const std::shared_ptr<TFormCommands>& Refresh = {}, bool Recovery = false, std::span<const TMenuOverride> Departures = {})
	{
		const TMenuOwnershipView View{ Change.Source, Change.Destination, Change.Components, Change.Position, Value, Departures };
		const auto Source = Change.Source ? MenuState(*Change.Source) : nullptr;
		const auto Destination = Change.Destination ? MenuState(*Change.Destination) : nullptr;
		Work->AddMenu(Source, true);
		Work->AddMenu(Destination, true);
		if (Value)
			Work->AddMenu(MenuState(*Value->Item), true);
		for (const auto& Entry : Departures)
			Work->AddMenu(MenuState(*Entry.Item), true);
		if (Refresh)
			if (const auto Base = Refresh->StructurePending.lock())
				for (const auto& Menu : std::static_pointer_cast<TMenuStructure>(Base)->Affected)
					Work->AddMenu(Menu, false);
		if (Recovery)
		{
			const auto Add = [&](const std::shared_ptr<TMenuState>& Menu)
			{
				if (Menu && Menu->StructureRecovery && Menu->Form.Get() == Refresh->Form.Get())
					Work->AddMenu(Menu, false);
			};
			Add(Refresh->Main);
			for (const auto& Weak : Refresh->Popups)
				Add(Weak.lock());
		}
		const auto RetireInput = [&](auto&& Self, TMenuItem& Node) -> void
		{
			if (std::none_of(Work->InputChanges.begin(), Work->InputChanges.end(),
					[&](const auto& C)
					{
						return C.Item.Get() == &Node;
					}))
				Work->InputChanges.emplace_back(Node);
			for (std::size_t I = 0; I < Node.GetItemCount(); ++I)
				Self(Self, Node.GetItem(I));
		};
		if (Value &&
			(Value->ClearRetirement || Value->Kind != Value->Item->Kind_ || Value->Visible != Value->Item->Visible_ ||
				(!Value->Item->Action_.GetIdentity() && Value->Enabled != Value->Item->Enabled_)))
			RetireInput(RetireInput, *Value->Item);
		for (const auto& Entry : Departures)
			if (Entry.Retirement || Entry.ClearRetirement)
				RetireInput(RetireInput, *Entry.Item);
		for (std::size_t I = 0; I < Work->Roots.size(); ++I)
		{
			const auto Commands = Work->Roots[I].Commands;
			if (!Commands)
				continue;
			if (const auto Base = Commands->StructurePending.lock())
			{
				const auto Prior = std::static_pointer_cast<TMenuStructure>(Base);
				if (std::find(Work->Previous.begin(), Work->Previous.end(), Prior) == Work->Previous.end())
				{
					Work->Previous.push_back(Prior);
					for (const auto& Menu : Prior->Affected)
						Work->AddMenu(Menu, false);
				}
			}
		}
		for (auto& Root : Work->Roots)
		{
			if (Root.Changed && Root.Meaning == UINT64_MAX)
				throw std::overflow_error("Menu content generation exhausted.");
			if (Root.Commands)
				Work->Binding(Root.Commands);
		}
		const auto SourceCommands = Source && Source->Form ? State(*Source->Form.Get()) : nullptr;
		const auto DestinationCommands = Destination && Destination->Form ? State(*Destination->Form.Get()) : nullptr;
		if (SourceCommands && SourceCommands != DestinationCommands)
		{
			auto& Ids = *Work->Binding(SourceCommands).Ids;
			const auto Retire = [&](auto&& Self, TComponent& Node) -> void
			{
				Ids.RetireItem(Node.GetIdentity());
				for (std::size_t I = 0; I < Node.GetComponentCount(); ++I)
					Self(Self, Node.GetComponent(I));
			};
			for (const auto& Ref : Change.Components)
				Retire(Retire, *Ref.Get());
		}
		if (Value && Value->Item->Kind_ == TMenuItemKind::Command && Value->Kind != TMenuItemKind::Command)
			if (const auto Menu = MenuState(*Value->Item); Menu && Menu->Form)
				if (const auto Commands = State(*Menu->Form.Get()))
					Work->Binding(Commands).Ids->RetireItem(Value->Item->GetIdentity());
		Work->PrepareNativePayload();
		if (Work->Reconciliation && Change.Source && Change.Destination)
			for (const auto& Ref : Change.Components)
				Work->Reconciliation->ExplicitMoves.push_back(Ref.GetIdentity());
		for (std::size_t I = 0; I < Work->Roots.size(); ++I)
		{
			auto& Root = Work->Roots[I];
			if (!Root.Commands || !Root.Menu->Source || !Root.Commands->Window)
				continue;
			const auto HiddenClaims = [&](auto&& Self, TComponent& Owner, bool Hidden) -> void
			{
				for (const auto& Ref : View.Children(Owner))
				{
					auto& Node = *Ref.Get();
					const auto* Override = View.Find(Node);
					const auto Kind = Override ? Override->Kind : Node.Kind_;
					const bool Invisible = Hidden || !(Override ? Override->Visible : Node.Visible_);
					if (Invisible && Kind == TMenuItemKind::Command)
						Work->Binding(Root.Commands).Ids->RelocateExisting(Node, *Root.Menu->Source.Get(), Root.Menu);
					if (Kind == TMenuItemKind::Submenu)
						Self(Self, Node, Invisible);
				}
			};
			HiddenClaims(HiddenClaims, *Root.Menu->Source.Get(), false);
			if (!Work->Reconciliation)
				continue;
			if (!Work->NativeOf(Root).Native)
			{
				if (!Root.Main && !Root.Menu->StructureRecovery)
					continue;
				Work->NativeOf(Root).Native = std::make_shared<TNativeMenu>();
				Work->NativeOf(Root).Native->Root = std::make_unique<TNativeMenuStorage>(Root.Main, &Work->NativeOf(Root).Native->Annotations.Slots);
			}
			const auto Dpi = Root.Commands->Form.Get()->GetWindowDpi().value();
			Work->NativeOf(Root).Dpi = Dpi;
			if (Root.Main)
				Work->NativeOf(Root).Frame = std::make_unique<std::optional<TFormAccess::TClientFrameUpdate>>();
			Work->PrepareBranch(
				I, *Root.Menu->Source.Get(), Work->NativeOf(Root).Native->Handle(), nullptr, View, *Work->Binding(Root.Commands).Ids, Dpi);
			Work->NativeOf(Root).Native->Branches.reserve(Work->NativeOf(Root).Native->Branches.size() + Work->NativeOf(Root).Branches.size());
		}
		if (Work->Reconciliation)
			Work->PrepareEdits();
		for (auto& Binding : Work->Bindings)
		{
			Binding.Issued = Binding.Commands->Issued;
			std::erase_if(Binding.Issued,
				[&](const auto& Entry)
				{
					const auto Menu = Entry.Menu.lock();
					return !Menu || std::find(Work->Affected.begin(), Work->Affected.end(), Menu) != Work->Affected.end();
				});
			if (Work->Reconciliation)
				for (const auto& Root : Work->Roots)
					if (Root.Commands == Binding.Commands)
						for (const auto& Entry : Work->NativeOf(Root).Entries)
							if (Entry.Id)
							{
								const auto Action = Entry.Action.Get();
								Binding.Issued.push_back({ Entry, Root.Menu, Action ? Action->GetActionList() : TComponentRef<TActionList>{},
									Action ? Action->GetActionId() : TActionId{ 0 } });
							}
		}
		if (!IsCurrent())
			throw std::logic_error("Menu ownership preparation was superseded.");
	}

	bool IsCurrent() const override
	{
		for (const auto& Change : Work->InputChanges)
			if (!Change.Current())
				return false;
		for (const auto& Root : Work->Roots)
			if (Root.Menu->Meaning != Root.Meaning || Root.Menu->Native != Root.Before)
				return false;
		for (const auto& Binding : Work->Bindings)
			if (Binding.Commands->Revision != Binding.Revision || Binding.Commands->Window != Binding.Window || !Binding.Ids->Current())
				return false;
		return true;
	}

	void Publish() noexcept override
	{
		for (const auto& Change : Work->InputChanges)
			Change.Publish();
		for (auto& Binding : Work->Bindings)
		{
			Binding.Ids->Publish();
			++Binding.Commands->Revision;
			Binding.Commands->StructurePending = Work;
		}
		for (auto& Root : Work->Roots)
		{
			if (Root.Changed)
				++Root.Menu->Meaning;
			Root.Menu->ContentPending = Work;
			Root.Menu->StateDirty = true;
			Root.Menu->Failed = false;
		}
		Work->Published = true;
	}

	void Complete() override
	{
		if (Work->Bindings.empty())
		{
			for (auto& Root : Work->Roots)
				if (Root.Menu->ContentPending.lock() == Work)
					Root.Menu->ContentPending.reset();
			Work->Finished = true;
			return;
		}
		TPreparedCommandInvalidation Plan;
		Plan.State = Work->Bindings.front().Commands;
		Plan.Structure = Work;
		TCommandAccess::Complete(Plan);
	}
};

static std::unique_ptr<TMenuItem::TPreparedOwnershipChange> PrepareMenuOwnership(const TMenuItem::TOwnershipChange& Change)
{
	return std::make_unique<TMenuOwnershipPlan>(Change);
}
