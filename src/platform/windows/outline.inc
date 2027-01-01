namespace
{
	std::vector<TOutlineNode> ParseOutline(const TStringList& Lines)
	{
		std::vector<TOutlineNode> Nodes;
		std::vector<int> Parents;
		for (const auto& Line : Lines.GetValues())
		{
			const auto Indent = Line.find_first_not_of(L" \t");
			if (Indent == std::wstring::npos || Indent > Parents.size() || Line.find_first_of(L"\r\n") != Line.npos)
				throw std::invalid_argument("Outline lines require a name and a preceding parent at each level.");
			Parents.resize(Indent);
			const int Index = Detail::CheckedIntegerCast<int>(Nodes.size());
			Nodes.push_back({ Line.substr(Indent), static_cast<int>(Indent + 1), Parents.empty() ? -1 : Parents.back(), false });
			Parents.push_back(Index);
		}
		return Nodes;
	}
} // namespace

const std::array<TImageCollection TOutline::*, 5> TOutline::Pictures_{ &TOutline::PicturePlus_, &TOutline::PictureMinus_, &TOutline::PictureOpen_,
	&TOutline::PictureClosed_, &TOutline::PictureLeaf_ };

TOutline::TOutline(TConstructionKey Key)
	: TDrawGrid(Key)
	, OnExpand_(*this)
	, OnCollapse_(*this)
	, OnDrawItem_(*this)
{
	SetFixedRows(0);
	SetFixedCols(0);
	SetColCount(1);
	SetRowCount(1);
	SetOptions(static_cast<unsigned>(TGridOption::RowSelect));
	SetGeometry(TChildGeometry{ { 0, 0 }, 121, 97 });
}

TStringList TOutline::GetLines() const
{
	GetContext().CheckThread();
	return Lines_;
}

void TOutline::ReplaceNodes(std::vector<TOutlineNode> Nodes, int Selected)
{
	CheckMutable();
	Nodes_.swap(Nodes);
	Rebuild(Selected);
}

void TOutline::SetLines(const TStringList& Value)
{
	CheckMutable();
	if (Value == Lines_)
		return;
	auto Prepared = ParseOutline(Value);
	Lines_ = AppliedLines_ = Value;
	ReplaceNodes(std::move(Prepared), 0);
}

int TOutline::GetItemCount() const
{
	GetContext().CheckThread();
	return static_cast<int>(Nodes_.size());
}

const TOutlineNode& TOutline::GetNode(int Index) const
{
	GetContext().CheckThread();
	return Nodes_.at(Index);
}

int TOutline::GetSelectedIndex() const
{
	return VisibleNodes_.empty() ? -1 : VisibleNodes_.at(GetRow());
}

void TOutline::SetSelectedIndex(int Index)
{
	CheckMutable();
	for (int P = GetNode(Index).Parent; P >= 0; P = Nodes_[P].Parent)
		Nodes_[P].Expanded = true;
	Rebuild(Index);
}

std::wstring TOutline::GetFullPath(int Index) const
{
	auto Path = GetNode(Index).Text;
	for (int P = Nodes_[Index].Parent; P >= 0; P = Nodes_[P].Parent)
		Path = Nodes_[P].Text + Separator_ + Path;
	return Path;
}

bool TOutline::Branch(int Index) const
{
	return Index + 1 < GetItemCount() && Nodes_[Index + 1].Parent == Index;
}

void TOutline::Rebuild(int Selected)
{
	std::vector<int> Rows;
	int HiddenBelow = INT_MAX;
	for (int I = 0; I < GetItemCount(); ++I)
	{
		const auto& Node = Nodes_[I];
		if (Node.Level > HiddenBelow)
			continue;
		Rows.push_back(I);
		HiddenBelow = Node.Expanded ? INT_MAX : Node.Level;
	}
	VisibleNodes_.swap(Rows);
	SetRowCount(std::max(1, static_cast<int>(VisibleNodes_.size())));
	if (!VisibleNodes_.empty())
	{
		Selected = std::clamp(Selected, 0, GetItemCount() - 1);
		while (!std::ranges::binary_search(VisibleNodes_, Selected))
			Selected = Nodes_[Selected].Parent;
		SetRow(static_cast<int>(std::lower_bound(VisibleNodes_.begin(), VisibleNodes_.end(), Selected) - VisibleNodes_.begin()));
	}
	if (HandleAllocated())
		Invalidate();
}

void TOutline::SetExpanded(int Index, bool Value)
{
	CheckMutable();
	auto& Node = Nodes_.at(Index);
	if (!Branch(Index) || Node.Expanded == Value)
		return;
	const int Selected = GetSelectedIndex();
	Node.Expanded = Value;
	Rebuild(Selected);
	if (IsApplicationReady())
		(Value ? OnExpand_ : OnCollapse_).Invoke(Index);
}

void TOutline::ExpandAll(bool Value)
{
	CheckMutable();
	const TComponentRef<TOutline> Self(*this);
	const auto Source = Lines_;
	std::vector<int> Changes;
	for (int I = 0; I < GetItemCount(); ++I)
	{
		if (TOutline::Branch(I) && Nodes_[I].Expanded != Value)
		{
			Nodes_[I].Expanded = Value;
			Changes.push_back(I);
		}
	}
	Rebuild(GetSelectedIndex());
	for (int I : Changes)
	{
		if (!Self || Source != Lines_ || !IsApplicationReady())
			break;
		if (Nodes_[I].Expanded == Value)
			(Value ? OnExpand_ : OnCollapse_).Invoke(I);
	}
}

void TOutline::FullExpand()
{
	ExpandAll(true);
}

void TOutline::FullCollapse()
{
	ExpandAll(false);
}

TOutlineStyle TOutline::GetOutlineStyle() const
{
	GetContext().CheckThread();
	return Style_;
}

void TOutline::SetOutlineStyle(TOutlineStyle Value)
{
	CheckMutable();
	Detail::ModernInteger<0, 5>(static_cast<std::int64_t>(Value));
	Style_ = Value;
	Refresh();
}

std::wstring TOutline::GetItemSeparator() const
{
	GetContext().CheckThread();
	return Separator_;
}

void TOutline::SetItemSeparator(const std::wstring& Value)
{
	CheckMutable();
	Separator_ = Value;
}

TImageCollection TOutline::GetPicture(TOutlineGlyph Glyph) const
{
	GetContext().CheckThread();
	return this->*Pictures_.at(static_cast<int>(Glyph));
}

void TOutline::SetPicture(TOutlineGlyph Glyph, const TImageCollection& Value)
{
	CheckMutable();
	if (Value.GetCount() > 1)
		throw std::invalid_argument("An outline glyph contains one image.");
	this->*Pictures_.at(static_cast<int>(Glyph)) = Value;
	Refresh();
}

void TOutline::Refresh()
{
	if (AppliedLines_ != Lines_)
	{
		auto Prepared = ParseOutline(Lines_);
		AppliedLines_ = Lines_;
		ReplaceNodes(std::move(Prepared), 0);
	}
	else if (HandleAllocated())
		Invalidate();
}

std::wstring TOutline::CellText(TGridCoord Cell) const
{
	return std::in_range<std::size_t>(Cell.Row) && static_cast<std::size_t>(Cell.Row) < VisibleNodes_.size() ? Nodes_[VisibleNodes_[Cell.Row]].Text
																											 : std::wstring{};
}

void TOutline::Resize(TPixelSize Size)
{
	TDrawGrid::Resize(Size);
	const auto Width = std::max(1, PixelsToLogical(Size, *GetWindowDpi()).Width);
	if (GetDefaultColWidth() != Width)
		SetDefaultColWidth(Width);
}

void TOutline::DrawCellContent(TGridDrawArgs& A)
{
	if (A.Cell.Row >= static_cast<int>(VisibleNodes_.size()))
		return;
	const int Index = VisibleNodes_[A.Cell.Row];
	const auto& Node = Nodes_[Index];
	auto Box = A.Bounds;
	const auto Dpi = *GetWindowDpi();
	const int Step = MulDiv(16, Dpi.GetValue(), 96);
	Box.left += (Node.Level - 1) * Step;
	const bool Tree = Style_ == TOutlineStyle::TreeText || Style_ == TOutlineStyle::TreePictureText;
	const bool Buttons = Tree || Style_ == TOutlineStyle::PlusMinusText || Style_ == TOutlineStyle::PlusMinusPictureText;
	const bool Images =
		Style_ == TOutlineStyle::PictureText || Style_ == TOutlineStyle::PlusMinusPictureText || Style_ == TOutlineStyle::TreePictureText;
	const int Y = (Box.top + Box.bottom - Step) / 2;
	const auto DrawGlyph = [&](TOutlineGlyph Glyph)
	{
		const int I = static_cast<int>(Glyph);
		const auto Picture = GetPicture(Glyph);
		if (Picture.GetCount())
		{
			if (!Views_[I] || Views_[I]->GetDpi() != Dpi || Picture != ViewPictures_[I])
			{
				Views_[I] = Detail::TImageAccess::PictureView(
					Picture.GetAsset(0), Dpi, { Step, Step }, true, std::make_shared<Detail::TImageProjectionBudget>());
				ViewPictures_[I] = Picture;
			}
			ImageList_Draw(Views_[I]->GetHandle(), 0, A.Dc, Box.left, Y, ILD_TRANSPARENT);
		}
		else if (Glyph == TOutlineGlyph::Plus || Glyph == TOutlineGlyph::Minus)
		{
			RECT R{ Box.left, Y, Box.left + Step, Y + Step };
			if (auto Theme = ::Dcl::Detail::OpenColorTheme(GetHandle(), L"TREEVIEW"))
			{
				DrawThemeBackground(Theme, A.Dc, TVP_GLYPH, Glyph == TOutlineGlyph::Plus ? GLPS_CLOSED : GLPS_OPENED, &R, nullptr);
				CloseThemeData(Theme);
			}
			else
				DrawTextW(A.Dc, Glyph == TOutlineGlyph::Plus ? L"+" : L"−", 1, &R, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		}
		else
		{
			SHSTOCKICONINFO Stock{ sizeof(Stock) };
			const auto Kind = Glyph == TOutlineGlyph::Leaf ? SIID_DOCNOASSOC : Glyph == TOutlineGlyph::Open ? SIID_FOLDEROPEN : SIID_FOLDER;
			if (SUCCEEDED(SHGetStockIconInfo(Kind, SHGSI_ICON | SHGSI_SMALLICON, &Stock)))
			{
				DrawIconEx(A.Dc, Box.left, Y, Stock.hIcon, Step, Step, 0, nullptr, DI_NORMAL);
				DestroyIcon(Stock.hIcon);
			}
		}
	};
	if (Tree && Node.Parent >= 0)
	{
		const int Mid = (Box.top + Box.bottom) / 2;
		const int X = Box.left - Step / 2;
		MoveToEx(A.Dc, X, Box.top, nullptr);
		LineTo(A.Dc, X, Mid);
		LineTo(A.Dc, Box.left, Mid);
	}
	if (Buttons)
	{
		if (Branch(Index))
			DrawGlyph(Node.Expanded ? TOutlineGlyph::Minus : TOutlineGlyph::Plus);
		Box.left += Step;
	}
	if (Images)
	{
		DrawGlyph(Branch(Index) ? (Node.Expanded ? TOutlineGlyph::Open : TOutlineGlyph::Closed) : TOutlineGlyph::Leaf);
		Box.left += Step;
	}
	Box.left += 2;
	if (IsApplicationReady() && OnDrawItem_.GetBindingKind() != TEventBindingKind::Empty)
	{
		const int Saved = SaveDC(A.Dc);
		IntersectClipRect(A.Dc, Box.left, Box.top, Box.right, Box.bottom);
		try
		{
			OnDrawItem_.Invoke({ Index, A.Dc, Box, A.Selected });
		}
		catch (...)
		{
			RestoreDC(A.Dc, Saved);
			throw;
		}
		RestoreDC(A.Dc, Saved);
	}
	else
		DrawTextW(A.Dc, Node.Text.c_str(), static_cast<int>(Node.Text.size()), &Box, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
}

bool TOutline::Input(const TCustomInput& V)
{
	const int Selected = GetSelectedIndex();
	if (Selected >= 0 && V.Kind == TCustomInputKind::KeyDown)
	{
		if (V.Key == VK_RIGHT || V.Key == VK_ADD)
		{
			if (!Nodes_[Selected].Expanded)
				SetExpanded(Selected, true);
			else if (Branch(Selected))
				SetSelectedIndex(Selected + 1);
			return true;
		}
		if (V.Key == VK_LEFT || V.Key == VK_SUBTRACT)
		{
			if (Nodes_[Selected].Expanded)
				SetExpanded(Selected, false);
			else if (Nodes_[Selected].Parent >= 0)
				SetSelectedIndex(Nodes_[Selected].Parent);
			return true;
		}
	}
	if (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left)
	{
		if (auto Cell = CellAt(V.ClientPosition); Cell && Cell->Row < static_cast<int>(VisibleNodes_.size()))
		{
			const int Index = VisibleNodes_[Cell->Row];
			const int Step = MulDiv(16, GetWindowDpi()->GetValue(), 96);
			const int Left = CellRect(*Cell).left + (Nodes_[Index].Level - 1) * Step;
			const bool Button = Style_ != TOutlineStyle::Text && Style_ != TOutlineStyle::PictureText && V.ClientPosition.X >= Left &&
				V.ClientPosition.X < Left + Step;
			if (Branch(Index) && (V.DoubleClick || Button))
			{
				SetExpanded(Index, !Nodes_[Index].Expanded);
				return true;
			}
		}
	}
	return TDrawGrid::Input(V);
}

DCL_BEGIN_COLD_CODE
#include "outline_metadata.inc"
DCL_END_COLD_CODE
