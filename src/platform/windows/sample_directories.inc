TDirectoryOutline::TDirectoryOutline(TConstructionKey Key)
	: TOutline(Key)
	, Directory_(fs::current_path())
	, OnChange_(*this)
{
}

void TDirectoryOutline::NativeHandleCreated()
{
	TOutline::NativeHandleCreated();
	Refresh();
}

TStringList TDirectoryOutline::GetLines() const
{
	std::vector<std::wstring> TextRows;
	TextRows.reserve(GetItemCount());
	for (int I = 0; I < GetItemCount(); ++I)
	{
		const auto& Node = GetNode(I);
		TextRows.push_back(std::wstring(Node.Level - 1, L'	') + Node.Text);
	}
	return TStringList(FileControlViews(TextRows));
}

void TDirectoryOutline::SetLines(const TStringList&)
{
	throw std::logic_error("Directory outline lines are supplied by the filesystem.");
}

std::filesystem::path TDirectoryOutline::GetDirectory() const
{
	GetContext().CheckThread();
	return Directory_;
}

wchar_t TDirectoryOutline::GetDrive() const
{
	return FileControlDrive(GetDirectory());
}

void TDirectoryOutline::SetDrive(wchar_t Letter)
{
	SetDirectory(DriveRoot(Letter));
}

void TDirectoryOutline::SetDirectory(const fs::path& P)
{
	CheckMutable();
	const auto Next = ResolveFileControlDirectory(Directory_, P);
	if (Next == Directory_)
		return;
	const auto Old = Directory_;
	Directory_ = Next;
	try
	{
		Refresh();
	}
	catch (...)
	{
		Directory_ = Old;
		throw;
	}
	if (IsApplicationReady())
		OnChange_.Invoke();
}

void TDirectoryOutline::Refresh()
{
	if (HandleAllocated() && GetMode() == TCreationMode::Runtime)
		Build();
}

void TDirectoryOutline::Build()
{
	std::map<fs::path, std::set<fs::path>> Children;
	const auto Root = Directory_.root_path();
	std::set<fs::path> Open;
	for (auto P = Directory_; P != Root; P = P.parent_path())
	{
		const auto ParentPath = P.parent_path();
		Children[ParentPath].insert(P);
		Open.insert(ParentPath);
	}
	auto Scanned = Expanded_;
	Scanned.insert(Directory_);
	for (const auto& P : Scanned)
	{
		if (P.root_path() != Root)
			continue;
		auto Listing = Listings_.find(P);
		if (Listing == Listings_.end())
		{
			std::vector<fs::path> Subdirs;
			for (const auto& Entry : fs::directory_iterator(P))
				if (Entry.is_directory())
					Subdirs.push_back(Entry.path());
			Listing = Listings_.emplace(P, std::move(Subdirs)).first;
		}
		auto& Entries = Children[P];
		Entries.insert(Listing->second.begin(), Listing->second.end());
		Open.insert(P);
	}
	std::vector<TOutlineNode> Nodes;
	std::vector<fs::path> Paths;
	int Selected = 0;
	const auto Visit = [&](auto&& VisitChild, const fs::path& P, int Parent, int Level) -> void
	{
		const int I = Detail::CheckedIntegerCast<int>(Paths.size());
		Paths.push_back(P);
		if (P == Directory_)
			Selected = I;
		auto Label = (P == Root ? Root : P.filename()).wstring();
		if (TextCase_ == TDirectoryTextCase::Lower)
			CharLowerBuffW(Label.data(), static_cast<DWORD>(Label.size()));
		else if (TextCase_ == TDirectoryTextCase::Upper)
			CharUpperBuffW(Label.data(), static_cast<DWORD>(Label.size()));
		const auto It = Children.find(P);
		Nodes.push_back({ std::move(Label), Level, Parent, It != Children.end() && !It->second.empty() && Open.contains(P) });
		if (It != Children.end())
			for (const auto& Child : It->second)
				VisitChild(VisitChild, Child, I, Level + 1);
	};
	Visit(Visit, Root, -1, 1);
	Paths_.swap(Paths);
	Building_ = true;
	try
	{
		ReplaceNodes(std::move(Nodes), Selected);
	}
	catch (...)
	{
		Building_ = false;
		throw;
	}
	Building_ = false;
}

bool TDirectoryOutline::Branch(int I) const
{
	return TOutline::Branch(I) || (static_cast<std::size_t>(I) < Paths_.size() && !Listings_.contains(Paths_[I]));
}

void TDirectoryOutline::SetExpanded(int I, bool Open)
{
	CheckMutable();
	const auto P = Paths_.at(I);
	if (Open && !GetNode(I).Expanded && (!Listings_.contains(P) || !TOutline::Branch(I)))
	{
		Expanded_.insert(P);
		try
		{
			Build();
		}
		catch (...)
		{
			Expanded_.erase(P);
			throw;
		}
		const auto At = std::ranges::find(Paths_, P);
		if (At != Paths_.end() && GetNode(static_cast<int>(At - Paths_.begin())).Expanded && IsApplicationReady())
			GetOnExpand().Invoke(static_cast<int>(At - Paths_.begin()));
	}
	else
	{
		if (Open)
			Expanded_.insert(P);
		else
			Expanded_.erase(P);
		TOutline::SetExpanded(I, Open);
	}
}

bool TDirectoryOutline::SelectCell(TGridCoord P, bool Extend)
{
	const TComponentRef<TDirectoryOutline> Self(*this);
	if (!TDrawGrid::SelectCell(P, Extend))
		return false;
	if (Self && !Building_ && GetSelectedIndex() >= 0)
		SetDirectory(Paths_.at(GetSelectedIndex()));
	return true;
}
