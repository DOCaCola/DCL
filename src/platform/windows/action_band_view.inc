namespace Detail
{
	int DropButtonWidth(const TActionClientItem& Item, int Dpi)
	{
		return Item.GetComponentCount() ? MulDiv(16, Dpi, 96) : 0;
	}

	// Width of the editor control an action client hosts, in pixels.
	int HostedEditorWidth(const TActionClientItem& Item, int Dpi)
	{
		const auto Editor = Item.GetControl();
		if (!Editor)
			return 0;
		return MulDiv(std::get<TChildGeometry>(Editor.Get()->GetGeometry()).Width.value_or(0), Dpi, 96);
	}

	// A check mark with two-pixel strokes in 96-based pixels. The empty first
	// column places the mark one pixel right of the centre of its 16-pixel cell.
	constexpr std::array<std::string_view, 9> MenuCheckGlyph{
		"............##",
		"...........##.",
		"..........##..",
		".........##...",
		"........##....",
		".##....##.....",
		"..##..##......",
		"...####.......",
		"....##........",
	};
	// The layout of a dropdown in 96-based pixels. Padding runs above the first
	// and below the last row. A row starts with the image column, which fits a
	// 16-pixel image with its padding and widens for larger images, followed by a
	// one-pixel edge. The text follows with its padding on both sides, then the
	// submenu arrow column and the padding after it. The text of a row is at
	// least as high as the image column, with a pixel of padding above and below
	// it and around the row. A separator row is 6 pixels high, and the frame of
	// the dropdown is one pixel wide.
	constexpr int PopupPadding = 2;
	constexpr int PopupImageColumn = 24;
	constexpr int PopupImage = 16;
	constexpr int PopupImagePadding = 2;
	constexpr int PopupTextLeft = 8;
	constexpr int PopupTextRight = 9;
	constexpr int PopupTextVertical = 1;
	constexpr int PopupArrow = 10;
	constexpr int PopupArrowRight = 8;
	constexpr int PopupItem = 20;
	constexpr int PopupItemPadding = 1;
	constexpr int PopupSeparator = 6;
	constexpr LONG PopupFrame = 1;
	// The layout of a main menu bar in 96-based pixels: the padding before the
	// first heading and above and below the headings, and the padding on both
	// sides of a heading's measured text.
	constexpr int MenuBarLeft = 6;
	constexpr int MenuBarPadding = 2;
	constexpr int MenuHeadingText = 6;

	// The shortcut text a dropdown row shows after the caption.
	std::wstring MenuShortcutText(const TActionClientItem& Item)
	{
		const auto Action = Item.GetAction();
		if (!Action || !Action.Get()->GetShortcut())
			return {};
		return TCommandAccess::ShortcutText(*Action.Get()->GetShortcut());
	}

	LONG MenuTextWidth(HDC Dc, std::wstring_view Text)
	{
		RECT Bounds{};
		DrawTextW(Dc, Text.data(), static_cast<int>(Text.size()), &Bounds, DT_CALCRECT | DT_SINGLELINE);
		return Bounds.right;
	}

	// Measured menu text keeps room for overhanging glyphs: a sixth of the line
	// height on the left and a quarter of it on the right, where italic glyphs
	// lean further.
	struct TMenuTextMargins
	{
		LONG Left;
		LONG Right;
	};

	TMenuTextMargins MenuTextMargins(HDC Dc)
	{
		TEXTMETRICW Metrics{};
		if (!GetTextMetricsW(Dc, &Metrics))
			NativeError("Measure menu text");
		const LONG LineHeight = Metrics.tmHeight + Metrics.tmExternalLeading;
		return { (LineHeight + 5) / 6, (LineHeight + 3) / 4 };
	}

	struct TActionBarView final : TCommandViewConsumer
	{
		TComponentRef<TCustomActionBar> Owner;
		TComponentRef<TActionClients> PopupItems;
		TComponentRef<TActionClientItem> Hot, Pressed, HintItem;
		bool PointerHot = false, PressedArrow = false;
		std::shared_ptr<TNativeSession> Session;
		bool Popup = false, MenuMode = false;
		bool ShowAll = false;
		TComponentPtr<TActionClientItem> Expander;

		struct TPopupCommand
		{
			TComponentPtr<TActionClientItem> Item;
			std::function<bool()> Available, Checked, Execute;
		};

		std::vector<TPopupCommand> PopupCommands;

		const TPopupCommand* PopupCommand(const TActionClientItem& Item) const
		{
			for (const auto& Entry : PopupCommands)
				if (Entry.Item.get() == &Item && Entry.Available())
					return &Entry;
			return nullptr;
		}

		bool IsSubmenu(const TActionClientItem& I) const
		{
			return I.GetComponentCount() || Owner.Get()->HasExtraPopupItems(I);
		}

		bool Enabled(const TActionClientItem& I) const
		{
			return I.CanExecute() || Owner.Get()->HasExtraPopupItems(I) || PopupCommand(I);
		}

		bool Displays(const TActionClientItem& I) const
		{
			if (I.GetOwner() == Items())
				return true;
			const auto Entries = DisplayedItems();
			return std::ranges::find(Entries, &I) != Entries.end();
		}

		std::wstring HintText;
		bool AltChord = false;
		bool ApplicationInactive = false;
		// The menu of this bar is used from the keyboard, so its dropdowns show the
		// mnemonic underlines.
		bool KeyboardMenu = false;

		bool CaptionShown(TActionClientItem& I) const
		{
			auto* E = Popup ? nullptr : TActionCustomization::Bar(I);
			return !E || E->Captions == TBarCaptions::Selective ? I.ShowCaption : E->Captions == TBarCaptions::All;
		}

		TDpi ImageDpi() const
		{
			const auto Dpi = *Owner.Get()->GetWindowDpi();
			auto* M = Manager();
			const auto* S = M ? TActionCustomization::Find(*M) : nullptr;
			return S && S->LargeIcons ? TDpi(Dpi.GetValue() * 2) : Dpi;
		}

		LONG ScrollOffset = 0;

		explicit TActionBarView(TCustomActionBar& V)
			: Owner(V)
			, Session(TNativeSession::Acquire(V.GetContext()))
		{
		}

		TActionClients* Items() const
		{
			auto* Source = Popup ? PopupItems.Get() : Owner ? Owner.Get()->GetActionBar().Get() : nullptr;
			return Source && Source->GetManager() ? &TActionCustomization::Display(*Source) : nullptr;
		}

		TControl* CommandControl() const noexcept override
		{
			return Owner.Get();
		}

		void SourceChanged(TComponent& Changed) noexcept override
		{
			auto* M = Manager();
			if (Owner.Get() == &Changed ||
				(M && (M == &Changed || &M->EffectiveActions() == &Changed || M == ActionManagerOf(Changed) || M->GetColorMap().Get() == &Changed)))
				Remeasure();
		}

		bool UsesAction(TComponentId Id) const override
		{
			auto* Parent = Items();
			if (!Parent)
				return false;
			for (std::size_t I = 0; I < Parent->GetComponentCount(); ++I)
				if (Parent->GetItem(I).GetAction().GetIdentity() == Id)
					return true;
			return false;
		}

		TActionManager* Manager() const
		{
			auto* P = Items();
			return P ? P->GetManager() : nullptr;
		}

		bool RelatedCommands(const std::shared_ptr<TFormCommands>& C) const override
		{
			return C->Actions && C->Actions.Get() == ManagedActionList();
		}

		TActionList* ManagedActionList() const override
		{
			auto* M = Manager();
			return M ? &M->EffectiveActions() : nullptr;
		}

		void ValidateActionList(const std::shared_ptr<TFormCommands>&, TActionList*) const override
		{
		}

		void ValidateActionValue(TAction&, int, bool, std::span<const TComponentRef<TAction>>) const override
		{
		}

		TCommandViewValues CommandValues() const override
		{
			return { Items() ? Items()->GetIdentity() : 0, 0, Owner ? Owner.Get()->GetHandle() : nullptr, 0 };
		}

		const char* PreparationFailure() const noexcept override
		{
			return "The action bar changed during command preparation.";
		}

		void ReserveCommand(const TPreparedCommandInvalidation&) override
		{
		}

		void PrepareCommandRetirement(const TPreparedCommandInvalidation&) override
		{
		}

		void Refresh() const noexcept
		{
			if (Owner && Owner.Get()->GetHandle())
				InvalidateRect(Owner.Get()->GetHandle(), nullptr, FALSE);
		}

		// Command and item changes can move the rows of a ribbon group, so its editors are laid out again.
		void Remeasure() const noexcept
		{
			Refresh();
			if (Owner && Owner.Get()->GetHandle())
				Owner.Get()->ItemsResized();
		}

		void InvalidateCommand(const TPreparedCommandInvalidation&, bool) override
		{
			Remeasure();
		}

		bool HasCommandProjection(const std::shared_ptr<TFormCommands>&) const override
		{
			return false;
		}

		void ProjectCommand(const std::shared_ptr<TFormCommands>&, TCommandViewProjection) override
		{
		}

		void RetireCommandProjection(const TPreparedCommandInvalidation*) noexcept override
		{
			Remeasure();
		}

		TComponentRef<TImageList> ImagesFor(const TActionClientItem& Item) const
		{
			if (Item.GetImageIndex() >= 0)
				return Item.GetManager()->GetImages();
			const auto Action = Item.GetAction();
			const auto List = Action ? Action.Get()->GetActionList() : TComponentRef<TActionList>{};
			return List ? List.Get()->GetImages() : TComponentRef<TImageList>{};
		}

		struct TRow
		{
			TActionClientItem* Item;
			RECT Rect;
		};

		// The columns of a dropdown row, measured from its left edge: the right
		// edge of the image column, the text, the submenu arrow and the row end.
		// The caption and the shortcut text keep their margins inside the text
		// column. Rows are all equally high, apart from separators.
		struct TPopupColumns
		{
			LONG Image;
			TMenuTextMargins TextMargins;
			LONG TextLeft;
			LONG TextRight;
			LONG ArrowLeft;
			LONG Right;
			LONG ItemHeight;
		};

		// The pixel size of the image an item shows, or an empty size.
		SIZE ImageSize(const TActionClientItem& Item) const
		{
			if (!Item.ShowGlyph || Item.EffectiveImageIndex() < 0)
				return {};
			const auto Images = ImagesFor(Item);
			if (!Images)
				return {};
			const auto Size = Images.Get()->AcquireNativeView(ImageDpi()).GetPixelSize();
			return { Size.Width, Size.Height };
		}

		// The columns of a dropdown fit its widest image and its widest caption
		// with the shortcut text. Every row reserves a tab width after the
		// caption, also without a shortcut. Each measured text keeps its menu text
		// margins. The rows fit the text and the tallest image, rounded up to an
		// even height.
		TPopupColumns PopupColumns(HDC Dc, int Dpi) const
		{
			const auto Scaled = [Dpi](int Value)
			{
				return MulDiv(Value, Dpi, 96);
			};
			TEXTMETRICW Metrics{};
			if (!GetTextMetricsW(Dc, &Metrics))
				NativeError("Measure action popup text");
			const auto Margins = MenuTextMargins(Dc);
			const auto Measure = [&](std::wstring_view Text)
			{
				return MenuTextWidth(Dc, Text) + Margins.Left + Margins.Right;
			};
			const LONG TabWidth = Measure(L"\t");
			LONG ImageWidth = 0;
			LONG ImageHeight = 0;
			LONG TextWidth = 0;
			for (auto* Item : DisplayedItems())
			{
				const auto Image = ImageSize(*Item);
				ImageWidth = std::max(ImageWidth, Image.cx);
				ImageHeight = std::max(ImageHeight, Image.cy);
				LONG Width = TabWidth;
				if (CaptionShown(*Item))
					Width += Measure(Item->EffectiveCaption());
				const auto Shortcut = MenuShortcutText(*Item);
				if (!Shortcut.empty())
					Width += Measure(Shortcut);
				TextWidth = std::max(TextWidth, Width);
			}
			TPopupColumns Columns{};
			Columns.Image = Scaled(PopupImageColumn) + std::max<LONG>(0, ImageWidth - Scaled(PopupImage)) + 1;
			Columns.TextMargins = Margins;
			Columns.TextLeft = Columns.Image + Scaled(PopupTextLeft);
			Columns.TextRight = Columns.TextLeft + TextWidth;
			Columns.ArrowLeft = Columns.TextRight + Scaled(PopupTextRight);
			Columns.Right = Columns.ArrowLeft + Scaled(PopupArrow) + Scaled(PopupArrowRight);
			LONG Height = std::max<LONG>(Metrics.tmHeight + 2 * Scaled(PopupTextVertical), Scaled(PopupItem));
			Height = std::max<LONG>(Height, ImageHeight + 2 * Scaled(PopupImagePadding));
			Height += Height % 2;
			Columns.ItemHeight = Height + 2 * Scaled(PopupItemPadding);
			return Columns;
		}

		// Dropdown rows start at the left edge, under the frame, and span the
		// client width up to the frame on the right.
		std::vector<TRow> PopupRows(HDC Dc, const RECT& Client, int Dpi) const
		{
			const auto Columns = PopupColumns(Dc, Dpi);
			const LONG Right = std::max(Columns.Right, Client.right - PopupFrame);
			LONG Top = MulDiv(PopupPadding, Dpi, 96) - ScrollOffset;
			std::vector<TRow> Result;
			for (auto* Item : DisplayedItems())
			{
				LONG Height = Columns.ItemHeight;
				if (Item->GetSeparator())
					Height = MulDiv(PopupSeparator, Dpi, 96);
				Result.push_back({ Item, RECT{ 0, Top, Right, Top + Height } });
				Top += Height;
			}
			return Result;
		}

		// The headings of a main menu bar follow each other after the bar's
		// padding and fit their caption with its menu text margins and image.
		std::vector<TRow> MenuBarRows(HDC Dc, const RECT& Client, int Dpi) const
		{
			const LONG Padding = MulDiv(MenuBarPadding, Dpi, 96);
			const LONG TextPadding = MulDiv(MenuHeadingText, Dpi, 96);
			const auto Margins = MenuTextMargins(Dc);
			LONG Offset = Client.left + MulDiv(MenuBarLeft, Dpi, 96);
			std::vector<TRow> Result;
			for (auto* Item : DisplayedItems())
			{
				LONG Width = 2 * TextPadding;
				if (CaptionShown(*Item))
					Width += MenuTextWidth(Dc, Item->EffectiveCaption()) + Margins.Left + Margins.Right;
				const auto Image = ImageSize(*Item);
				if (Image.cx)
					Width += Image.cx + TextPadding;
				if (Offset >= Client.right)
					break;
				Result.push_back({ Item, RECT{ Offset, Padding, std::min(Client.right, Offset + Width), Client.bottom - Padding } });
				Offset += Width;
			}
			return Result;
		}

		std::vector<TActionClientItem*> DisplayedItems() const
		{
			return Owner.Get()->GetDisplayedItems();
		}

		std::vector<TActionClientItem*> LocalItems() const
		{
			std::vector<TActionClientItem*> ItemsToShow;
			auto* Source = Items();
			if (!Source)
				return ItemsToShow;
			auto* M = Source->GetManager();
			bool Hidden = false;
			for (std::size_t I = 0; I < Source->GetComponentCount(); ++I)
			{
				auto& Item = Source->GetItem(I);
				if (!Item.Visible)
					continue;
				if (Expander && !ShowAll && !M->RecentlyUsed(Item))
					Hidden = true;
				else
					ItemsToShow.push_back(&Item);
			}
			for (const auto& Entry : PopupCommands)
				if (Entry.Available())
					ItemsToShow.push_back(Entry.Item.get());
			if (Hidden)
				ItemsToShow.push_back(Expander.get());
			return ItemsToShow;
		}

		std::vector<TRow> Rows(bool Measure = false) const
		{
			std::vector<TRow> R;
			auto* Parent = Items();
			auto* C = Owner.Get();
			if (!Parent || !C || !C->GetHandle())
				return R;
			const auto Window = C->GetHandle();
			RECT Client{};
			GetClientRect(Window, &Client);
			const auto Dpi = C->GetWindowDpi()->GetValue();
			TWindowDc WindowDc(Window);
			HDC Dc = WindowDc.Value;
			TCanvasDcScope Saved(Dc);
			auto Font = reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0));
			if (Font)
				SelectObject(Dc, Font);
			if (Popup)
				return PopupRows(Dc, Client, Dpi);
			if (const auto Area = C->GetHeadingArea(Client, Dpi))
				return MenuBarRows(Dc, *Area, Dpi);
			const int Padding = MulDiv(14, Dpi, 96);
			const int MinimumWidth = MulDiv(26, Dpi, 96);
			LONG Offset = 0;
			const auto Group = C->ButtonGroupLayout();
			for (auto* Entry : Measure ? LocalItems() : DisplayedItems())
			{
				auto& Item = *Entry;
				if (Item.GetSeparator())
				{
					const LONG Width = MulDiv(PopupSeparator, Dpi, 96);
					R.push_back({ &Item, RECT{ Offset, 0, Offset + Width, Client.bottom } });
					Offset += Width;
					continue;
				}
				LONG TextWidth = 0;
				if (CaptionShown(Item))
					TextWidth = MenuTextWidth(Dc, Item.EffectiveCaption());
				const auto Image = ImageSize(Item);
				const LONG ImageWidth = Image.cx ? Image.cx + 4 : 0;
				const bool Large = Group && Group->Rows == 1 && !Item.GetControl();
				const LONG W = HostedEditorWidth(Item, Dpi) + Padding + (Large ? std::max(TextWidth, Image.cx * 2) : TextWidth + ImageWidth) +
					(Group ? DropButtonWidth(Item, Dpi) : 0);
				const RECT Bounds{ Offset, 0, Offset + std::max<LONG>(MinimumWidth, W), Client.bottom };
				R.push_back({ &Item, Bounds });
				Offset = Bounds.right;
			}
			if (Group && !R.empty())
			{
				const size_t Rows = static_cast<size_t>(Group->Rows);
				const size_t Columns = (R.size() + Rows - 1) / Rows;
				const bool Across = Group->Across;
				std::vector<LONG> Widths(Columns);
				for (size_t I = 0; I < R.size(); ++I)
				{
					const auto Column = Across ? I % Columns : I / Rows;
					Widths[Column] = std::max(Widths[Column], R[I].Rect.right - R[I].Rect.left);
				}
				std::vector<LONG> Edges(1);
				for (auto Width : Widths)
					Edges.push_back(Edges.back() + Width);
				const LONG Height = Group->Height;
				for (size_t I = 0; I < R.size(); ++I)
				{
					const auto Column = Across ? I % Columns : I / Rows;
					const auto Row = static_cast<LONG>(Across ? I / Columns : I % Rows);
					R[I].Rect = { Edges[Column], MulDiv(Height, Row, Group->Rows), Edges[Column + 1], MulDiv(Height, Row + 1, Group->Rows) };
				}
			}
			return R;
		}

		// Separators take no part in pointer and keyboard selection.
		TActionClientItem* Hit(POINT Position) const
		{
			for (const auto& Row : Rows())
				if (PtInRect(&Row.Rect, Position) && !Row.Item->GetSeparator())
					return Row.Item;
			return nullptr;
		}

		void Reveal(TActionClientItem& Item)
		{
			if (!Popup)
				return;
			const auto Bounds = Owner.Get()->GetItemRect(Item);
			RECT Client{};
			GetClientRect(Owner.Get()->GetHandle(), &Client);
			const LONG Padding = MulDiv(PopupPadding, Owner.Get()->GetWindowDpi()->GetValue(), 96);
			if (Bounds.top < Padding)
				ScrollOffset += Bounds.top - Padding;
			else if (Bounds.bottom > Client.bottom - Padding)
				ScrollOffset += Bounds.bottom - (Client.bottom - Padding);
		}

		void PublishMenuHint() const
		{
			if (!Session->MenuHintOwner)
				return;
			auto* Item = Hot.Get();
			auto* Action = Item && !Item->GetSeparator() ? Item->GetAction().Get() : nullptr;
			SelectMenuHelp(*Session, Action ? Action->GetHint() : std::wstring_view{});
		}

		void Choose(TActionClientItem* Item, bool Pointer = false)
		{
			PointerHot = Pointer && Item;
			Hot = Item ? TComponentRef<TActionClientItem>(*Item) : TComponentRef<TActionClientItem>{};
			Refresh();
			if (Popup || MenuMode)
				PublishMenuHint();
		}

		void LeaveMenu()
		{
			MenuMode = KeyboardMenu = AltChord = false;
			Pressed = {};
			Choose(nullptr);
		}

		void Step(int Direction)
		{
			auto R = Rows();
			std::erase_if(R,
				[](const TRow& Row)
				{
					return Row.Item->GetSeparator();
				});
			if (R.empty())
			{
				Choose(nullptr);
				return;
			}
			auto At = std::ranges::find(R, Hot.Get(), &TRow::Item);
			const auto Count = static_cast<int>(R.size());
			int I = At == R.end() ? (Direction > 0 ? -1 : 0) : static_cast<int>(At - R.begin());
			auto* Next = R[(I + Direction + Count) % Count].Item;
			Reveal(*Next);
			Choose(Next);
		}

		bool Mnemonic(wchar_t Key)
		{
			for (auto R : Rows())
			{
				const auto S = R.Item->EffectiveCaption();
				for (std::size_t I = 0; I + 1 < S.size(); ++I)
					if (S[I] == L'&')
					{
						if (S[++I] == L'&')
							continue;
						if (towupper(S[I]) == towupper(Key))
						{
							Choose(R.Item);
							TActionBandUI::Activate(*Owner.Get(), *R.Item);
							return true;
						}
						break;
					}
			}
			return false;
		}
	};

	void TActionCustomization::Refresh(TActionManager& M)
	{
		auto Session = ExistingSession(M.GetContext());
		if (!Session)
			return;
		std::vector<TComponentRef<TCustomActionBar>> Bars;
		for (const auto& W : Session->SingleCommandViews)
		{
			auto V = std::dynamic_pointer_cast<TActionBarView>(W.lock());
			if (V && V->Manager() == &M)
				Bars.push_back(V->Owner);
		}
		for (auto Ref : Bars)
			if (auto* B = Ref.Get())
			{
				B->ApplyVisible(B->GetVisible());
				if (auto* P = B->GetParent())
					P->Realign();
				B->Invalidate();
			}
	}

	bool TActionBandUI::UpdateHint(TCustomActionBar& B, POINT Position)
	{
		auto* I = B.View_->Hit(Position);
		if (I == B.View_->HintItem.Get())
			return false;
		B.View_->HintItem = I ? TComponentRef<TActionClientItem>(*I) : TComponentRef<TActionClientItem>{};
		return true;
	}

	TActionClientItem* TActionBandUI::HintItem(const TCustomActionBar& B)
	{
		return B.View_->HintItem.Get();
	}

	TActionClients* TActionBandUI::Items(const TCustomActionBar& C)
	{
		return C.View_->Items();
	}

	std::vector<TActionClientItem*> TActionBandUI::DisplayedItems(const TCustomActionBar& C)
	{
		return C.View_->DisplayedItems();
	}

	bool TActionBandUI::IsExpander(const TCustomActionBar& C, const TActionClientItem& Item)
	{
		return C.View_->Expander.get() == &Item;
	}

	bool TActionBandUI::IsPopup(const TCustomActionBar& C)
	{
		return C.View_->Popup;
	}

	void TActionBandUI::Focus(TCustomActionBar& C, TActionClientItem& I)
	{
		C.View_->Choose(&I);
	}

	bool IsFormMenu(const TControl& C)
	{
		if (C.GetClassIdentity().IsA(TActionMainMenuBar::StaticIdentity()))
			return true;
		const auto Session = ExistingSession(C.GetContext());
		return Session && Session->FramePresentation && Session->FramePresentation->IsMenu(C);
	}

	template<class Match>
	TWinControl* FindMenuControl(TWinControl& Container, const TControl* Except, const Match& Matches)
	{
		for (std::size_t I = 0; I < Container.GetControlCount(); ++I)
			if (auto* C = TControlAccess::Window(Container.GetControl(I)); C && C != Except)
			{
				if (Matches(*C))
					return C;
				if (auto* Nested = FindMenuControl(*C, Except, Matches))
					return Nested;
			}
		return nullptr;
	}

	TWinControl* FindActionMenu(TWinControl& Container, const TControl* Except = nullptr)
	{
		return FindMenuControl(Container, Except,
			[](TWinControl& C)
			{
				return C.GetVisible() && IsFormMenu(C);
			});
	}

	TWinControl* FindDocumentMenu(TForm& Form)
	{
		if (auto* Menu = FindActionMenu(Form))
			return Menu;
		return FindMenuControl(Form, nullptr,
			[](TWinControl& C)
			{
				return C.GetClassIdentity().IsA(TActionMainMenuBar::StaticIdentity());
			});
	}

	void TActionBandUI::ValidateMenu(TForm& Form)
	{
		if (FindActionMenu(Form))
			throw std::invalid_argument("A form with a visible ribbon or action main menu bar cannot also have a MainMenu.");
	}

	void TActionBandUI::ValidateParent(TControl& C, TWinControl* Parent)
	{
		if (!Parent)
			return;
		auto* Container = TControlAccess::Window(C);
		if (!Container)
			return;
		auto* Candidate = IsFormMenu(C) && C.GetVisible() ? Container : FindActionMenu(*Container);
		if (!Candidate)
			return;
		if (FindActionMenu(*Container, Candidate))
			throw std::invalid_argument("Only one active main menu is allowed on a form.");
		auto* P = Parent;
		while (P->GetParent())
			P = P->GetParent();
		if (!P->GetClassIdentity().IsA(TForm::StaticIdentity()))
			return;
		auto& Form = static_cast<TForm&>(*P);
		if (Form.GetMainMenu() || FindActionMenu(Form, &C))
			throw std::invalid_argument("Only one active main menu is allowed on a form.");
	}

	void AttachMenuInteraction(TNativeSession& Session)
	{
		struct TInteraction final : TMenuInteraction
		{
			bool Route(TForm& F, HWND H, UINT M, WPARAM W, LPARAM L) const override
			{
				return TActionBandUI::Route(F, H, M, W, L);
			}

			void ValidateParent(TControl& C, TWinControl* Parent) const override
			{
				TActionBandUI::ValidateParent(C, Parent);
			}

			void ValidateMenu(TForm& F) const override
			{
				TActionBandUI::ValidateMenu(F);
			}

			TWinControl* FindMenu(TForm& F, bool Document) const override
			{
				return Document ? FindDocumentMenu(F) : FindActionMenu(F);
			}
		};

		static const TInteraction Interaction;
		Session.Menus = &Interaction;
	}
} // namespace Detail

TCustomActionBar::TCustomActionBar(TConstructionKey K)
	: TCustomControl(K)
	, View_(std::make_shared<Detail::TActionBarView>(*this))
{
	SetGeometry(TChildGeometry{ { 0, 0 }, 240, 26 });
	SetAlign(TAlign::Top);
	auto& Session = *View_->Session;
	Detail::AttachMenuInteraction(Session);
	if (Session.PumpRevision == UINT64_MAX)
		throw std::overflow_error("Command registration order exhausted.");
	Session.SingleCommandViews.emplace_back(View_);
	View_->RegistrationOrder = Session.PumpRevision++;
}

TCustomActionBar::~TCustomActionBar() noexcept
{
	auto& S = *View_->Session;
	if (std::erase_if(S.SingleCommandViews,
			[&](const auto& W)
			{
				auto V = W.lock();
				return !V || V == View_;
			}))
		Detail::AdvancePumpRevision(S);
}

std::vector<TActionClientItem*> TCustomActionBar::GetDisplayedItems() const
{
	return View_->LocalItems();
}

bool TCustomActionBar::HasExtraPopupItems(const TActionClientItem&) const
{
	return false;
}

void TCustomActionBar::PopulatePopup(const TActionClients&, Detail::TActionBarView&) const
{
}

std::optional<RECT> TCustomActionBar::GetHeadingArea(RECT, UINT) const
{
	return {};
}

bool TCustomActionBar::GetShowHint() const
{
	GetContext().CheckThread();
	auto* Items = View_->Items();
	auto* Manager = Items ? Items->GetManager() : nullptr;
	if (const auto* Settings = Manager ? Detail::TActionCustomization::Find(*Manager) : nullptr)
		return Settings->ShowHints;
	return TControl::GetShowHint();
}

bool TCustomActionBar::UpdateHintAction(TPixelPoint Point, TComponentRef<TAction>& Action)
{
	const bool Changed = Detail::TActionBandUI::UpdateHint(*this, { Point.X, Point.Y });
	if (const auto* Item = View_->HintItem.Get())
		Action = Item->GetAction();
	return Changed;
}

bool TCustomActionBar::IsPresentationVisible() const
{
	return IsBarShown();
}

bool TCustomActionBar::IsBarShown() const
{
	return Detail::TActionCustomization::Visible(*this);
}

bool TActionMainMenuBar::IsBarShown() const
{
	const auto* Form = Detail::ParentForm(*this);
	return (GetMode() != TCreationMode::Runtime || !Form || Form->GetFormStyle() != TFormStyle::MDIChild) && TCustomActionBar::IsBarShown();
}

std::vector<TActionClientItem*> TActionMainMenuBar::GetDisplayedItems() const
{
	auto Items = TCustomActionBar::GetDisplayedItems();
	auto* Form = Detail::ParentForm(*this);
	if (Form && Form->GetFormStyle() == TFormStyle::MDIForm)
	{
		if (const auto Doc = Form->GetActiveMDIChild())
		{
			if (auto* Bar = Detail::FindDocumentMenu(*Doc.Get()); Bar && Bar->GetClassIdentity().IsA(StaticIdentity()))
				return Detail::MergeMenuGroups(std::move(Items), static_cast<TActionMainMenuBar*>(Bar)->GetDisplayedItems(),
					[](const TActionClientItem* I)
					{
						return I->GetGroupIndex();
					});
		}
	}
	return Items;
}

bool TActionMainMenuBar::HasExtraPopupItems(const TActionClientItem& Item) const
{
	if (WindowMenu_.Get() != &Item)
		return false;
	auto* Frame = Detail::ParentForm(*this);
	return Frame && Frame->GetMDIChildCount();
}

void TActionMainMenuBar::PopulatePopup(const TActionClients& Heading, Detail::TActionBarView& Popup) const
{
	if (WindowMenu_.Get() != &Heading)
		return;
	auto* Frame = Detail::ParentForm(*this);
	if (!Frame)
		return;
	unsigned Index = 0;
	for (const auto& Doc : Frame->GetMDIChildren())
	{
		auto Entry = MakeComponent<TActionClientItem>(Popup.Owner.Get()->GetConstructionContext());
		++Index;
		Entry->SetCaption((Index <= 9 ? L"&" : L"") + std::to_wstring(Index) + L" " + std::wstring(Doc.Get()->GetCaption()));
		Popup.PopupCommands.push_back({ std::move(Entry),
			[Doc]
			{
				return Doc && Doc.Get()->GetHandle();
			},
			[Doc, Owner = TComponentRef<TForm>(*Frame)]
			{
				return Owner && Owner.Get()->GetActiveMDIChild().Get() == Doc.Get();
			},
			[Doc]
			{
				HWND Window = Doc ? Doc.Get()->GetHandle() : nullptr;
				if (Window)
					SendMessageW(::GetParent(Window), WM_MDIACTIVATE, reinterpret_cast<WPARAM>(Window), 0);
				return Window != nullptr;
			} });
	}
}

TComponentRef<TForm> TActionMainMenuBar::MaximizedDocument() const
{
	auto* Frame = Detail::ParentForm(*this);
	auto Doc = Frame ? Frame->GetActiveMDIChild() : TComponentRef<TForm>{};
	return Doc && IsZoomed(Doc.Get()->GetHandle()) ? Doc : TComponentRef<TForm>{};
}

std::optional<RECT> TActionMainMenuBar::GetHeadingArea(RECT Area, UINT Dpi) const
{
	if (MaximizedDocument())
	{
		const auto Width = GetSystemMetricsForDpi(SM_CXMENUSIZE, Dpi);
		Area.left += Width;

		Area.right -= 3 * Width;
	}
	return Area;
}

TActionMainMenuBar::TActionMainMenuBar(TConstructionKey K)
	: TCustomActionBar(K)
	, OnPopup_(*this)
{
	Detail::TNativeFontAccess::SetMenuFontSource(*this, true);
}

bool TActionMainMenuBar::GetUseSystemFont() const
{
	GetContext().CheckThread();
	return Detail::TNativeFontAccess::UsesMenuFont(*this);
}

void TActionMainMenuBar::SetUseSystemFont(bool Value)
{
	TDispatchScope Dispatch(GetContext());
	CheckMutable();
	if (Value == GetUseSystemFont())
		return;
	if (!IsConstructionComplete())
	{
		if (Value)
			SetFont(TParentFont{});
		Detail::TNativeFontAccess::SetMenuFontSource(*this, Value);
		return;
	}
	const TFontValue Requested = Value ? TParentFont{} : GetFont();
	Detail::TNativeFontAccess::TWrite Write(*this, Requested, true, Value);
	if (!Write.IsCurrent())
		throw std::logic_error("Menu font source changed during preparation.");
	Write.Publish();
	Write.Complete();
}

TEvent<TActionClientItem&>& TActionMainMenuBar::GetOnPopup() noexcept
{
	return OnPopup_;
}

TActionToolBar::TActionToolBar(TConstructionKey K)
	: TCustomActionBar(K)
{
}

void TActionMainMenuBar::ValidateVisible(bool Value) const
{
	TCustomActionBar::ValidateVisible(Value);
	if (Value && GetParent())
	{
		auto* F = Detail::ParentForm(*this);
		if (F && (F->GetMainMenu() || Detail::FindActionMenu(*F, this)))
			throw std::invalid_argument("Only one active main menu is allowed on a form.");
	}
}

int TCustomActionBar::MeasureItemsWidth() const
{
	LONG Width = 0;
	for (const auto& Row : View_->Rows(true))
		Width = std::max(Width, Row.Rect.right);
	return Width;
}

RECT TCustomActionBar::GetItemRect(const TActionClientItem& Item) const
{
	for (auto R : View_->Rows())
		if (R.Item == &Item)
			return R.Rect;
	return {};
}

TActionClientItem* TCustomActionBar::GetHotItem() const
{
	return View_->Hot.Get();
}

std::wstring_view TCustomActionBar::GetHint() const
{
	auto* M = View_->Manager();
	auto* S = M ? Detail::TActionCustomization::Find(*M) : nullptr;
	if (S && !S->ShowHints)
		return {};
	auto* Item = View_->HintItem.Get();
	const auto A = Item ? Item->GetAction() : TComponentRef<TAction>{};
	if (!A)
		return TControl::GetHint();
	auto& Text = View_->HintText;
	Text = A.Get()->GetHint();
	if (Text.empty())
		Text = Item->EffectiveCaption();
	if (View_->Session->HintShortCuts && (!S || S->ShortcutHints) && A.Get()->GetShortcut())
	{
		Text.insert(Detail::SplitHint(Text).Short.size(), L" (" + Detail::TCommandAccess::ShortcutText(*A.Get()->GetShortcut()) + L")");
	}
	return Text;
}

TPixelSize TCustomActionBar::GetContentMinimumPixelSize() const
{
	const auto Dpi = GetWindowDpi();
	auto* M = View_ ? View_->Manager() : nullptr;
	auto* S = M ? Detail::TActionCustomization::Find(*M) : nullptr;
	if (!S || !S->LargeIcons || !Dpi)
		return {};
	int Height = 0;
	auto& Items = *View_->Items();
	for (std::size_t I = 0; I < Items.GetComponentCount(); ++I)
	{
		auto& Item = Items.GetItem(I);
		auto Images = View_->ImagesFor(Item);
		if (Images && Item.ShowGlyph && Item.Visible && Item.EffectiveImageIndex() >= 0)
			Height = std::max(Height, LogicalToPixels(Images.Get()->GetDisplaySize(), View_->ImageDpi()).Height);
	}
	return { 0, Height ? Height + MulDiv(4, Dpi->GetValue(), 96) : 0 };
}

UINT TCustomActionBar::GetDialogCode() const
{
	return DLGC_WANTARROWS | DLGC_WANTCHARS;
}

// A change of the keyboard cues shows or hides the mnemonic underlines.
bool TCustomActionBar::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_UPDATEUISTATE)
		View_->Refresh();
	else if (Message == WM_MOUSELEAVE && View_->PointerHot && !View_->MenuMode)
	{
		if (auto* Item = GetHotItem(); Item && !Detail::TActionBandUI::Expanded(*Item))
			View_->Choose(nullptr);
	}
	return TCustomControl::NativeMessage(Message, WParam, LParam, Result);
}

#include "action_band_popup.inc"
