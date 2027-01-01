namespace
{
	std::vector<std::string> BandIds(const TFormClassCatalog& Catalog, const TFormDocument& Document, const TFormNode& Bar)
	{
		std::vector<std::string> Bands;
		for (const auto& Id : Bar.Components)
		{
			const auto& Child = Node(Document, Id);
			if (!Child.Opaque && Detail::RequireEditingClass(Catalog, Child, "edit bands").IsA(TCoolBand::StaticIdentity()))
				Bands.push_back(Id);
		}
		return Bands;
	}

	TCoolBandEdits ReadBands(const TFormDocument& Document, const std::vector<std::string>& Bands)
	{
		std::vector<TCoolBandEdit> Rows;
		for (const auto& Id : Bands)
		{
			const auto& N = Node(Document, Id);
			const auto Get = [&](std::string_view Key)
			{
				return Value(N, TCoolBand::StaticClass(), Key);
			};
			TCoolBandEdit B;
			B.Id = Id;
			B.Control = std::get<TDocumentReference>(Get("Control")).Id.value_or("");
			B.Text = Wide(std::get<std::string>(Get("Text")));
			B.Width = static_cast<int>(std::get<std::int64_t>(Get("Width")));
			B.MinWidth = static_cast<int>(std::get<std::int64_t>(Get("MinWidth")));
			B.MinHeight = static_cast<int>(std::get<std::int64_t>(Get("MinHeight")));
			B.ImageIndex = static_cast<int>(std::get<std::int64_t>(Get("ImageIndex")));
			B.Break = std::get<bool>(Get("Break"));
			B.FixedSize = std::get<bool>(Get("FixedSize"));
			B.Visible = std::get<bool>(Get("Visible"));
			B.Bitmap = std::get<TImageCollection>(Get("Bitmap"));
			B.BackgroundColor = std::get<TColorValue>(Get("BackgroundColor"));
			Rows.push_back(std::move(B));
		}
		return TCoolBandEdits(Rows);
	}

	void ApplyBands(const TFormClassCatalog& Catalog, TDocumentEdit& Edit, const std::string& Bar, const TCoolBandEdits& Rows)
	{
		const auto Original = BandIds(Catalog, Edit.GetDocument(), Node(Edit.GetDocument(), Bar));
		for (const auto& Id : Original)
		{
			if (std::ranges::find(Rows.GetValues(), Id, &TCoolBandEdit::Id) == Rows.GetValues().end())
				Edit.Delete(std::array<std::string_view, 1>{ Id });
		}
		std::size_t Index = 0;
		for (const auto& B : Rows.GetValues())
		{
			const auto& Children = Node(Edit.GetDocument(), Bar).Components;
			while (Index < Children.size() && std::ranges::find(Original, Children[Index]) == Original.end())
				++Index;
			const std::array Patch{ TFormProperty("Control", B.Control.empty() ? TDocumentReference{} : TDocumentReference(B.Control)),
				TFormProperty("Text", Utf8(B.Text)), TFormProperty("Width", std::int64_t{ B.Width }),
				TFormProperty("MinWidth", std::int64_t{ B.MinWidth }), TFormProperty("MinHeight", std::int64_t{ B.MinHeight }),
				TFormProperty("Break", B.Break), TFormProperty("FixedSize", B.FixedSize), TFormProperty("Visible", B.Visible),
				TFormProperty("ImageIndex", std::int64_t{ B.ImageIndex }), TFormProperty("Bitmap", B.Bitmap),
				TFormProperty("BackgroundColor", B.BackgroundColor) };
			if (B.Id.empty())
				Edit.Insert("TCoolBand", Bar, {}, "Band", true, Patch, Index);
			else
			{
				if (std::ranges::find(Original, B.Id) == Original.end())
					throw std::invalid_argument("The band collection changed.");
				Edit.SetProperties(B.Id, Patch);
				Edit.MoveOwner(B.Id, Bar, Index);
			}
			++Index;
		}
	}

	class TBandFields final : public TPropertyGrid
	{
	public:
		using TPropertyGrid::TPropertyGrid;

		void Display(TCoolBandEdit* Band, const std::vector<TMetadataChoice>& Controls)
		{
			Band_ = Band;
			std::vector<TPropertyGridRow> Properties;
			const auto Add = [&](std::string_view Key, std::wstring Text) -> TPropertyGridRow&
			{
				auto& R = Properties.emplace_back();
				R.Key = Key;
				R.Name = Wide(Key);
				R.Value = std::move(Text);
				return R;
			};
			if (Band)
			{
				auto& Ref = Add("Control", L"");
				Ref.Editor = TPropertyEditorKind::Choice;
				Ref.Choices = Controls;
				for (const auto& C : Controls)
					if (C.Token == Wide(Band->Control))
						Ref.Value = C.Label;
				Add("Text", Band->Text);
				Add("Width", std::to_wstring(Band->Width));
				Add("MinWidth", std::to_wstring(Band->MinWidth));
				Add("MinHeight", std::to_wstring(Band->MinHeight));
				Add("ImageIndex", std::to_wstring(Band->ImageIndex));
				const auto Flag = [&](std::string_view Key, bool V)
				{
					auto& R = Add(Key, V ? L"True" : L"False");
					R.Editor = TPropertyEditorKind::Choice;
					R.Choices = { { L"False", L"False" }, { L"True", L"True" } };
				};
				Flag("Break", Band->Break);
				Flag("FixedSize", Band->FixedSize);
				Flag("Visible", Band->Visible);
				auto& R = Add("BackgroundColor", MetadataValueText(TMetadataValue{ Band->BackgroundColor }));
				R.Editor = TPropertyEditorKind::Dialog;
				R.DialogValue = Band->BackgroundColor;
				auto& Bitmap = Add("Bitmap", Band->Bitmap.GetCount() ? L"Picture" : L"(none)");
				Bitmap.Editor = TPropertyEditorKind::Dialog;
				auto O = PictureOptions();
				Bitmap.DialogValue = TImageListEditValue(O.SourceSize, O.DisplaySize, O.Depth, O.Images);
			}
			Rows = Properties;
		}

	protected:
		TImageListDialogOptions PictureOptions() const
		{
			TImageListDialogOptions O;
			O.Images = Band_->Bitmap;
			O.CanonicalPicture = true;
			O.ProfileEditable = true;
			if (O.Images.GetCount())
			{
				const auto& E = O.Images.GetAsset(0).GetVariant(0);
				O.SourceSize = { E.GetWidth(), E.GetHeight() };
				O.DisplaySize = { E.GetWidth(), E.GetHeight() };
			}
			return O;
		}

		TPropertyDialogResult EditDialog(const TPropertyDialogRequest& Request) override
		{
			auto Prepared = Request;
			if (Request.Key == "Bitmap")
				Prepared.ImageOptions = PictureOptions();
			return TPropertyGrid::EditDialog(Prepared);
		}

		TPropertyAcceptResult AcceptValue(const TPropertyGridEdit& Edit) override
		{
			auto Next = *Band_;
			const auto& K = Edit.Key;
			if (K == "Control")
				Next.Control = Utf8(Edit.Text);
			else if (K == "Text")
				Next.Text = Edit.Text;
			else if (K == "Break")
				Next.Break = Edit.Text == L"True";
			else if (K == "FixedSize")
				Next.FixedSize = Edit.Text == L"True";
			else if (K == "Visible")
				Next.Visible = Edit.Text == L"True";
			else if (K == "Bitmap")
				Next.Bitmap = std::get<TImageListEditValue>(*Edit.DialogValue).Images;
			else if (K == "BackgroundColor")
				Next.BackgroundColor = std::get<TColorValue>(*Edit.DialogValue);
			else
			{
				int V;
				const auto Text = Utf8(Edit.Text);
				const auto [End, Error] = std::from_chars(Text.data(), Text.data() + Text.size(), V);
				if (Error != std::errc{} || End != Text.data() + Text.size() || V < (K == "ImageIndex" ? -1 : 0))
					return { false, L"Enter a nonnegative integer, or -1 for no image." };
				if (K == "Width")
					Next.Width = V;
				if (K == "MinWidth")
					Next.MinWidth = V;
				if (K == "MinHeight")
					Next.MinHeight = V;
				if (K == "ImageIndex")
					Next.ImageIndex = V;
			}
			const auto R = TPropertyGrid::AcceptValue(Edit);
			if (R.Accepted)
				*Band_ = std::move(Next);
			return R;
		}

	private:
		TCoolBandEdit* Band_ = nullptr;
	};

	class TBandsEditor final : public TForm
	{
	public:
		TBandsEditor(TConstructionKey Key, const TPropertyDialogRequest& Request, const TFormDocument& Doc, const std::string& Bar)
			: TForm(Key)
			, Request_(Request)
		{
			Caption = L"Bands Editor - " + Request.Title;
			SetGeometry(TFormGeometry{ { 0, 0 }, { 594, 366 } });
			const auto& Source = std::get<TCoolBandEdits>(*Request.DialogValue);
			Rows_.assign(Source.GetValues().begin(), Source.GetValues().end());
			Controls_.emplace_back(L"(none)", L"");
			for (const auto& Child : Doc.GetData().Nodes)
			{
				if (!Child.Opaque && Child.Parent.Id == Bar)
					Controls_.emplace_back(Wide(Child.Name), Wide(Child.Id));
			}
			List_ = &Create<TListBox>();
			List_->SetName("Bands");
			List_->Parent = this;
			List_->SetGeometry(TChildGeometry{ { 10, 10 }, 170, 244 });
			Fields_ = &Create<TBandFields>();
			Fields_->Parent = this;
			Fields_->SetGeometry(TChildGeometry{ { 188, 10 }, 394, 280 });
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
			AddButton(L"Add", 10, 260,
				[this]
				{
					Rows_.emplace_back();
					Select(Rows_.size() - 1);
				});
			Remove_ = &AddButton(L"Remove", 98, 260,
				[this]
				{
					Rows_.erase(Rows_.begin() + *Index_);
					Select(Rows_.empty() ? std::nullopt : std::optional{ std::min(*Index_, Rows_.size() - 1) });
				});
			Up_ = &AddButton(L"Move up", 10, 292,
				[this]
				{
					Move(*Index_ - 1);
				});
			Down_ = &AddButton(L"Move down", 98, 292,
				[this]
				{
					Move(*Index_ + 1);
				});
			Status_ = &Create<TLabel>();
			Status_->Parent = this;
			Status_->SetGeometry(TChildGeometry{ { 188, 297 }, 394, 23 });
			Ok_ = &AddButton(L"OK", 406, 330,
				[this]
				{
					if (!Request_.Current())
					{
						FinishModal(TModalResult::Aborted);
						return;
					}
					Candidate_.emplace(TCoolBandEdits(Rows_));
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
		TButton& AddButton(std::wstring_view Caption, int X, int Y, F Action)
		{
			auto& Button = Create<TButton>();
			Button.SetParent(this);
			Button.SetCaption(std::wstring(Caption));
			Button.SetName(Caption == L"Move up" ? "MoveUp" : Caption == L"Move down" ? "MoveDown" : Utf8(Caption));
			Button.SetGeometry(TChildGeometry{ { X, Y }, 82, 26 });
			Button.GetOnClick().BindRuntime(*this,
				[this, Action](TComponent&)
				{
					if (Fields_->AcceptEdit())
						Action();
				});
			return Button;
		}

		void Move(std::size_t To)
		{
			std::swap(Rows_[*Index_], Rows_[To]);
			Select(To);
		}

		void Select(std::optional<std::size_t> Index)
		{
			Updating_ = true;
			Index_ = Index;
			std::vector<std::wstring> Labels;
			for (const auto& B : Rows_)
				Labels.push_back(B.Text.empty() ? L"Band " + std::to_wstring(Labels.size() + 1) : B.Text);
			std::vector<std::wstring_view> Views(Labels.begin(), Labels.end());
			List_->SetItems(Views, Index);
			Remove_->Enabled = Index.has_value();
			Up_->Enabled = Index && *Index != 0;
			Down_->Enabled = Index && *Index + 1 < Rows_.size();
			Fields_->Display(Index ? &Rows_[*Index] : nullptr, Controls_);
			Updating_ = false;
		}

		TPropertyDialogRequest Request_;
		std::vector<TCoolBandEdit> Rows_;
		std::vector<TMetadataChoice> Controls_;
		std::optional<std::size_t> Index_;
		std::optional<TPropertyDialogValue> Candidate_;
		TListBox* List_;
		TBandFields* Fields_;
		TLabel* Status_;
		TButton *Remove_, *Up_, *Down_, *Ok_, *Cancel_;
		bool Updating_ = false;
	};
}
