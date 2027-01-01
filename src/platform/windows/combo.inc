namespace Detail
{

	bool TComboDropDown::Notify(TWinControl& Owner, UINT Code)
	{
		if (Code == CBN_DROPDOWN)
		{
			if (Window != Owner.GetHandle())
			{
				Window = Owner.GetHandle();
				Accepted = false;
				ApplicationCallback(
					[&]
					{
						DropDown.Invoke();
					});
			}
			return true;
		}
		if (Window && Window == Owner.GetHandle())
		{
			if (Code == CBN_SELENDOK || Code == CBN_SELENDCANCEL)
				Accepted = Code == CBN_SELENDOK;
			if (Code == CBN_CLOSEUP)
			{
				Window = nullptr;
				ApplicationCallback(
					[&]
					{
						CloseUp.Invoke(Accepted);
					});
				return true;
			}
		}
		return false;
	}

	void TComboDropDown::Show(TWinControl& Owner, HWND Combo, bool Value)
	{
		if (Value && Owner.GetMode() == TCreationMode::Design)
			throw std::logic_error("Design combo cannot open its native popup.");
		if (Value && !Combo)
			throw std::logic_error("Combo popup requires a realized control.");
		if (!Combo)
			return;
		// The opening notification runs before the list becomes visible.
		if (Window == Owner.GetHandle() && !SendMessageW(Combo, CB_GETDROPPEDSTATE, 0, 0))
		{
			if (!Value && !PostMessageW(Combo, CB_SHOWDROPDOWN, FALSE, 0))
				NativeError("Close opening combo");
			return;
		}
		SendMessageW(Combo, CB_SHOWDROPDOWN, Value, 0);
	}

	void SetComboWidth(HWND Combo, int LogicalWidth, TDpi Dpi)
	{
		// A zero CB_SETDROPPEDWIDTH leaves the previous request in place. The native minimum is the field width.
		const int Pixels = LogicalWidth ? LogicalToPixels(TLogicalSize{ LogicalWidth, 0 }, Dpi).Width : 1;
		if (SendMessageW(Combo, CB_SETDROPPEDWIDTH, Pixels, 0) == CB_ERR)
			NativeError("Set combo drop-down width");
	}

	void ValidateComboOption(std::int64_t Value, int Minimum, int Maximum)
	{
		if (Value < Minimum || Value > Maximum)
			throw std::invalid_argument("Combo option outside its supported range.");
	}

	template<class C, auto Get, auto Set, auto Field, auto Project, int Minimum, int Maximum>
	TPropertyDescriptor ComboOption(std::string_view Name, std::wstring_view Description)
	{
		return MakeProperty<C, std::int64_t, Get, Set>(
			Name, nullptr, TPropertyRole::PersistentValue,
			[](const TPropertyValue& Value)
			{
				ValidateComboOption(std::get<std::int64_t>(Value), Minimum, Maximum);
			},
			Description, {},
			[](TComponent& Owner, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values) -> std::unique_ptr<TPreparedPropertyWrite>
			{
				auto& Combo = DescriptorReceiver<C>(Owner);
				return std::make_unique<TPreparedStoredField<int, Project>>(
					Combo, Combo.*Field, static_cast<int>(std::get<std::int64_t>(Values.front())));
			})
			.WithCategory(TPropertyCategory::Behavior);
	}

	struct TComboState
	{
		HWND List = nullptr;
		int DropHeight = 160, DropCount = 8;
		bool AutoComplete = true;
		int AutoCompleteDelay = 500;
		ULONGLONG LastCharacter = 0;
		std::wstring Prefix;
		bool Sizing = false, RestoreSelection = false;
		TComboDropDownSizing DropSizing = TComboDropDownSizing::Rows;
		TStringList Items, NativeItems;
		std::optional<std::size_t> Selected;
		bool RowsReady = false;
		TComboAccessibleState Accessibility;

		explicit TComboState(TComboBox& C)
		{
			Accessibility.Parts.reserve(3);
			for (unsigned I = 0; I < 3; ++I)
				Accessibility.Parts.push_back(TAccessibilityAccess::NewPartId(C));
		}
	};

	std::optional<std::vector<TAccessiblePartId>> TCollectionAccess::PrepareComboParts(TComboBox& C, const TStringList& Items)
	{
		if (C.Combo_->Items == Items)
			return {};
		std::vector<TAccessiblePartId> Parts;
		Parts.reserve(Items.GetCount() + 3);
		const auto& Previous = C.Combo_->Accessibility.Parts;
		Parts.insert(Parts.end(), Previous.begin(), Previous.begin() + 3);
		for (std::size_t I = 0; I < Items.GetCount(); ++I)
			Parts.push_back(TAccessibilityAccess::NewPartId(C));
		return Parts;
	}

	void TCollectionAccess::ComboCurrentChanging(TComboBox& C)
	{
		auto& A = C.Combo_->Accessibility;
		if (A.CurrentRevision == UINT64_MAX)
			throw std::overflow_error("Accessible Combo current revision exhausted.");
		if (const auto Current = C.Widget_->Selected)
			TNativeAccessibilityAccess::RetireChildSource(C, A.Parts[*Current + 3]);
		++A.CurrentRevision;
	}

	namespace
	{
		class TComboSizingPresentation final : public TMetadataPropertyProvider
		{
			std::wstring Label;

		public:
			explicit TComboSizingPresentation(std::wstring_view Value)
				: Label(Value)
			{
			}

		private:
			TMetadataEditorContext DoPrepare(const TMetadataPresentationSource&, const TPropertyDescriptor&) const override
			{
				return Detail::FrameworkCallback(
					[&]
					{
						TMetadataEditorContext Context;
						Context.DisplayName = Label;
						return Context;
					});
			}

			TMetadataPatchResult DoConvert(const TPropertyDescriptor&, const TPropertyDialogValue&) const override
			{
				return Detail::FrameworkCallback(
					[]() -> TMetadataPatchResult
					{
						return { {}, L"Drop-down sizing properties use their scalar editor.", {} };
					});
			}
		};

		constexpr std::array<std::string_view, 7> ComboMembers{ "Style", "Items", "SelectedIndex", "Caption", "DropDownHeight", "DropDownCount",
			"DropDownSizing" };

		bool ComboProjects(TComboDropDownSizing Sizing, bool Content, bool Recreate, bool Height, bool Count)
		{
			return Content || Recreate || (Sizing == TComboDropDownSizing::Height ? Height : Count);
		}

		void ValidateComboData(std::span<const TPropertyValue> Values)
		{
			const auto Style = std::get<std::int64_t>(Values[0]), Index = std::get<std::int64_t>(Values[2]);
			const auto& Items = std::get<TStringList>(Values[1]);
			const auto& Caption = std::get<std::wstring>(Values[3]);
			const auto Height = std::get<std::int64_t>(Values[4]), Count = std::get<std::int64_t>(Values[5]);
			const auto Sizing = std::get<std::int64_t>(Values[6]);
			if (Style < 0 || Style > 1 || Index < -1 || (Index >= 0 && static_cast<std::uint64_t>(Index) >= Items.GetCount()) || Height < 1 ||
				Height > 32767 || Count < 1 || Count > 4096 || Sizing < 0 || Sizing > 1)
				throw std::invalid_argument("Combo configuration has an invalid style, collection, position or extent.");
			ValidateListItems(Items.GetValues());
			ValidateWidgetText(Caption);
			if ((Index >= 0 && Caption != Items.GetItem(static_cast<std::size_t>(Index))) || (Style == 0 && Index == -1 && !Caption.empty()))
				throw std::invalid_argument("Combo Caption must represent its exact configured selection.");
		}

		bool KeepComboDraft(TComboBoxStyle Style, std::optional<std::size_t> Index, std::wstring_view Caption, const TComboBox& C)
		{
			return Style == TComboBoxStyle::DropDown && !Index && Caption == C.GetCaption();
		}

		void PrepareComboPatch(std::span<const TPropertyValue> Old, std::span<TPropertyValue> Values, std::span<const std::string_view> Supplied)
		{
			const auto Has = [&](std::string_view Key)
			{
				return std::find(Supplied.begin(), Supplied.end(), Key) != Supplied.end();
			};
			if (Has("Items") && !Has("SelectedIndex") && !Has("Caption") && std::get<TStringList>(Values[1]) != std::get<TStringList>(Old[1]))
			{
				Values[2] = std::int64_t{ -1 };
				if (static_cast<TComboBoxStyle>(std::get<std::int64_t>(Values[0])) == TComboBoxStyle::DropDownList)
					Values[3] = std::wstring{};
			}
			else if (Has("SelectedIndex") && !Has("Caption"))
			{
				const auto Index = std::get<std::int64_t>(Values[2]);
				const auto& Items = std::get<TStringList>(Values[1]);
				if (Index < -1 || (Index >= 0 && static_cast<std::uint64_t>(Index) >= Items.GetCount()))
					throw std::out_of_range("Combo selection is outside its items.");
				const auto Text = Index >= 0 ? Items.GetItem(static_cast<std::size_t>(Index)) : std::wstring_view{};
				const TPropertyValue Caption(std::in_place_type<std::wstring>, Text.data(), Text.size());
				Values[3] = Caption;
			}
			else if (Has("Caption") && !Has("SelectedIndex") && std::get<std::int64_t>(Values[0]) == 1)
				Values[2] = std::int64_t{ -1 };
		}
	}

	void TCollectionAccess::ComboPatch(TComboBox& C, std::span<const TPropertyAssignment> Patch, bool Populate)
	{
		const auto Selected = C.GetSelectedIndex();
		const std::array<TPropertyValue, 7> Current{ static_cast<std::int64_t>(C.GetStyle()), C.GetItems(),
			Selected ? static_cast<std::int64_t>(*Selected) : std::int64_t{ -1 }, std::wstring(C.GetCaption()),
			static_cast<std::int64_t>(C.GetDropDownHeight()), static_cast<std::int64_t>(C.GetDropDownCount()),
			static_cast<std::int64_t>(C.GetDropDownSizing()) };
		auto Next = Current;
		std::vector<std::string_view> Supplied;
		for (const auto& Assignment : Patch)
		{
			const auto Member = std::ranges::find(ComboMembers, Assignment.Name);
			Next.at(Member - ComboMembers.begin()) = Assignment.Value;
			Supplied.push_back(Assignment.Name);
		}
		PrepareComboPatch(Current, Next, Supplied);
		const auto Index = std::get<std::int64_t>(Next[2]);
		ApplyComboData(C, static_cast<TComboBoxStyle>(std::get<std::int64_t>(Next[0])), std::get<TStringList>(Next[1]),
			Index < 0 ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(Index)), std::get<std::wstring>(Next[3]),
			static_cast<int>(std::get<std::int64_t>(Next[4])), static_cast<int>(std::get<std::int64_t>(Next[5])),
			static_cast<TComboDropDownSizing>(std::get<std::int64_t>(Next[6])), Populate);
	}

	void TCollectionAccess::ComboCaption(TComboBox& C, std::wstring_view Caption)
	{
		const TPropertyValue Value(std::in_place_type<std::wstring>, Caption.data(), Caption.size());
		const std::array<TPropertyAssignment, 1> Patch{ { { "Caption", Value } } };
		ComboPatch(C, Patch, true);
	}

	struct TCollectionAccess::TComboWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TComboBox> Target;
		std::shared_ptr<TWidgetState> State;
		std::uint64_t Generation, CurrentRevision;
		HWND Window;
		TStringList Items;
		std::optional<std::size_t> Index, PreviousIndex;
		TComboBoxStyle Style;
		int DropHeight, DropCount;
		TComboDropDownSizing DropSizing;
		bool Content, ItemsChanged, Recreate, DropChanged, CountChanged, Projects, ReplaceInput;
		std::wstring Caption, Draft, PreviousDraft;
		TTextSelection PreviousSelection;
		bool Composing, Limited, OperationLimited, CompositionLimited, CompositionChanged;
		std::optional<std::vector<TAccessiblePartId>> Parts;

		TComboWrite(TComboBox& C, std::span<const TPropertyValue> V)
			: Target(C)
			, State(C.Widget_)
			, Generation(State->Generation)
			, CurrentRevision(C.Combo_->Accessibility.CurrentRevision)
			, Window(C.Handle_)
			, Items(std::get<TStringList>(V[1]))
			, Index(std::get<std::int64_t>(V[2]) < 0 ? std::nullopt
													 : std::optional<std::size_t>(static_cast<std::size_t>(std::get<std::int64_t>(V[2]))))
			, PreviousIndex(State->Selected)
			, Style(static_cast<TComboBoxStyle>(std::get<std::int64_t>(V[0])))
			, DropHeight(static_cast<int>(std::get<std::int64_t>(V[4])))
			, DropCount(static_cast<int>(std::get<std::int64_t>(V[5])))
			, DropSizing(static_cast<TComboDropDownSizing>(std::get<std::int64_t>(V[6])))
			, Content(C.Combo_->Items != Items || C.Combo_->Selected != Index || C.Caption_ != std::get<std::wstring>(V[3]))
			, ItemsChanged(C.Combo_->Items != Items)
			, Recreate(C.Style_ != Style || C.Combo_->DropSizing != DropSizing)
			, DropChanged(C.Combo_->DropHeight != DropHeight)
			, CountChanged(C.Combo_->DropCount != DropCount)
			, Projects(ComboProjects(DropSizing, Content, Recreate, DropChanged, CountChanged))
			, ReplaceInput(Content && !(ItemsChanged && KeepComboDraft(Style, Index, std::get<std::wstring>(V[3]), C)))
			, Caption(std::get<std::wstring>(V[3]))
			, Draft(ReplaceInput ? Caption : State->Draft)
			, PreviousDraft(State->Draft)
			, PreviousSelection(Projects && State->Editor ? TWidgetAccess::NativeSelection(State, State->Editor) : State->Selection)
			, Composing(State->Composing)
			, Limited(State->Limited)
			, OperationLimited(State->OperationLimited)
			, CompositionLimited(State->CompositionLimited)
			, CompositionChanged(State->CompositionChanged)
		{
			if (Generation == UINT64_MAX)
				throw std::overflow_error("Widget generation exhausted.");
			ValidateComboData(V);
			Parts = PrepareComboParts(C, Items);
			if ((Parts || (Content && (State->Selected != Index || State->Draft != Draft))) && C.Combo_->Accessibility.CurrentRevision == UINT64_MAX)
				throw std::overflow_error("Accessible Combo current revision exhausted.");
			if (C.Style_ != Style && Style == TComboBoxStyle::DropDownList && !Content &&
				(TWidgetAccess::Status(*State) != TTextEditStatus::Ready ||
					(State->Selected ? State->Draft != Items.GetItem(*State->Selected) : !State->Draft.empty())))
				throw std::invalid_argument("List style cannot retain this provisional combo input.");
		}

		bool IsCurrent() const override
		{
			auto* C = Target.Get();
			if (!C || C->Widget_ != State || State->Generation != Generation || C->Handle_ != Window ||
				C->Combo_->Accessibility.CurrentRevision != CurrentRevision)
				return false;
			const auto Selection = Projects && State->Editor ? TWidgetAccess::NativeSelection(State, State->Editor) : State->Selection;
			return Target && State->Generation == Generation && C->Combo_->Accessibility.CurrentRevision == CurrentRevision &&
				State->Draft == PreviousDraft && State->Selected == PreviousIndex && Selection == PreviousSelection &&
				State->Composing == Composing && State->Limited == Limited && State->OperationLimited == OperationLimited &&
				State->CompositionLimited == CompositionLimited && State->CompositionChanged == CompositionChanged;
		}

		void Publish() noexcept override
		{
			auto& C = *Target.Get();
			++State->Generation;
			PublishComboData(C, Style, Items, Index, Caption, Draft, DropHeight, DropCount, DropSizing, ReplaceInput, Parts);
		}

		void Complete() override
		{
			if (!Projects)
				return;
			auto& C = *Target.Get();
			TWidgetMutation Mutation(State);
			const auto PublishedGeneration = State->Generation;
			try
			{
				if (Window)
				{
					SendMessageW(Window, CB_SHOWDROPDOWN, FALSE, 0);
					TWidgetAccess::Require(State, PublishedGeneration, Window);
				}
				TWidgetSuppression Suppress(State);
				if (Window && Recreate)
				{
					if (!ReplaceInput)
						State->Selection = PreviousSelection;
					State->SkipSelectionCapture = true;

					struct TCapture
					{
						TWidgetState& State;

						~TCapture()
						{
							State.SkipSelectionCapture = false;
						}
					} Capture{ *State };

					TControlAccess::RecreateHandle(C,
						[&]
						{
							Mutation.Require(C.IsConstructionComplete());
							C.CheckMutable();
						});
				}
				else if (Window)
				{
					TWidgetAccess::Purge(State, Window, PublishedGeneration);
					if (State->Editor)
						TWidgetAccess::Purge(State, State->Editor, PublishedGeneration);
					if (State->Popup)
						TWidgetAccess::Purge(State, State->Popup, PublishedGeneration);
					Mutation.Require(C.IsConstructionComplete());
					C.CheckMutable();
					ProjectComboData(C, Content, ItemsChanged, DropChanged, CountChanged);
				}
			}
			catch (...)
			{
				if (!Mutation.Superseded)
					TWidgetAccess::RemoveInconsistent(State, State->Generation);
				throw;
			}
			TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> TCollectionAccess::PrepareComboWrite(
		TComponent& Target, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return std::make_unique<TComboWrite>(DescriptorReceiver<TComboBox>(Target), Values);
	}

	void TCollectionAccess::PublishComboData(TComboBox& C, TComboBoxStyle Style, const TStringList& Items, std::optional<std::size_t> Index,
		std::wstring& Caption, std::wstring& Draft, int DropHeight, int DropCount, TComboDropDownSizing Sizing, bool Populate,
		std::optional<std::vector<TAccessiblePartId>>& Parts) noexcept
	{
		const auto S = C.Widget_;
		const bool ResetSelection = Populate || Parts || C.Combo_->Selected != Index;
		if (Parts || (ResetSelection && (S->Selected != Index || S->Draft != Draft)))
			ComboCurrentChanging(C);
		C.Style_ = Style;
		if (ResetSelection)
		{
			C.Combo_->Prefix.clear();
			S->Selected = Index;
		}
		C.Combo_->Items = Items;
		C.Combo_->Selected = Index;
		C.Combo_->DropHeight = DropHeight;
		C.Combo_->DropCount = DropCount;
		C.Combo_->DropSizing = Sizing;
		C.Caption_.swap(Caption);
		S->Items = Items;
		S->Draft.swap(Draft);
		if (Populate)
		{
			S->Selection = {};
			S->Composing = false;
			S->Limited = false;
			S->OperationLimited = false;
			S->CompositionLimited = false;
			S->CompositionChanged = false;
		}
		if (Parts)
		{
			C.Combo_->Accessibility.Parts.swap(*Parts);
			TNativeAccessibilityAccess::RetireMissingParts(C, C.Combo_->Accessibility.Parts);
		}
	}

	void TCollectionAccess::ProjectComboData(TComboBox& C, bool Content, bool ItemsChanged, bool DropChanged, bool CountChanged)
	{
		if (ItemsChanged || !C.Combo_->RowsReady || C.Combo_->NativeItems != C.Combo_->Items)
			ProjectCombo(C);
		else
		{
			if (Content)
			{
				if (C.Style_ == TComboBoxStyle::DropDown)
					ComboText(C);
				else
					SelectCombo(C);
			}
			if (DropChanged && C.Combo_->DropSizing == TComboDropDownSizing::Height)
				FitCombo(C);
			if (CountChanged && C.Combo_->DropSizing == TComboDropDownSizing::Rows)
				ProjectComboCount(C);
		}
	}

	void TCollectionAccess::ApplyComboData(TComboBox& C, TComboBoxStyle Style, const TStringList& Items, std::optional<std::size_t> Index,
		std::wstring_view Caption, int DropHeight, int DropCount, TComboDropDownSizing Sizing, bool Populate)
	{
		C.CheckMutable();
		const TPropertyValue Text(std::in_place_type<std::wstring>, Caption.data(), Caption.size());
		const std::array<TPropertyValue, 7> Values{ static_cast<std::int64_t>(Style), Items,
			Index ? static_cast<std::int64_t>(*Index) : std::int64_t{ -1 }, Text, static_cast<std::int64_t>(DropHeight),
			static_cast<std::int64_t>(DropCount), static_cast<std::int64_t>(Sizing) };
		ValidateComboData(Values);
		const auto S = C.Widget_;
		const bool ItemsChanged = C.Combo_->Items != Items;
		const bool Content = ItemsChanged || C.Combo_->Selected != Index || C.Caption_ != Caption;
		const bool StyleChanged = C.Style_ != Style, DropChanged = C.Combo_->DropHeight != DropHeight,
				   CountChanged = C.Combo_->DropCount != DropCount;
		const bool Recreate = StyleChanged || C.Combo_->DropSizing != Sizing;
		if (!Content && !Recreate && !DropChanged && !CountChanged && !Populate)
			return;
		if (StyleChanged && Style == TComboBoxStyle::DropDownList && !Content && !Populate &&
			(TWidgetAccess::Status(*S) != TTextEditStatus::Ready || (S->Selected ? S->Draft != Items.GetItem(*S->Selected) : !S->Draft.empty())))
			throw std::invalid_argument("List style cannot retain this provisional combo input.");
		const bool KeepDraft = !Populate && KeepComboDraft(Style, Index, Caption, C);
		const bool ReplaceInput = (Content || Populate) && !KeepDraft;
		std::wstring NewCaption(Caption), Draft(ReplaceInput ? Caption : std::wstring_view(S->Draft));
		auto Parts = PrepareComboParts(C, Items);
		const auto CurrentRevision = C.Combo_->Accessibility.CurrentRevision;
		if ((Parts || ((Content || Populate) && (S->Selected != Index || S->Draft != Draft))) &&
			C.Combo_->Accessibility.CurrentRevision == UINT64_MAX)
			throw std::overflow_error("Accessible Combo current revision exhausted.");
		if (!ComboProjects(Sizing, Content || Populate, Recreate, DropChanged, CountChanged))
		{
			TWidgetAccess::Advance(*S);
			PublishComboData(C, Style, Items, Index, NewCaption, Draft, DropHeight, DropCount, Sizing, false, Parts);
			return;
		}
		TAccessiblePublicationBatch Accessibility(C.GetContext());
		auto LayoutPlan = TLayoutAccess::PrepareChange(C);
		LayoutPlan.Install();
		const bool Realized = C.Handle_ != nullptr;
		TWidgetMutation Mutation(S);
		TWidgetAccess::Advance(*S);
		const auto Generation = S->Generation;
		const auto Window = C.Handle_;
		TLayoutAccess::ProjectChange(C,
			[&]
			{
				try
				{
					const auto Publish = [&]
					{
						if (C.Combo_->Accessibility.CurrentRevision != CurrentRevision)
							Mutation.Superseded = true;
						Mutation.Require(C.IsConstructionComplete());
						C.CheckMutable();
						PublishComboData(C, Style, Items, Index, NewCaption, Draft, DropHeight, DropCount, Sizing, ReplaceInput, Parts);
					};
					if (Realized)
					{
						SendMessageW(Window, CB_SHOWDROPDOWN, FALSE, 0);
						TWidgetAccess::Require(S, Generation, Window);
					}
					TWidgetSuppression Suppress(S);
					if (Realized && Recreate)
					{
						TControlAccess::RecreateHandle(C, Publish);
						return;
					}
					if (Realized)
					{
						TWidgetAccess::Purge(S, Window, Generation);
						if (S->Editor)
							TWidgetAccess::Purge(S, S->Editor, Generation);
						if (S->Popup)
							TWidgetAccess::Purge(S, S->Popup, Generation);
					}
					Publish();
					if (Realized)
						ProjectComboData(C, Content || Populate, ItemsChanged, DropChanged, CountChanged);
				}
				catch (...)
				{
					if (!Mutation.Superseded)
						TWidgetAccess::RemoveInconsistent(S, S->Generation);
					throw;
				}
			});
		TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
	}

	constexpr UINT_PTR ComboEditSubclassId = 0xDC4;

	void TCollectionAccess::SelectCombo(TComboBox& C)
	{
		const auto State = C.Widget_;
		const auto Window = C.Handle_;
		if (!Window)
			return;
		const auto Generation = State->Generation;
		TWidgetSuppression Suppress(State);
		try
		{
			TWidgetAccess::Purge(State, Window, Generation);
			if (State->Editor)
				TWidgetAccess::Purge(State, State->Editor, Generation);
			if (State->Popup)
				TWidgetAccess::Purge(State, State->Popup, Generation);
			SelectComboInput(C, State->Selected);
		}
		catch (...)
		{
			TWidgetAccess::RemoveInconsistent(State, Generation);
			throw;
		}
	}

	void TCollectionAccess::SelectComboInput(TComboBox& C, std::optional<std::size_t> Index)
	{
		const auto State = C.Widget_;
		const auto Window = C.Handle_;
		const auto Generation = State->Generation;
		TWidgetSuppression Suppress(State);
		WidgetFail(TWidgetFault::SelectRow);
		SendMessageW(Window, CB_SETCURSEL, Index ? static_cast<WPARAM>(*Index) : static_cast<WPARAM>(-1), 0);
		TWidgetAccess::Require(State, Generation, Window);
		TreeResult(SendMessageW(Window, CB_GETCURSEL, 0, 0) == (Index ? static_cast<LRESULT>(*Index) : CB_ERR), "Native combo selection differs.");
	}

	void TCollectionAccess::ComboText(TComboBox& C)
	{
		const auto State = C.Widget_;
		if (!C.Handle_)
			return;
		const std::wstring Draft(State->Draft);
		const auto Generation = State->Generation;
		TWidgetSuppression Suppress(State);
		try
		{
			SelectCombo(C);
			if (!SetWindowTextW(State->Editor, Draft.c_str()))
				NativeError("Combo edit text");
			TWidgetAccess::Require(State, Generation, State->Editor);
			TreeResult(TWidgetAccess::Read(State, State->Editor) == Draft, "Native combo draft differs.");
			SendMessageW(State->Editor, EM_SETSEL, 0, 0);
			TWidgetAccess::Require(State, Generation, State->Editor);
			State->Selection = {};
		}
		catch (...)
		{
			TWidgetAccess::RemoveInconsistent(State, Generation);
			throw;
		}
	}

	void TCollectionAccess::ProjectComboCount(TComboBox& C)
	{
		const auto State = C.Widget_;
		const auto Window = C.Handle_;
		const auto Generation = State->Generation;
		const auto Count = C.Combo_->DropCount;
		WidgetFail(TWidgetFault::ComboDropCount);
		const auto Applied = SendMessageW(Window, CB_SETMINVISIBLE, static_cast<WPARAM>(Count), 0);
		TWidgetAccess::Require(State, Generation, Window);
		TreeResult(Applied != FALSE, "Native combo drop-down row count failed.");
		const auto Actual = SendMessageW(Window, CB_GETMINVISIBLE, 0, 0);
		TWidgetAccess::Require(State, Generation, Window);
		TreeResult(Actual == Count, "Native combo drop-down row count differs.");
	}

	DWORD TCollectionAccess::ComboCreateStyle(const TComboBox& C)
	{
		return WS_VSCROLL | CBS_AUTOHSCROLL | (C.Style_ == TComboBoxStyle::DropDown ? CBS_DROPDOWN : CBS_DROPDOWNLIST) |
			(C.Combo_->DropSizing == TComboDropDownSizing::Height ? CBS_NOINTEGRALHEIGHT : 0);
	}

	void TCollectionAccess::ProjectCombo(TComboBox& C)
	{
		const auto S = C.Widget_;
		const auto Generation = S->Generation;
		const auto Window = C.Handle_;
		if (!Window)
			return;
		const auto Items = S->Items;
		const std::wstring Draft(S->Draft);
		const auto Selected = S->Selected;
		const auto Selection = S->Selection;
		const auto Session = C.Session_;
		C.Combo_->RowsReady = false;
		TWidgetSuppression Suppress(S);
		try
		{
			SendMessageW(Window, CB_SHOWDROPDOWN, FALSE, 0);
			TWidgetAccess::Purge(S, Window, Generation);
			if (S->Popup)
				TWidgetAccess::Purge(S, S->Popup, Generation);
			if (S->Editor)
				TWidgetAccess::Purge(S, S->Editor, Generation);
			TListUpdate Batch(C);
			TWidgetAccess::Require(S, Generation, Window);
			SendMessageW(Window, CB_RESETCONTENT, 0, 0);
			TWidgetAccess::Require(S, Generation, Window);
			ReserveListStorage(Window, CB_INITSTORAGE, Items);
			TWidgetAccess::Require(S, Generation, Window);
			for (std::size_t I = 0; I < Items.GetCount(); ++I)
			{
				WidgetFail(TWidgetFault::AddRow);
				const auto Result = SendMessageW(Window, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(Items.GetValues()[I].c_str()));
				TWidgetAccess::Require(S, Generation, Window);
				TreeResult(Result == static_cast<LRESULT>(I), "Native combo insertion failed.");
			}
			const auto Count = SendMessageW(Window, CB_GETCOUNT, 0, 0);
			TWidgetAccess::Require(S, Generation, Window);
			TreeResult(Count == static_cast<LRESULT>(Items.GetCount()), "Native combo item count differs.");
			C.Combo_->NativeItems = Items;
			C.Combo_->RowsReady = true;
			WidgetFail(TWidgetFault::SelectRow);
			const auto Index = Selected ? static_cast<WPARAM>(*Selected) : static_cast<WPARAM>(-1);
			SendMessageW(Window, CB_SETCURSEL, Index, 0);
			TWidgetAccess::Require(S, Generation, Window);
			TreeResult(
				SendMessageW(Window, CB_GETCURSEL, 0, 0) == (Selected ? static_cast<LRESULT>(*Selected) : CB_ERR), "Native combo selection differs.");
			if (S->Editor)
			{
				TComboBox::ProjectMaxLength(C);
				TWidgetAccess::Require(S, Generation, Window);
				if (!SetWindowTextW(S->Editor, Draft.c_str()))
					NativeError("Combo edit text");
				TWidgetAccess::Require(S, Generation, S->Editor);
				TreeResult(TWidgetAccess::Read(S, S->Editor) == Draft, "Native combo draft differs.");
			}
			FitCombo(C);
			if (C.Combo_->DropSizing == TComboDropDownSizing::Rows)
				ProjectComboCount(C);
			TWidgetAccess::Require(S, Generation, Window);
			if (S->Editor && !Session->RealizeDepth)
			{
				SendMessageW(S->Editor, EM_SETSEL, Selection.Start, Selection.End);
				TWidgetAccess::Require(S, Generation, Window);
			}
		}
		catch (...)
		{
			TWidgetAccess::RemoveInconsistent(S, Generation);
			throw;
		}
	}

	void TCollectionAccess::ComboCreated(TComboBox& C)
	{
		C.Combo_->RowsReady = false;
		C.Combo_->NativeItems = {};
		COMBOBOXINFO Info{ sizeof(Info) };
		if (!GetComboBoxInfo(C.Handle_, &Info))
			NativeError("GetComboBoxInfo");
		auto Editor = C.Style_ == TComboBoxStyle::DropDown ? std::make_shared<TNativeAccessibleOwnedWindow>(Info.hwndItem, true) : nullptr;
		auto Popup = std::make_shared<TNativeAccessibleOwnedWindow>(Info.hwndList, false);
		C.Combo_->Accessibility.Editor = std::move(Editor);
		C.Combo_->Accessibility.Popup = std::move(Popup);
		C.Combo_->List = Info.hwndList;
		C.Widget_->Popup = Info.hwndList;
		if (C.Style_ == TComboBoxStyle::DropDown)
		{
			C.Widget_->Editor = Info.hwndItem;
			if (!::Dcl::Detail::SetModalPublicationSubclass<ComboEditProcedure>(Info.hwndItem, ComboEditSubclassId, reinterpret_cast<DWORD_PTR>(&C)))
				NativeError("Combo edit association");
			TControlInputAccess::AddInputWindow(C, Info.hwndItem);
		}
		if (Info.hwndList != C.Handle_ && Info.hwndList != Info.hwndItem)
		{
			if (!::Dcl::Detail::SetModalPublicationSubclass<ComboEditProcedure>(Info.hwndList, ComboEditSubclassId, reinterpret_cast<DWORD_PTR>(&C)))
				NativeError("Combo list association");
			TControlInputAccess::AddInputWindow(C, Info.hwndList);
		}
		if (C.Design_)
			C.Design_->Projection.CreatedChildren(C, Info.hwndItem, Info.hwndList);
		C.Combo_->RestoreSelection = true;
		ProjectCombo(C);
	}

	void TCollectionAccess::ComboReleased(TComboBox& C)
	{
		const auto S = C.Widget_;
		if (!C.Handle_)
			return;
		const auto Window = C.Handle_;
		const auto Lifetime = TNativeAccessibilityAccess::WindowState(C);
		const auto Editor = C.Combo_->Accessibility.Editor, Popup = C.Combo_->Accessibility.Popup;
		const auto Current = [&]
		{
			return C.Handle_ == Window && TNativeAccessibilityAccess::WindowState(C) == Lifetime &&
				(!Lifetime || !Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire));
		};
		TWidgetSuppression Suppress(S);
		if (Editor)
		{
			TNativeAccessibilityAccess::DestroyingOwned(C, Editor);
			if (!Current())
				return;
			TNativeAccessibilityAccess::PresentOwned(C, Editor, false);
		}
		if (Popup)
		{
			TNativeAccessibilityAccess::DestroyingOwned(C, Popup);
			if (!Current())
				return;
			TNativeAccessibilityAccess::PresentOwned(C, Popup, false);
		}
		SendMessageW(C.Handle_, CB_SHOWDROPDOWN, FALSE, 0);
		if (S->Editor)
		{
			if (S->Self && !S->SkipSelectionCapture)
				S->Selection = TWidgetAccess::NativeSelection(S, S->Editor);
			TWidgetAccess::Advance(*S, true);
			TWidgetAccess::Purge(S, S->Editor, S->Generation, !S->Self);
			S->Editor = nullptr;
		}
		if (S->Popup)
		{
			TWidgetAccess::Advance(*S, true);
			TWidgetAccess::Purge(S, S->Popup, S->Generation, !S->Self);
			S->Popup = nullptr;
		}
		C.Combo_->List = nullptr;
		C.Combo_->RowsReady = false;
		C.Combo_->NativeItems = {};
	}

	void TCollectionAccess::ApplyComboBounds(TComboBox& C, TPixelBounds B, std::optional<TTextSelection> RetainedSelection)
	{
		const auto S = C.Combo_;
		if (S->Sizing || !C.Handle_)
			return;
		S->Sizing = true;

		struct TSizing
		{
			bool& Value;

			~TSizing()
			{
				Value = false;
			}
		} Guard{ S->Sizing };

		const auto W = C.Widget_;
		const auto Generation = W->Generation;
		const auto Window = C.Handle_;
		const bool PreviousBounds = C.ApplyingBounds_;
		C.ApplyingBounds_ = true;

		struct TBoundsWork
		{
			bool& Flag;
			bool Previous;

			~TBoundsWork()
			{
				Flag = Previous;
			}
		} BoundsWork{ C.ApplyingBounds_, PreviousBounds };

		TWidgetSuppression Suppress(W);
		try
		{
			const auto Selection = RetainedSelection     ? *RetainedSelection
				: W->Editor && !C.Session_->RealizeDepth ? TWidgetAccess::NativeSelection(W, W->Editor)
														 : W->Selection;
			RECT Closed{};
			if (!GetWindowRect(Window, &Closed))
				NativeError("Combo intrinsic closed height");
			TWidgetAccess::Require(W, Generation, Window);
			const auto DropPixels =
				S->DropSizing == TComboDropDownSizing::Height ? LogicalToPixels(TLogicalSize{ 0, S->DropHeight }, *C.GetWindowDpi()).Height : 0;
			const auto Extent = static_cast<std::int64_t>(Closed.bottom - Closed.top) + DropPixels;
			if (Extent > INT_MAX)
				throw std::out_of_range("Combo drop extent exceeds native range.");
			if (!SetWindowPos(Window, nullptr, B.Left, B.Top, B.Width, static_cast<int>(Extent), SWP_NOZORDER | SWP_NOACTIVATE))
				NativeError("Combo bounds");
			TWidgetAccess::Require(W, Generation, Window);
			TComboBox::ProjectDropDownWidth(C);
			TWidgetAccess::Require(W, Generation, Window);
			RECT Outer{};
			if (!GetWindowRect(Window, &Outer))
				NativeError("Combo closed metrics");
			RECT Actual{};
			if (!GetWindowRect(Window, &Actual))
				NativeError("Combo closed readback");
			SetLastError(0);
			if (!MapWindowPoints(HWND_DESKTOP, GetParent(Window), reinterpret_cast<POINT*>(&Actual), 2) && GetLastError())
				NativeError("Combo bounds mapping");
			TreeResult(Actual.left == B.Left && Actual.top == B.Top && Actual.right - Actual.left == B.Width && Actual.bottom > Actual.top,
				"Native combo position or width differs from configured Bounds.");
			TLayoutAccess::MeasuredCombo(C, { Actual.left, Actual.top, Actual.right - Actual.left, Actual.bottom - Actual.top });
			TWidgetAccess::Require(W, Generation, Window);
			if (W->Editor && !C.Session_->RealizeDepth)
			{
				SendMessageW(W->Editor, EM_SETSEL, Selection.Start, Selection.End);
				TWidgetAccess::Require(W, Generation, Window);
				TreeResult(TWidgetAccess::NativeSelection(W, W->Editor) == Selection, "Combo sizing changed edit selection.");
			}
		}
		catch (...)
		{
			TWidgetAccess::RemoveInconsistent(W, Generation);
			throw;
		}
	}

	void TCollectionAccess::Realized(TNativeSession& Session)
	{
		const bool Pending = std::any_of(Session.Widgets.begin(), Session.Widgets.end(),
			[](const auto& Weak)
			{
				const auto State = Weak.lock();
				if (!State)
					return false;
				auto* Control = State->Self.Get();
				if (!Control || !Control->Handle_)
					return false;
				if (Control->Kind_ == TWinControl::TNativeKind::ComboBox)
					return static_cast<TComboBox&>(*Control).Combo_->RestoreSelection;
				return false;
			});
		if (!Pending)
			return;
		const auto Widgets = Session.Widgets;
		for (const auto& Weak : Widgets)
			if (auto W = Weak.lock())
				if (auto* C = W->Self.Get(); C && C->Handle_)
				{
					if (C->Kind_ != TWinControl::TNativeKind::ComboBox)
						continue;
					auto& Combo = static_cast<TComboBox&>(*C);
					if (!Combo.Combo_->RestoreSelection)
						continue;
					Combo.Combo_->RestoreSelection = false;
					if (W->Editor)
					{
						const auto Generation = W->Generation;
						TWidgetSuppression Suppress(W);
						SendMessageW(W->Editor, EM_SETSEL, W->Selection.Start, W->Selection.End);
						TWidgetAccess::Require(W, Generation, W->Editor);
					}
				}
	}

	void TCollectionAccess::FitCombo(TComboBox& C)
	{
		if (const auto Bounds = C.GetNativeBounds())
			ApplyComboBounds(C, *Bounds, std::nullopt);
	}

	void TCollectionAccess::InvalidateComboColors(TComboBox& C)
	{
		for (const auto Window : std::array{ C.Widget_->Editor, C.Widget_->Popup })
			if (Window && !InvalidateRect(Window, nullptr, FALSE))
				NativeError("Combo content-color invalidation");
	}

	void TCollectionAccess::NotifyCombo(TComboBox& C, UINT Code)
	{
		const auto S = C.Widget_;
		const auto Generation = S->Generation;
		const auto Window = C.Handle_;
		if (Code == static_cast<WORD>(CBN_ERRSPACE))
			throw std::runtime_error("Native combo ran out of buffer space.");
		if (Code == CBN_EDITCHANGE)
		{
			TWidgetAccess::Sample(C, true);
			return;
		}
		if (Code == CBN_KILLFOCUS || Code == CBN_SELCHANGE)
			C.Combo_->Prefix.clear();
		if (Code != CBN_SELCHANGE)
			return;
		const auto Index = SendMessageW(Window, CB_GETCURSEL, 0, 0);
		TWidgetAccess::Require(S, Generation, Window);
		if (Index < 0 || static_cast<std::size_t>(Index) >= S->Items.GetCount())
			throw std::runtime_error("Native combo selection is invalid.");
		const auto Selection = static_cast<std::size_t>(Index);
		PublishComboCurrent(C, Selection, std::wstring(S->Items.GetItem(Selection)), true);
	}

	void TCollectionAccess::PublishComboCurrent(
		TComboBox& C, std::size_t Selection, std::wstring Draft, bool NativeClick, TTextSelection EditSelection)
	{
		const TComponentRef<TComboBox> Self(C);
		const auto Window = C.Handle_;
		const auto Native = C.NativeGeneration_;
		const auto S = C.Widget_;
		const bool Changed = S->Selected != Selection;
		if (Changed || S->Draft != Draft)
			ComboCurrentChanging(C);
		S->Selected = Selection;
		S->Draft.swap(Draft);
		S->Selection = EditSelection;
		S->Limited = false;
		TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
		const auto InputRevision = C.Input_->Revision, InputEpoch = C.Input_->Epoch;
		const auto InputFocus = GetFocus();
		const auto Generation = S->Generation;
		if (Changed)
			C.SelectionChanged();
		if (Changed && Self)
			::Dcl::Detail::ApplicationCallback(
				[&]
				{
					C.OnSelectionChange_.Invoke();
				});
		if (NativeClick && Self && C.Input_->Revision == InputRevision && C.Input_->Epoch == InputEpoch && GetFocus() == InputFocus &&
			C.Widget_ == S && S->Generation == Generation && C.Handle_ == Window && C.NativeGeneration_ == Native)
			TControlInputAccess::Click(C);
	}

	LRESULT CALLBACK TCollectionAccess::ComboEditProcedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		auto& C = *reinterpret_cast<TComboBox*>(Data);
		const auto Session = C.Session_;
		const auto State = C.Widget_;
		const TComponentRef<TComboBox> Self(C);
		const bool InputLiveAtEntry = static_cast<bool>(Self);
		try
		{
			TDispatchScope Scope(C.GetContext());
			TAccessiblePublicationBatch Accessibility(C.GetContext());
			TFormAccess::TPresentationNotification Notification(C, Message);
			const auto& A = C.Combo_->Accessibility;
			const auto Owned = A.Editor && A.Editor->Window == Window ? A.Editor : A.Popup && A.Popup->Window == Window ? A.Popup : nullptr;
			if (Owned && Message == WM_GETOBJECT)
				if (const auto Result = TNativeAccessibilityAccess::Expose(C, Window, W, L))
					return *Result;
			if (Owned && Message == WM_KILLFOCUS)
				TNativeAccessibilityAccess::FocusLost(C);
			if (Owned && Message == WM_DESTROY)
			{
				TNativeAccessibilityAccess::DestroyingOwned(C, Owned);
				if (!Self || Owned->Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire))
					return 0;
				TNativeAccessibilityAccess::PresentOwned(C, Owned, false);
			}
			if (Owned && Owned == A.Popup && Message == WM_SHOWWINDOW)
				TNativeAccessibilityAccess::PresentOwned(C, Owned, W != 0);
			if (Owned && Owned == A.Popup && Message == WM_WINDOWPOSCHANGING)
			{
				const auto Flags = reinterpret_cast<const WINDOWPOS*>(L)->flags;
				if (Flags & SWP_HIDEWINDOW)
					TNativeAccessibilityAccess::PresentOwned(C, Owned, false);
				else if (Flags & SWP_SHOWWINDOW)
					TNativeAccessibilityAccess::PresentOwned(C, Owned, true);
			}
			if (!TFormAccess::PrepareInput(C, Window, Message, W, L))
				return 0;

			struct TMouseCookie
			{
				decltype(Self) Control;
				decltype(State) Widget;
				decltype(Owned) View;
				HWND Window;
				std::uint64_t Revision;
			};

			const TMouseCookie MouseCookie{ Self, State, Owned, Window, Owned ? Owned->Revision : 0 };
			const auto MouseCurrent = +[](const void* Value) -> bool
			{
				const auto& K = *static_cast<const TMouseCookie*>(Value);
				auto* Owner = K.Control.Get();
				return Owner && K.View && Owner->Widget_ == K.Widget && K.View->Window == K.Window &&
					(Owner->Combo_->Accessibility.Editor == K.View || Owner->Combo_->Accessibility.Popup == K.View) &&
					!K.View->Lifetime->DestroyNotificationCompleted.load(std::memory_order_acquire) && K.View->Revision == K.Revision;
			};
			const auto InputNative = C.NativeGeneration_;
			if (InputLiveAtEntry && TControlInputAccess::SharedPointer(C, Window, Message, W, L))
				return TRUE;
			if (InputLiveAtEntry && (!Self || C.NativeGeneration_ != InputNative))
				return 0;
			TControlInputFrame Input(C, Window, Message, W, L, &MouseCookie, MouseCurrent);
			if (InputLiveAtEntry && (!Self || C.NativeGeneration_ != InputNative))
				return 0;
			if (!Input.Before(W))
				return 0;
			std::optional<TPopupAccess::TRequest> Request;
			TNativeColorConsumer Colors(C);
			if (Message == WM_NCDESTROY)
			{
				TControlInputAccess::RemoveInputWindow(C, Window);
				::Dcl::Detail::RemoveModalPublicationSubclass<ComboEditProcedure>(Window, ComboEditSubclassId);
				if (State->Editor == Window)
					State->Editor = nullptr;
				if (State->Popup == Window)
					State->Popup = nullptr;
			}
			else if (WidgetUserInput(Message) && !InputActive(C))
				return 0;
			else if (TWidgetAccess::DispatchStale(*Session, Window, Message, W, L))
				return 0;
			else
			{
				LRESULT Result = 0;
				if (C.Design_ && C.Design_->Projection.Message(C, Window, Message, W, L, Result))
					return Result;
				if (C.GetMode() == TCreationMode::Design &&
					(WidgetUserInput(Message) || Message == WM_CONTEXTMENU || Message == EM_REPLACESEL || (Message >= WM_CUT && Message <= WM_UNDO) ||
						(Message >= WM_IME_STARTCOMPOSITION && Message <= WM_IME_KEYLAST)))
				{
					if (!C.Design_ || !(Message == WM_RBUTTONUP || Message == WM_NCRBUTTONUP || (Keyboard(Message) && (W == VK_APPS || W == VK_F10))))
						return 0;
				}
				if (Message == WM_CONTEXTMENU && Request.emplace().Message(C, Window, W, L))
					return 0;
				if ((Message == WM_CHAR && Window == State->Editor && CompleteComboCharacter(C, static_cast<wchar_t>(W))) ||
					TWidgetAccess::EditMessage(C, nullptr, Window, Message, W, L, Result))
				{
					Input.After();
					return Result;
				}
			}
			const auto Result = DefSubclassProc(Window, Message, W, L);
			if (Owned && Message == WM_NCDESTROY)
				TNativeAccessibilityAccess::DestroyedOwned(Owned);
			Notification.Complete();
			Input.After();
			return Result;
		}
		catch (...)
		{
			if (Self)
				TControlInputAccess::Retire(*Self.Get());
			if (TFormAccess::PresentationNotificationMessage(Message))
				TFormAccess::FailDpiTransition(C, std::current_exception());
			else
				Session->Report(std::current_exception());
			return 0;
		}
	}

	bool TCollectionAccess::NativePopupActive(const TForm& Form)
	{
		if (!Form.Handle_)
			return false;
		for (const auto& Weak : Form.Session_->Widgets)
			if (auto State = Weak.lock())
				if (auto* Control = State->Self.Get(); Control && Control->Kind_ == TWinControl::TNativeKind::ComboBox && Control->Handle_ &&
					GetAncestor(Control->Handle_, GA_ROOT) == Form.Handle_ && SendMessageW(Control->Handle_, CB_GETDROPPEDSTATE, 0, 0))
					return true;
		return false;
	}

	bool TCollectionAccess::PopupKey(TForm& Form, MSG& Message)
	{
		if (!Keyboard(Message.message))
			return false;
		for (const auto& Weak : Form.Session_->Widgets)
			if (auto S = Weak.lock())
			{
				auto* C = S->Self.Get();
				if (!C || C->Kind_ != TWinControl::TNativeKind::ComboBox || !C->Handle_)
					continue;
				if (GetAncestor(C->Handle_, GA_ROOT) != Form.Handle_)
					continue;
				if (Message.hwnd != C->Handle_ && Message.hwnd != S->Editor && Message.hwnd != S->Popup)
					continue;
				if (SendMessageW(C->Handle_, CB_GETDROPPEDSTATE, 0, 0))
				{
					TranslateMessage(&Message);
					DispatchMessageW(&Message);
					return true;
				}
			}
		return false;
	}

	const TComboAccessibleState& TComboAccessibilityAccess::State(const TComboBox& C)
	{
		C.GetContext().CheckThread();
		return C.Combo_->Accessibility;
	}

	void TComboAccessibilityAccess::SetValue(TComboBox& C, std::wstring_view Value)
	{
		const TComponentRef<TComboBox> Self(C);
		// SetText commits the configured value and suppresses CBN_EDITCHANGE during projection.
		// A client edit reports the draft change once the configured and native values agree.
		const bool Changed = C.GetEditText() != Value;
		C.SetText(Value);
		if (Self && Changed)
			TWidgetAccess::EditChanged(C);
	}

	bool TCollectionAccess::CompleteComboCharacter(TComboBox& C, wchar_t Key)
	{
		const auto State = C.Widget_;
		auto& Combo = *C.Combo_;
		if (!Combo.AutoComplete || State->Composing || State->Suppression || (Key < L' ' && Key != VK_BACK) || Key == 127)
			return false;

		std::wstring Prefix;
		if (State->Editor)
		{
			// Native Backspace already deletes the selected suffix or the preceding character.
			if (Key == VK_BACK)
				return false;
			const auto Caret = C.GetEditSelection();
			Prefix = State->Draft;
			Prefix.replace(Caret.Start, Caret.End - Caret.Start, 1, Key);
		}
		else
		{
			const auto Now = GetTickCount64();
			if (Now - Combo.LastCharacter >= static_cast<ULONGLONG>(Combo.AutoCompleteDelay))
				Combo.Prefix.clear();
			Combo.LastCharacter = Now;
			if (Key == VK_BACK)
			{
				if (!Combo.Prefix.empty())
				{
					const auto Size = Combo.Prefix.size();
					Combo.Prefix.resize(Size - (Size > 1 && IS_SURROGATE_PAIR(Combo.Prefix[Size - 2], Combo.Prefix.back()) ? 2 : 1));
				}
				return true;
			}
			Prefix = Combo.Prefix + Key;
		}

		const int Length = static_cast<int>(Prefix.size());
		for (std::size_t Index = 0; Index < State->Items.GetCount(); ++Index)
		{
			const auto Text = State->Items.GetItem(Index);
			if (Text.size() < Prefix.size() || CompareStringOrdinal(Text.data(), Length, Prefix.data(), Length, TRUE) != CSTR_EQUAL)
				continue;
			if (!State->Editor)
				Combo.Prefix = Prefix;
			SelectComboCurrent(C, Index, Prefix);
			return true;
		}
		return false;
	}

	void TComboAccessibilityAccess::SelectCurrent(TComboBox& C, std::size_t Index)
	{
		TDispatchScope Dispatch(C.GetContext());
		C.CheckMutable();
		TCollectionAccess::SelectComboCurrent(C, Index, {});
	}

	void TCollectionAccess::SelectComboCurrent(TComboBox& C, std::size_t Index, std::wstring_view Prefix)
	{
		const auto State = TWidgetAccess::State(C);
		if (Index >= State->Items.GetCount())
			throw std::out_of_range("Combo selection is outside its items.");
		const bool Changed = State->Selected != Index;
		const bool CompleteEdit = State->Editor && !Prefix.empty();
		if (!Changed && !CompleteEdit)
			return;
		std::wstring Draft(State->Items.GetItem(Index));
		TTextSelection Selection{};
		if (CompleteEdit)
		{
			Draft.replace(0, Prefix.size(), Prefix);
			Selection = { Prefix.size(), Draft.size() };
		}
		if (C.Combo_->Accessibility.CurrentRevision == UINT64_MAX)
			throw std::overflow_error("Accessible Combo current revision exhausted.");
		TAccessiblePublicationBatch Publication(C.GetContext());
		{
			TWidgetMutation Mutation(State);
			try
			{
				SelectComboInput(C, Index);
				if (CompleteEdit)
				{
					TWidgetSuppression Suppress(State);
					if (!SetWindowTextW(State->Editor, Draft.c_str()))
						NativeError("Combo completion text");
					Mutation.Require(C.IsConstructionComplete());
					SendMessageW(State->Editor, EM_SETSEL, Selection.Start, Selection.End);
				}
				else if (State->Editor)
					Selection = TWidgetAccess::NativeSelection(State, State->Editor, Draft);
				Mutation.Require(C.IsConstructionComplete());
			}
			catch (...)
			{
				if (!Mutation.Superseded)
					TWidgetAccess::RemoveInconsistent(State, State->Generation);
				throw;
			}
		}
		PublishComboCurrent(C, Index, std::move(Draft), Changed && !Prefix.empty(), Selection);
	}

	void TComboAccessibilityAccess::ScrollTop(TComboBox& C, int Index)
	{
		TDispatchScope Dispatch(C.GetContext());
		C.CheckMutable();
		const auto State = TWidgetAccess::State(C);
		const auto Window = C.GetHandle();
		const auto Generation = State->Generation;
		TAccessiblePublicationBatch Publication(C.GetContext());
		{
			TWidgetMutation Mutation(State);
			try
			{
				WidgetFail(TWidgetFault::ScrollTop);
				const auto Result = SendMessageW(Window, CB_SETTOPINDEX, Index, 0);
				TWidgetAccess::Require(State, Generation, Window);
				Mutation.Require(C.IsConstructionComplete());
				if (Result == CB_ERR)
					throw std::runtime_error("Native Combo scrolling failed.");
				const auto Actual = SendMessageW(Window, CB_GETTOPINDEX, 0, 0);
				TWidgetAccess::Require(State, Generation, Window);
				Mutation.Require(C.IsConstructionComplete());
				if (Actual != Index)
					throw std::runtime_error("Native Combo scroll position did not match.");
			}
			catch (...)
			{
				if (!Mutation.Superseded)
					TWidgetAccess::RemoveInconsistent(State, Generation);
				throw;
			}
		}
		TAccessibilityAccess::Changed(C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
	}
}

void TComboBox::ApplyNativeContentColors(const Detail::TNativeContentColors& View)
{
	const auto Mode = Detail::TNativeContentAccess::DeliveryMode(*this, View);
	if (!Detail::TNativeContentAccess::DeliveryCurrent(
			Detail::TNativeContentAccess::Current(*this, View), Mode, "Combo color delivery was superseded."))
		return;
	Detail::TCollectionAccess::InvalidateComboColors(*this);
}

void TComboBox::WriteLocalCaption(std::wstring_view Value)
{
	Detail::TCollectionAccess::ComboCaption(*this, Value);
}

TComboBox::TComboBox(TConstructionKey Key)
	: TWinControl(Key, TNativeKind::ComboBox, TConstructionModes::RuntimeAndDesign)
	, Combo_(std::make_shared<Detail::TComboState>(*this))
	, DropDown_(*this)
	, OnSelectionChange_(*this)
	, OnEditChange_(*this)
{
	Detail::TControlInputAccess::Route(*this, Detail::TControlClickRoute::Selection);
	SetGeometry(TChildGeometry{ { 0, 0 }, 80, std::nullopt });
}

TComboBox::~TComboBox() noexcept
{
	Detail::TCollectionAccess::Destroy(*this);
}

TComboBoxStyle TComboBox::GetStyle() const
{
	GetContext().CheckThread();
	return Style_;
}

void TComboBox::SetStyle(TComboBoxStyle Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const std::array<TPropertyAssignment, 1> Patch{ { { "Style", static_cast<std::int64_t>(Value) } } };
	Detail::TCollectionAccess::ComboPatch(*this, Patch, false);
}

TStringList TComboBox::GetItems() const
{
	GetContext().CheckThread();
	return Combo_->Items;
}

void TComboBox::SetItems(std::span<const std::wstring_view> Labels, std::optional<std::size_t> Selection)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Selection && *Selection >= Labels.size())
		throw std::out_of_range("Invalid combo selection.");
	Detail::ValidateListItems(Labels);
	const TStringList Items(Labels);
	const bool KeepText = !Selection && Style_ == TComboBoxStyle::DropDown;
	const auto FieldText = Selection ? Items.GetItem(*Selection) : KeepText ? GetCaption() : std::wstring_view{};
	Detail::TCollectionAccess::ApplyComboData(
		*this, Style_, Items, Selection, FieldText, GetDropDownHeight(), GetDropDownCount(), GetDropDownSizing(), !KeepText);
}

std::size_t TComboBox::GetItemCount() const
{
	return GetItems().GetCount();
}

std::wstring_view TComboBox::GetItem(std::size_t Index) const
{
	GetContext().CheckThread();
	return Combo_->Items.GetItem(Index);
}

std::optional<std::size_t> TComboBox::GetSelectedIndex() const
{
	GetContext().CheckThread();
	return Combo_->Selected;
}

std::optional<std::size_t> TComboBox::GetCurrentIndex() const
{
	return Detail::TWidgetAccess::State(*this)->Selected;
}

void TComboBox::SetSelectedIndex(std::optional<std::size_t> Index)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Index && *Index >= GetItemCount())
		throw std::out_of_range("Combo selection is outside its items.");
	const std::array<TPropertyAssignment, 1> Patch{ { { "SelectedIndex", Index ? static_cast<std::int64_t>(*Index) : std::int64_t{ -1 } } } };
	Detail::TCollectionAccess::ComboPatch(*this, Patch, true);
}

std::wstring_view TComboBox::GetText() const
{
	return GetCaption();
}

std::wstring TComboBox::GetEditText() const
{
	return Detail::TWidgetAccess::State(*this)->Draft;
}

void TComboBox::SetText(std::wstring_view Value)
{
	SetCaption(Value);
}

TTextEditStatus TComboBox::GetEditStatus() const
{
	return Detail::TWidgetAccess::Status(*Detail::TWidgetAccess::State(*this));
}

TTextSelection TComboBox::GetEditSelection() const
{
	TDispatchScope Scope(GetContext());
	if (Style_ != TComboBoxStyle::DropDown)
		throw std::logic_error("List combo has no text editor.");
	const auto S = Detail::TWidgetAccess::State(*this);
	if (S->Editor)
		S->Selection = Detail::TWidgetAccess::NativeSelection(S, S->Editor);
	return S->Selection;
}

void TComboBox::SetEditSelection(TTextSelection Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Style_ != TComboBoxStyle::DropDown)
		throw std::logic_error("List combo has no text editor.");
	const auto S = Detail::TWidgetAccess::State(*this);
	if (Value.Start > Value.End || Value.End > S->Draft.size())
		throw std::out_of_range("Combo edit selection is outside its text.");
	if (S->Editor)
	{
		const auto Generation = S->Generation;
		SendMessageW(S->Editor, EM_SETSEL, Value.Start, Value.End);
		Detail::TWidgetAccess::Require(S, Generation, S->Editor);
		Detail::TreeResult(Detail::TWidgetAccess::NativeSelection(S, S->Editor) == Value, "Combo edit selection differs.");
	}
	S->Selection = Value;
}

bool TComboBox::GetAutoComplete() const
{
	GetContext().CheckThread();
	return Combo_->AutoComplete;
}

void TComboBox::SetAutoComplete(bool Value)
{
	CheckMutable();
	if (Combo_->AutoComplete != Value)
	{
		Combo_->AutoComplete = Value;
		Combo_->Prefix.clear();
	}
}

int TComboBox::GetAutoCompleteDelay() const
{
	GetContext().CheckThread();
	return Combo_->AutoCompleteDelay;
}

void TComboBox::SetAutoCompleteDelay(int Value)
{
	CheckMutable();
	if (Value < 0)
		throw std::out_of_range("Combo completion delay must be nonnegative.");
	if (Combo_->AutoCompleteDelay != Value)
	{
		Combo_->AutoCompleteDelay = Value;
		Combo_->Prefix.clear();
	}
}

int TComboBox::GetDropDownHeight() const
{
	GetContext().CheckThread();
	return Combo_->DropHeight;
}

int TComboBox::GetDropDownCount() const
{
	GetContext().CheckThread();
	return Combo_->DropCount;
}

TComboDropDownSizing TComboBox::GetDropDownSizing() const
{
	GetContext().CheckThread();
	return Combo_->DropSizing;
}

void TComboBox::SetDropDownSizing(TComboDropDownSizing Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const std::array<TPropertyAssignment, 1> Patch{ { { "DropDownSizing", static_cast<std::int64_t>(Value) } } };
	Detail::TCollectionAccess::ComboPatch(*this, Patch, false);
}

void TComboBox::SetDropDownCount(int Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const std::array<TPropertyAssignment, 1> Patch{ { { "DropDownCount", static_cast<std::int64_t>(Value) } } };
	Detail::TCollectionAccess::ComboPatch(*this, Patch, false);
}

void TComboBox::SetDropDownHeight(int Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	const std::array<TPropertyAssignment, 1> Patch{ { { "DropDownHeight", static_cast<std::int64_t>(Value) } } };
	Detail::TCollectionAccess::ComboPatch(*this, Patch, false);
}

int TComboBox::GetDropDownWidth() const
{
	GetContext().CheckThread();
	return DropDownWidth_;
}

void TComboBox::SetDropDownWidth(int Value)
{
	CheckMutable();
	Detail::ValidateComboOption(Value, 0, 32767);
	if (DropDownWidth_ == Value)
		return;
	DropDownWidth_ = Value;
	ProjectDropDownWidth(*this);
}

void TComboBox::ProjectDropDownWidth(TComponent& Owner)
{
	auto& C = static_cast<TComboBox&>(Owner);
	if (const auto Window = C.GetHandle())
		Detail::SetComboWidth(Window, C.DropDownWidth_, *C.GetWindowDpi());
}

int TComboBox::GetMaxLength() const
{
	GetContext().CheckThread();
	return MaxLength_;
}

void TComboBox::SetMaxLength(int Value)
{
	CheckMutable();
	Detail::ValidateComboOption(Value, 0, INT_MAX);
	if (MaxLength_ == Value)
		return;
	MaxLength_ = Value;
	ProjectMaxLength(*this);
}

void TComboBox::ProjectMaxLength(TComponent& Owner)
{
	auto& C = static_cast<TComboBox&>(Owner);
	if (C.GetHandle() && C.GetStyle() == TComboBoxStyle::DropDown && SendMessageW(C.GetHandle(), CB_LIMITTEXT, C.MaxLength_, 0) == CB_ERR)
		NativeError("Set combo typing limit");
}

void TComboBox::PresentationChanged(const TPresentationChange& Change)
{
	TWinControl::PresentationChanged(Change);
	if ((Change.Flags & TPresentationChangeFlags::Dpi) != TPresentationChangeFlags::None)
		ProjectDropDownWidth(*this);
}

bool TComboBox::GetDroppedDown() const
{
	GetContext().CheckThread();
	return GetHandle() && SendMessageW(GetHandle(), CB_GETDROPPEDSTATE, 0, 0) != FALSE;
}

void TComboBox::SetDroppedDown(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	DropDown_.Show(*this, GetHandle(), Value);
}

void TComboBox::Resize(TPixelSize)
{
}

void TComboBox::ValidateAlign(TAlign V) const
{
	if (V != TAlign::None && V != TAlign::Top && V != TAlign::Bottom)
		throw std::invalid_argument("Combo alignment requires None, Top or Bottom.");
}

TPixelSize TComboBox::GetContentMinimumPixelSize() const
{
	const auto Bounds = GetNativeBounds();
	return { 0, Bounds ? Bounds->Height : 0 };
}

TEvent<>& TComboBox::GetOnSelectionChange() noexcept
{
	return OnSelectionChange_;
}

TEvent<>& TComboBox::GetOnEditChange() noexcept
{
	return OnEditChange_;
}

const Dcl::TClassIdentity& TComboBox::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TComboBox", &TWinControl::StaticIdentity(),
		[]
		{
			auto Traits = TWinControl::StaticIdentity().GetTraits();
			Traits.Construction = Dcl::TClassConstruction::Concrete;
			Traits.Layout = { 7, true, true, false, false };
			Traits.TabStop = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 80, std::nullopt };
			Traits.InputEvents |= Dcl::Detail::InputClick | Dcl::Detail::InputDoubleClick | Dcl::Detail::InputMouseEnter |
				Dcl::Detail::InputMouseLeave | Dcl::Detail::InputEnter | Dcl::Detail::InputExit | Dcl::Detail::InputKeyDown |
				Dcl::Detail::InputKeyPress | Dcl::Detail::InputKeyUp;
			return Traits;
		}());
	return Identity;
}

void TCompiledFormWrites::ComboData(TComboBox& Control, std::int64_t Style, const TStringList& Items, std::int64_t SelectedIndex,
	const std::wstring& Caption, std::int64_t DropDownHeight, std::int64_t DropDownCount, std::int64_t DropDownSizing)
{
	const auto I = SelectedIndex;
	Detail::TCollectionAccess::ApplyComboData(Control, static_cast<TComboBoxStyle>(Style), Items,
		I < 0 ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(I)), Caption, static_cast<int>(DropDownHeight),
		static_cast<int>(DropDownCount), static_cast<TComboDropDownSizing>(DropDownSizing), false);
}

const TClassDescriptor& TComboBox::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TComboBox>(C);
		};
		const std::array Choices{ TPropertyChoice{ std::int64_t{ 0 }, L"DropDownList" }, TPropertyChoice{ std::int64_t{ 1 }, L"DropDown" } };
		const std::array SizingChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"Rows" }, TPropertyChoice{ std::int64_t{ 1 }, L"Height" } };
		constexpr auto ClearPrefix = +[](TComponent& C)
		{
			Detail::DescriptorReceiver<TComboBox>(C).Combo_->Prefix.clear();
		};
		const std::array OwnProperties{ Detail::ComboOption<TComboBox, &TComboBox::GetDropDownWidth, &TComboBox::SetDropDownWidth,
											&TComboBox::DropDownWidth_, &TComboBox::ProjectDropDownWidth, 0, 32767>(
											"DropDownWidth", L"Minimum list width in 96 dpi units. Zero follows the field width."),
			Detail::ComboOption<TComboBox, &TComboBox::GetMaxLength, &TComboBox::SetMaxLength, &TComboBox::MaxLength_, &TComboBox::ProjectMaxLength,
				0, INT_MAX>("MaxLength", L"Typing limit in UTF-16 units. Zero allows the native maximum."),
			TPropertyDescriptor(
				"Style", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TComboBox>(C).GetStyle());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TComboBox>(C).SetStyle(static_cast<TComboBoxStyle>(std::get<std::int64_t>(V)));
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver, L"Native combo field style.", Choices)
				.WithCategory(TPropertyCategory::Appearance),
			TPropertyDescriptor(
				"Items", TValueKind::Utf16StringList,
				[](const TComponent& C) -> TPropertyValue
				{
					return Detail::DescriptorReceiver<TComboBox>(C).GetItems();
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					const auto& Items = std::get<TStringList>(V);
					std::vector<std::wstring_view> Views(0);
					Views.reserve(Items.GetCount());
					for (const auto& Item : Items.GetValues())
						Views.push_back(Item);
					Detail::DescriptorReceiver<TComboBox>(C).SetItems(Views);
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver)
				.WithCategory(TPropertyCategory::Data)
				.WithPresentation(StockPropertyPresentation(TStockPropertyPresentation::StringList)),
			TPropertyDescriptor(
				"SelectedIndex", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					const auto I = Detail::DescriptorReceiver<TComboBox>(C).GetSelectedIndex();
					return I ? static_cast<std::int64_t>(*I) : std::int64_t{ -1 };
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					const auto I = std::get<std::int64_t>(V);
					if (I < -1)
						throw std::out_of_range("Invalid configured index.");
					Detail::DescriptorReceiver<TComboBox>(C).SetSelectedIndex(
						I < 0 ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(I)));
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TComboBox, bool, &TComboBox::GetAutoComplete, &TComboBox::SetAutoComplete>("AutoComplete", nullptr,
				TPropertyRole::PersistentValue, nullptr,
				L"Select the first matching item as you type. In an editable field, select the completed suffix.", {},
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& C = Detail::DescriptorReceiver<TComboBox>(O);
					return std::make_unique<Detail::TPreparedStoredField<bool, ClearPrefix>>(C, C.Combo_->AutoComplete, std::get<bool>(V.front()));
				})
				.WithCompiledWrite(TCompiledFormWrite::Setter)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TComboBox, std::int64_t, &TComboBox::GetAutoCompleteDelay, &TComboBox::SetAutoCompleteDelay>(
				"AutoCompleteDelay", nullptr, TPropertyRole::PersistentValue,
				[](const TPropertyValue& V)
				{
					const auto Delay = std::get<std::int64_t>(V);
					if (Delay < 0 || Delay > INT_MAX)
						throw std::out_of_range("Combo completion delay is outside its range.");
				},
				L"Maximum interval in milliseconds between characters of a drop-down list prefix.", {},
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					auto& C = Detail::DescriptorReceiver<TComboBox>(O);
					return std::make_unique<Detail::TPreparedStoredField<int, ClearPrefix>>(
						C, C.Combo_->AutoCompleteDelay, static_cast<int>(std::get<std::int64_t>(V.front())));
				})
				.WithCompiledWrite(TCompiledFormWrite::Setter)
				.WithCategory(TPropertyCategory::Behavior),
			MakeProperty<TComboBox, std::int64_t, &TComboBox::GetDropDownHeight, &TComboBox::SetDropDownHeight>("DropDownHeight", nullptr,
				TPropertyRole::PersistentValue, nullptr,
				L"In Height mode, additional expanded extent beyond the closed height, in 96 dpi units (1 to 32767). Stored but inactive in Rows mode.")
				.WithCategory(TPropertyCategory::Layout)
				.WithPresentation(std::make_shared<Detail::TComboSizingPresentation>(L"Drop-down height")),
			MakeProperty<TComboBox, std::int64_t, &TComboBox::GetDropDownCount, &TComboBox::SetDropDownCount>("DropDownCount", nullptr,
				TPropertyRole::PersistentValue, nullptr,
				L"In Rows mode, requested drop-down rows (1 to 4096). Stored but inactive in Height mode. Native sizing may adjust the visible page.")
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(std::make_shared<Detail::TComboSizingPresentation>(L"Drop-down rows")),
			TPropertyDescriptor(
				"DropDownSizing", TValueKind::Integer,
				[](const TComponent& C) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TComboBox>(C).GetDropDownSizing());
				},
				[](TComponent& C, const TPropertyValue& V)
				{
					Detail::DescriptorReceiver<TComboBox>(C).SetDropDownSizing(static_cast<TComboDropDownSizing>(std::get<std::int64_t>(V)));
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver,
				L"Rows uses the requested row count. Height uses the additional expanded extent in 96 dpi units and permits a partial last row.",
				SizingChoices)
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(std::make_shared<Detail::TComboSizingPresentation>(L"Drop-down sizing")) };
		const std::array<TPropertyAssignment, 12> OwnDefaults{ { { "DropDownWidth", std::int64_t{ 0 } }, { "MaxLength", std::int64_t{ 0 } },
			{ "AutoComplete", true }, { "AutoCompleteDelay", std::int64_t{ 500 } }, { "TabStop", true }, { "Style", std::int64_t{ 0 } },
			{ "Items", TStringList{} }, { "SelectedIndex", std::int64_t{ -1 } }, { "DropDownHeight", std::int64_t{ 160 } },
			{ "DropDownCount", std::int64_t{ 8 } }, { "DropDownSizing", std::int64_t{ 0 } },
			{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 80, std::nullopt } } } } };
		const std::array Groups{ TPropertyGroupDescriptor(
			"ComboData", Detail::ComboMembers, &Detail::ValidateComboData,
			[](TComponent& C, std::span<const TPropertyValue> V)
			{
				TCompiledFormWrites::ComboData(Detail::DescriptorReceiver<TComboBox>(C), std::get<std::int64_t>(V[0]), std::get<TStringList>(V[1]),
					std::get<std::int64_t>(V[2]), std::get<std::wstring>(V[3]), std::get<std::int64_t>(V[4]), std::get<std::int64_t>(V[5]),
					std::get<std::int64_t>(V[6]));
			},
			[](TComponent& C)
			{
				(void)Detail::DescriptorReceiver<TComboBox>(C);
			},
			&Detail::PrepareComboPatch, TPropertyGroupLoadPhase::Ordinary, Detail::TCollectionAccess::PrepareComboWrite) };
		const std::array Events{ MakeEvent<TComboBox, &TComboBox::GetOnDropDown>(
									 "OnDropDown", L"Before the list opens. The handler can populate its rows.")
									 .WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TComboBox, &TComboBox::GetOnCloseUp>(
				"OnCloseUp", L"After the list closes. Accepted is true when the user confirmed the choice.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TComboBox, &TComboBox::GetOnSelectionChange>("OnSelectionChange",
				L"After a native user selection changes the current item. Read the current index and edit text; configured selection is unchanged. Programmatic setters are quiet.")
				.WithCategory(TPropertyCategory::Behavior),
			MakeEvent<TComboBox, &TComboBox::GetOnEditChange>("OnEditChange",
				L"After the editable draft changes. Read GetEditText and GetEditStatus; accepting a list choice uses OnSelectionChange.")
				.WithCategory(TPropertyCategory::Behavior) };
		const auto Properties = Detail::WithLayoutProperties<7, false>(OwnProperties);
		const auto Defaults = Detail::WithLayoutDefaults<7, false>(OwnDefaults);
		auto Colors = MakeContentColorMetadata(ColorDefaults_);
		for (const auto& Property : Properties)
			Colors.Properties.push_back(Property);
		Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
		for (const auto& Group : Groups)
			Colors.Groups.push_back(Group);
		return TClassDescriptor(StaticIdentity(), &TWinControl::StaticClass(), std::move(Colors.Properties),
			Detail::ControlInputEvents<TComboBox,
				Detail::InputClick | Detail::InputDoubleClick | Detail::InputMouseEnter | Detail::InputMouseLeave | Detail::InputEnter |
					Detail::InputExit | Detail::InputKeyDown | Detail::InputKeyPress | Detail::InputKeyUp>(Events),
			Dcl::TClassConstruction::Concrete, std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false },
			nullptr, nullptr, nullptr, {}, Detail::ComboLayout);
	}();
	return Type;
}

const TClassIdentity& TComboBox::GetClassIdentity() const
{
	return StaticIdentity();
}

bool TComboBox::NativeSetFont(WPARAM WParam, LPARAM LParam, LRESULT& Result, const Detail::TNativeFontDelivery& Delivery)
{
	return Detail::TCollectionAccess::ComboMessage(*this, GetHandle(), WM_SETFONT, WParam, LParam, Result, Delivery);
}

bool TComboBox::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_CHAR && Style_ == TComboBoxStyle::DropDownList && GetMode() == TCreationMode::Runtime &&
		Detail::TCollectionAccess::CompleteComboCharacter(*this, static_cast<wchar_t>(WParam)))
	{
		Result = 0;
		return true;
	}
	if (Message != WM_SETFONT &&
		Detail::TCollectionAccess::ComboMessage(*this, GetHandle(), Message, WParam, LParam, Result,
			{ Detail::TNativePublicationPurpose::SourceChange, Detail::TNativePresentationMode::Strict }))
		return true;
	return TWinControl::NativeMessage(Message, WParam, LParam, Result);
}

bool TComboBox::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_COMMAND)
	{
		Result = 0;
		const auto Code = HIWORD(WParam);
		if (DropDown_.Notify(*this, Code))
			return true;
		if (Code == CBN_DBLCLK)
			return Detail::TControlInputAccess::NativeDoubleClick(*this);
		Detail::TCollectionAccess::NotifyCombo(*this, Code);
		return Code == CBN_SELCHANGE || Code == CBN_EDITCHANGE || Code == static_cast<WORD>(CBN_ERRSPACE);
	}
	return TWinControl::ReflectedMessage(Message, WParam, LParam, Result);
}
