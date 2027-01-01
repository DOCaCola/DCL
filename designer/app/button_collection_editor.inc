namespace
{
	std::string ButtonCollectionKey(const TFormNode& N)
	{
		if (N.Class == "TCategoryButtons")
			return "Categories";
		if (N.Class == "TButtonCategory" || N.Class == "TButtonGroup")
			return "Items";
		return {};
	}

	TButtonEntryEdits ReadButtonCollection(const TFormDocument& Doc, const TFormNode& Root, bool& ReadOnly)
	{
		std::vector<TButtonEntryEdit> Rows;
		const auto Visit = [&](auto&& Self, const TFormNode& Owner) -> void
		{
			for (const auto& Id : Owner.Components)
			{
				const auto& N = Node(Doc, Id);
				if (N.Opaque || !N.InheritedFrom.empty())
				{
					ReadOnly = true;
					continue;
				}
				auto& Row = Rows.emplace_back();
				Row.Id = Id;
				Row.Category = N.Class == "TButtonCategory";
				const auto& Type = Row.Category ? TButtonCategory::StaticClass() : TButtonItem::StaticClass();
				Row.Caption = Wide(std::get<std::string>(Value(N, Type, "Caption")));
				if (Row.Category)
				{
					Row.Collapsed = std::get<bool>(Value(N, Type, "Collapsed"));
					Self(Self, N);
				}
				else
				{
					Row.Action = std::get<TDocumentReference>(Value(N, Type, "Action")).Id.value_or("");
					Row.ImageIndex = static_cast<int>(std::get<std::int64_t>(Value(N, Type, "ImageIndex")));
				}
			}
		};
		ReadOnly = !Root.InheritedFrom.empty();
		Visit(Visit, Root);
		return TButtonEntryEdits(Rows);
	}

	void ApplyButtonCollection(TDocumentEdit& Edit, const TFormNode& Root, const TButtonEntryEdits& Data)
	{
		bool ReadOnly = false;
		const auto Before = ReadButtonCollection(Edit.GetDocument(), Root, ReadOnly);
		if (ReadOnly)
			throw std::invalid_argument("The collection contains inherited or unknown components.");
		const auto Rows = Data.GetValues();
		for (const auto& Row : Before.GetValues() | std::views::reverse)
			if (std::ranges::find(Rows, Row.Id, &TButtonEntryEdit::Id) == Rows.end())
				Edit.Delete(std::array<std::string_view, 1>{ Row.Id });
		std::string Category = Root.Id;
		std::size_t CategoryIndex = 0, ItemIndex = 0;
		for (const auto& Row : Rows)
		{
			const auto& Owner = Row.Category ? Root.Id : Category;
			if (Root.Class == "TCategoryButtons" && !Row.Category && Owner == Root.Id)
				throw std::invalid_argument("Select a category for the button.");
			const auto Position = Row.Category ? CategoryIndex++ : ItemIndex++;
			std::vector<TFormProperty> Patch;
			Patch.emplace_back("Caption", Utf8(Row.Caption));
			if (Row.Category)
				Patch.emplace_back("Collapsed", Row.Collapsed);
			else
			{
				Patch.emplace_back("ImageIndex", std::int64_t{ Row.ImageIndex });
				Patch.emplace_back("Action", Row.Action.empty() ? TDocumentReference{} : TDocumentReference(Row.Action));
			}
			auto Id = Row.Id;
			if (Id.empty())
				Id = Edit.Insert(
					Row.Category ? "TButtonCategory" : "TButtonItem", Owner, {}, Row.Category ? "Category" : "Item", true, Patch, Position);
			else
			{
				auto Original = std::ranges::find(Before.GetValues(), Id, &TButtonEntryEdit::Id);
				if (Original == Before.GetValues().end() || Original->Category != Row.Category)
					throw std::invalid_argument("Collection membership changed.");
				Edit.SetProperties(Id, Patch);
				Edit.MoveOwner(Id, Owner, Position);
			}
			if (Row.Category)
			{
				Category = Id;
				ItemIndex = 0;
			}
		}
	}

	class TButtonEntryFields final : public TPropertyGrid
	{
	public:
		using TPropertyGrid::TPropertyGrid;

		void Display(TButtonEntryEdit* Entry, const std::vector<TMetadataChoice>& Actions)
		{
			Entry_ = Entry;
			std::vector<TPropertyGridRow> Properties;
			const auto Add = [&](std::string_view Key, std::wstring Text) -> TPropertyGridRow&
			{
				auto& R = Properties.emplace_back();
				R.Key = Key;
				R.Name = Wide(Key);
				R.Value = std::move(Text);
				return R;
			};
			if (Entry)
			{
				Add("Caption", Entry->Caption);
				if (Entry->Category)
				{
					auto& R = Add("Collapsed", Entry->Collapsed ? L"True" : L"False");
					R.Editor = TPropertyEditorKind::Choice;
					R.Choices = { { L"False", L"False" }, { L"True", L"True" } };
				}
				else
				{
					Add("ImageIndex", std::to_wstring(Entry->ImageIndex));
					auto& R = Add("Action", L"(none)");
					R.Editor = TPropertyEditorKind::Choice;
					R.Choices = Actions;
					for (const auto& A : Actions)
						if (A.Token == Wide(Entry->Action))
							R.Value = A.Label;
				}
			}
			Rows = Properties;
		}

	protected:
		TPropertyAcceptResult AcceptValue(const TPropertyGridEdit& E) override
		{
			auto Next = *Entry_;
			if (E.Key == "Caption")
				Next.Caption = E.Text;
			else if (E.Key == "Action")
				Next.Action = Utf8(E.Text);
			else if (E.Key == "Collapsed")
				Next.Collapsed = E.Text == L"True";
			else
			{
				auto S = Utf8(E.Text);
				int Index;
				auto [End, Error] = std::from_chars(S.data(), S.data() + S.size(), Index);
				if (Error != std::errc{} || End != S.data() + S.size() || Index < -1)
					return { false, L"Enter an image index or -1." };
				Next.ImageIndex = Index;
			}
			auto R = TPropertyGrid::AcceptValue(E);
			if (R.Accepted)
				*Entry_ = std::move(Next);
			return R;
		}

	private:
		TButtonEntryEdit* Entry_ = nullptr;
	};

	class TButtonCollectionEditor final : public TForm
	{
	public:
		TButtonCollectionEditor(TConstructionKey Key, const TPropertyDialogRequest& Request, const TFormDocument& Doc, const std::string& Bar)
			: TForm(Key)
			, Request_(Request)
		{
			Categorized_ = Node(Doc, Bar).Class == "TCategoryButtons";
			Caption = std::wstring(Categorized_ ? L"Categories Editor" : L"Button Items Editor") + L" - " + Request.Title;
			SetGeometry(TFormGeometry{ { 0, 0 }, { 594, 366 } });
			const auto& Source = std::get<TButtonEntryEdits>(*Request.DialogValue);
			Rows_.assign(Source.GetValues().begin(), Source.GetValues().end());
			Actions_.emplace_back(L"(none)", L"");
			const auto& Form = Node(Doc, Doc.GetData().Root);
			const auto Attached = std::ranges::find(Form.Properties, "ActionList", &TFormProperty::Name);
			if (Attached != Form.Properties.end())
			{
				const auto& Ref = std::get<TDocumentReference>(Attached->Value);
				if (Ref.Id)
					for (const auto& Id : Node(Doc, *Ref.Id).Components)
					{
						const auto& Child = Node(Doc, Id);
						if (!Child.Opaque && Child.Class == "TAction")
							Actions_.emplace_back(Wide(Child.Name), Wide(Id));
					}
			}
			List_ = &Create<TListBox>();
			List_->SetName("Entries");
			List_->Parent = this;
			List_->SetGeometry(TChildGeometry{ { 10, 10 }, 170, 244 });
			Fields_ = &Create<TButtonEntryFields>();
			Fields_->Parent = this;
			Fields_->SetGeometry(TChildGeometry{ { 188, 10 }, 394, 244 });
			List_->GetOnSelectionChange().BindRuntime(*this,
				[this](TComponent&)
				{
					if (Updating_)
						return;
					if (Fields_->AcceptEdit())
						Select(List_->GetCurrentIndex());
					else
					{
						Updating_ = true;
						List_->SetSelectedIndex(Index_);
						Updating_ = false;
					}
				});
			AddItem_ = &AddButton("AddItem", L"Add item", 10, 260,
				[this]
				{
					const auto At = Index_ ? *Index_ + 1 : Rows_.size();
					Rows_.insert(Rows_.begin() + At, TButtonEntryEdit{});
					Select(At);
				});
			if (Categorized_)
				AddButton("AddCategory", L"Add category", 98, 260,
					[this]
					{
						auto& Row = Rows_.emplace_back();
						Row.Category = true;
						Select(Rows_.size() - 1);
					});
			Remove_ = &AddButton("Remove", L"Remove", 186, 260,
				[this]
				{
					auto At = *Index_;
					Rows_.erase(Rows_.begin() + At, Rows_.begin() + End(At));
					Select(Rows_.empty() ? std::nullopt : std::optional{ std::min(At, Rows_.size() - 1) });
				});
			Up_ = &AddButton("MoveUp", L"Move up", 10, 292,
				[this]
				{
					Move(false);
				});
			Down_ = &AddButton("MoveDown", L"Move down", 98, 292,
				[this]
				{
					Move(true);
				});
			Status_ = &Create<TLabel>();
			Status_->Parent = this;
			Status_->SetGeometry(TChildGeometry{ { 188, 297 }, 394, 23 });
			Ok_ = &AddButton("OK", L"OK", 406, 330,
				[this]
				{
					if (!Request_.Current())
					{
						FinishModal(TModalResult::Aborted);
						return;
					}
					Candidate_.emplace(TButtonEntryEdits(Rows_));
					const auto Result = Request_.TryAccept(*Candidate_);
					if (Result.Accepted)
						FinishModal(TModalResult::Accepted);
					else
						Status_->Caption = Result.Error;
				});
			auto& Cancel = Create<TButton>();
			Cancel.Parent = this;
			Cancel.Caption = L"Cancel";
			Cancel.Name = "Cancel";
			Cancel.SetGeometry(TChildGeometry{ { 496, 330 }, 82, 26 });
			Cancel.GetOnClick().BindRuntime(*this,
				[this](TComponent&)
				{
					FinishModal(TModalResult::Cancelled);
				});
			Cancel_ = &Cancel;
			Select(Rows_.empty() ? std::nullopt : std::optional<std::size_t>{ 0 });
		}

		TPropertyDialogResult Execute(TForm& Host)
		{
			SetWindowOwner(TComponentRef<TForm>(Host));
			SetDefaultButton(TComponentRef<TButton>(*Ok_));
			SetCancelButton(TComponentRef<TButton>(*Cancel_));
			SetBorderStyle(TFormBorderStyle::Dialog);
			SetPlacement(TFormPlacement::CenterOwner);
			Visible = false;
			Realize();
			const auto R = ShowModal(Host, IsWindowVisible(Host.GetHandle()) ? SW_SHOWNORMAL : SW_HIDE);
			return { R, R == TModalResult::Accepted ? Candidate_ : std::nullopt };
		}

	private:
		template<class F>
		TButton& AddButton(std::string_view Name, std::wstring_view Label, int X, int Y, F Action)
		{
			auto& Button = Create<TButton>();
			Button.SetParent(this);
			Button.SetName(Name);
			Button.SetCaption(std::wstring(Label));

			Button.SetGeometry(TChildGeometry{ { X, Y }, 82, 26 });
			Button.GetOnClick().BindRuntime(*this,
				[this, Action](TComponent&)
				{
					if (Fields_->AcceptEdit())
						Action();
				});
			return Button;
		}

		std::size_t End(std::size_t I) const
		{
			auto J = I + 1;
			if (Rows_[I].Category)
				while (J < Rows_.size() && !Rows_[J].Category)
					++J;
			return J;
		}

		std::optional<std::size_t> Sibling(std::size_t I, bool Next) const
		{
			if (Next)
			{
				auto J = End(I);
				if (J < Rows_.size() && Rows_[J].Category == Rows_[I].Category)
					return J;
			}
			else if (I)
			{
				auto J = I - 1;
				if (Rows_[I].Category)
					while (J && !Rows_[J].Category)
						--J;
				if (Rows_[J].Category == Rows_[I].Category)
					return J;
			}
			return {};
		}

		void Move(bool Next)
		{
			const auto I = *Index_, J = *Sibling(I, Next);
			if (Next)
			{
				auto Last = End(J);
				std::rotate(Rows_.begin() + I, Rows_.begin() + J, Rows_.begin() + Last);
				Select(I + Last - J);
			}
			else
			{
				std::rotate(Rows_.begin() + J, Rows_.begin() + I, Rows_.begin() + End(I));
				Select(J);
			}
		}

		void Select(std::optional<std::size_t> Index)
		{
			Updating_ = true;
			Index_ = Index;
			std::vector<std::wstring> Labels;
			for (const auto& B : Rows_)
				Labels.push_back((Categorized_ && !B.Category ? std::wstring(L"    ") : std::wstring{}) +
					(B.Caption.empty() ? (B.Category ? L"(category)" : L"(button)") : B.Caption));
			std::vector<std::wstring_view> Views(Labels.begin(), Labels.end());
			List_->SetItems(Views, Index);
			Remove_->Enabled = Index.has_value();
			AddItem_->Enabled = !Categorized_ || Index.has_value();
			Up_->Enabled = Index && Sibling(*Index, false).has_value();
			Down_->Enabled = Index && Sibling(*Index, true).has_value();
			Fields_->Display(Index ? &Rows_[*Index] : nullptr, Actions_);
			Updating_ = false;
		}

		TPropertyDialogRequest Request_;
		std::vector<TButtonEntryEdit> Rows_;
		std::vector<TMetadataChoice> Actions_;
		std::optional<std::size_t> Index_;
		std::optional<TPropertyDialogValue> Candidate_;
		TListBox* List_;
		TButtonEntryFields* Fields_;
		TLabel* Status_;
		bool Categorized_ = false;
		TButton *AddItem_, *Remove_, *Up_, *Down_, *Ok_, *Cancel_;
		bool Updating_ = false;
	};
} // namespace
