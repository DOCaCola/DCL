namespace Detail
{
	struct TCheckedListState
	{
		TCheckedItemSets Sets;
		bool AllowGrayed = false, Glyph = false;
		std::optional<TAccessiblePartId> Pressed;
		std::uint64_t PressGeneration = 0;
		TNativeThemeLease Theme;
	};

	constexpr std::array<std::string_view, 7> CheckedListMembers{ "Items", "SelectionMode", "SelectedIndices", "CheckedIndices", "GrayedIndices",
		"DisabledIndices", "AllowGrayed" };

	TCheckedItemSets CheckedListSets(std::span<const TPropertyValue> Values)
	{
		return { std::get<TIndexSet>(Values[3]), std::get<TIndexSet>(Values[4]), std::get<TIndexSet>(Values[5]) };
	}

	void ValidateCheckedListData(std::span<const TPropertyValue> Values)
	{
		ValidateListData(Values.first(3));
		CheckedListSets(Values).Validate(std::get<TStringList>(Values[0]).GetCount());
	}

	void PatchCheckedListData(std::span<const TPropertyValue> Before, std::span<TPropertyValue> Values, std::span<const std::string_view> Supplied)
	{
		PrepareListPatch(Before.first(3), Values.first(3), Supplied);
		if (std::ranges::find(Supplied, "Items") == Supplied.end() || std::get<TStringList>(Before[0]) == std::get<TStringList>(Values[0]))
			return;
		for (std::size_t I = 3; I <= 5; ++I)
			if (std::ranges::find(Supplied, CheckedListMembers[I]) == Supplied.end())
				Values[I] = TIndexSet{};
	}

	struct TCheckedItemsAccess
	{
		static TFixedListRowMetrics Measure(TCheckListBox&, HWND, HDC);
		static TFixedListRowMetrics MeasureWindow(TCheckListBox&, HWND);
		static void Remeasure(TCheckListBox&);
		static void Draw(TCheckListBox&, const DRAWITEMSTRUCT&);
		static std::optional<std::pair<std::size_t, bool>> Hit(TCheckListBox&, HWND, LPARAM);
		static bool Input(TCheckListBox&, HWND, UINT, WPARAM, LPARAM, LRESULT&);
		static bool Notify(TCheckListBox&, UINT);
		static void Activate(TCheckListBox&, std::size_t, bool, bool, const TIndexSet&);

		static void InvalidateRow(HWND Window, std::size_t Index)
		{
			RECT Bounds{};
			if (SendMessageW(Window, LB_GETITEMRECT, Index, reinterpret_cast<LPARAM>(&Bounds)) != LB_ERR && !InvalidateRect(Window, &Bounds, FALSE))
				NativeError("Invalidate checked list row");
		}

		struct TWrite final : TPreparedPropertyWrite
		{
			TPropertyReceiver<TCheckListBox> Owner;
			std::shared_ptr<TWidgetState> Widget;
			std::uint64_t Generation;
			TCheckedItemSets Before, Sets;
			bool AllowGrayed, ChecksChanged;
			std::unique_ptr<TWidgetAccess::TSelectionWrite> List;

			TWrite(TCheckListBox& C, std::span<const TPropertyValue> V, bool Reset = false, const TWidgetAccess::TListEdit* Edit = nullptr)
				: Owner(C)
				, Widget(TWidgetAccess::State(C))
				, Generation(Widget->Generation)
				, Before(C.Checks_->Sets)
				, Sets(CheckedListSets(V))
				, AllowGrayed(std::get<bool>(V[6]))
				, ChecksChanged(Before != Sets || C.Checks_->AllowGrayed != AllowGrayed)
			{
				ValidateCheckedListData(V);
				const auto& Selection = std::get<TIndexSet>(V[2]);
				if (Edit || C.GetItems() != std::get<TStringList>(V[0]) ||
					static_cast<std::int64_t>(C.GetSelectionMode()) != std::get<std::int64_t>(V[1]) || C.GetSelectedIndices() != Selection ||
					(Reset && C.GetCurrentIndices() != Selection))
				{
					List = std::make_unique<TWidgetAccess::TSelectionWrite>(C, V.first(3), Reset, Edit);
				}
				else if (ChecksChanged)
					TWidgetAccess::Reserve(*Widget, 1, 1);
			}

			bool IsCurrent() const override
			{
				return Owner.Model() && Widget->Generation == Generation && (!List || List->IsCurrent());
			}

			void Publish() noexcept override
			{
				if (List)
					List->Publish();
				else if (ChecksChanged)
					TWidgetAccess::Commit(*Widget);
				auto& State = *Owner.Model()->Checks_;
				State.Sets = Sets;
				State.AllowGrayed = AllowGrayed;
			}

			void Complete() override
			{
				if (List)
					List->Complete();
				if (auto* C = Owner.Get(); C && ChecksChanged)
				{
					if (const auto Window = C->GetHandle(); Window && (!List || !List->Parts))
					{
						RECT Client{};
						GetClientRect(Window, &Client);
						const auto Top = SendMessageW(Window, LB_GETTOPINDEX, 0, 0);
						const auto Height = SendMessageW(Window, LB_GETITEMHEIGHT, 0, 0);
						const auto Count = C->GetItemCount();
						for (std::size_t I = Top; I < Count && (static_cast<LRESULT>(I) - Top) * Height < Client.bottom; ++I)
						{
							if (Before.State(I) != Sets.State(I) || Before.Disabled.Contains(I) != Sets.Disabled.Contains(I))
								InvalidateRow(Window, I);
						}
					}
					TAccessibilityAccess::Changed(*C, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
				}
			}
		};

		static std::unique_ptr<TPreparedPropertyWrite> Prepare(TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
		{
			return std::make_unique<TWrite>(DescriptorReceiver<TCheckListBox>(C), V);
		}

		static void Apply(TCheckListBox& C, std::span<const TPropertyValue> V, bool Reset = false, const TWidgetAccess::TListEdit* Edit = nullptr)
		{
			TDispatchScope Dispatch(C.GetContext());
			C.CheckMutable();
			TWrite Write(C, V, Reset, Edit);
			if (!Write.IsCurrent())
				throw std::logic_error("Checked list preparation was superseded.");
			TAccessiblePublicationBatch Publication(C.GetContext());
			Write.Publish();
			Write.Complete();
		}

		static void Store(TCheckListBox& C, const TStringList& Items, const TIndexSet& Selected, const TCheckedItemSets& Sets, bool AllowGrayed,
			bool Reset = false, const TWidgetAccess::TListEdit* Edit = nullptr)
		{
			const std::array<TPropertyValue, 7> Values{ Items, static_cast<std::int64_t>(C.GetSelectionMode()), Selected, Sets.Checked, Sets.Grayed,
				Sets.Disabled, AllowGrayed };
			Apply(C, Values, Reset, Edit);
		}

		static void Edit(TCheckListBox& C, TWidgetAccess::TListRowChange Change, std::wstring_view Label = {})
		{
			TCheckedItemDraft Draft({ C.GetItems(), C.GetSelectedIndices(), C.Checks_->Sets });
			if (Change.Remove && Change.Insert)
			{
				Draft.Move(*Change.Remove, *Change.Insert);
				if (Change.Remove == Change.Insert)
					return;
			}
			else if (Change.Remove)
				Draft.Erase(*Change.Remove);
			else
				Draft.Insert(*Change.Insert, std::wstring(Label));
			const TWidgetAccess::TListEdit Edit{ Draft, Change };
			const auto Values = Draft.Values();
			Store(C, Values.Items, Values.Selection, Values.Sets, C.Checks_->AllowGrayed, false, &Edit);
		}
	};
} // namespace Detail

TCheckListBox::TCheckListBox(TConstructionKey Key)
	: TListBox(Key)
	, Checks_(std::make_shared<Detail::TCheckedListState>())
	, OnClickCheck_(*this)
{
}

void TCheckListBox::SetItems(std::span<const std::wstring_view> Labels, const TIndexSet& Selected, const TIndexSet& Checked, const TIndexSet& Grayed,
	const TIndexSet& Disabled)
{
	Detail::TCheckedItemsAccess::Store(*this, TStringList(Labels), Selected, { Checked, Grayed, Disabled }, GetAllowGrayed(), true);
}

void TCheckListBox::InsertItem(std::size_t I, std::wstring_view Label)
{
	Detail::TCheckedItemsAccess::Edit(*this, { {}, I }, Label);
}

void TCheckListBox::DeleteItem(std::size_t I)
{
	Detail::TCheckedItemsAccess::Edit(*this, { I, {} });
}

void TCheckListBox::MoveItem(std::size_t From, std::size_t To)
{
	Detail::TCheckedItemsAccess::Edit(*this, { From, To });
}

TIndexSet TCheckListBox::GetCheckedIndices() const
{
	GetContext().CheckThread();
	return Checks_->Sets.Checked;
}

void TCheckListBox::SetCheckedIndices(const TIndexSet& Value)
{
	GetContext().CheckThread();
	auto Sets = Checks_->Sets;
	Sets.Checked = Value;
	Detail::TCheckedItemsAccess::Store(*this, GetItems(), GetSelectedIndices(), Sets, GetAllowGrayed());
}

TIndexSet TCheckListBox::GetGrayedIndices() const
{
	GetContext().CheckThread();
	return Checks_->Sets.Grayed;
}

void TCheckListBox::SetGrayedIndices(const TIndexSet& Value)
{
	GetContext().CheckThread();
	auto Sets = Checks_->Sets;
	Sets.Grayed = Value;
	Detail::TCheckedItemsAccess::Store(*this, GetItems(), GetSelectedIndices(), Sets, GetAllowGrayed());
}

TIndexSet TCheckListBox::GetDisabledIndices() const
{
	GetContext().CheckThread();
	return Checks_->Sets.Disabled;
}

void TCheckListBox::SetDisabledIndices(const TIndexSet& Value)
{
	GetContext().CheckThread();
	auto Sets = Checks_->Sets;
	Sets.Disabled = Value;
	Detail::TCheckedItemsAccess::Store(*this, GetItems(), GetSelectedIndices(), Sets, GetAllowGrayed());
}

bool TCheckListBox::GetAllowGrayed() const
{
	GetContext().CheckThread();
	return Checks_->AllowGrayed;
}

void TCheckListBox::SetAllowGrayed(bool Value)
{
	Detail::TCheckedItemsAccess::Store(*this, GetItems(), GetSelectedIndices(), Checks_->Sets, Value);
}

TEvent<int>& TCheckListBox::GetOnClickCheck() noexcept
{
	return OnClickCheck_;
}

const TClassIdentity& TCheckListBox::StaticIdentity()
{
	static const TClassIdentity Id("TCheckListBox", &TListBox::StaticIdentity());
	return Id;
}

const TClassDescriptor& TCheckListBox::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TCheckListBox>(C);
		};
		std::vector<TPropertyDescriptor> Properties{
			MakeProperty<TCheckListBox, TIndexSet, &TCheckListBox::GetCheckedIndices, &TCheckListBox::SetCheckedIndices>(
				"CheckedIndices", nullptr, TPropertyRole::PersistentValue)
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(Detail::CheckedItemsPresentation()),
			MakeProperty<TCheckListBox, TIndexSet, &TCheckListBox::GetGrayedIndices, &TCheckListBox::SetGrayedIndices>(
				"GrayedIndices", nullptr, TPropertyRole::PersistentValue)
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(Detail::CheckedItemsPresentation()),
			MakeProperty<TCheckListBox, TIndexSet, &TCheckListBox::GetDisabledIndices, &TCheckListBox::SetDisabledIndices>(
				"DisabledIndices", nullptr, TPropertyRole::PersistentValue)
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(Detail::CheckedItemsPresentation()),
			MakeProperty<TCheckListBox, bool, &TCheckListBox::GetAllowGrayed, &TCheckListBox::SetAllowGrayed>(
				"AllowGrayed", nullptr, TPropertyRole::PersistentValue)
				.WithCategory(TPropertyCategory::Behavior)
		};
		const std::array Replacements{ TPropertyGroupReplacement{ "ListData", "CheckedListData" } };
		return TClassDescriptor(StaticIdentity(), &TListBox::StaticClass(), std::move(Properties),
			{ MakeEvent<TCheckListBox, &TCheckListBox::GetOnClickCheck>("OnClickCheck", L"After a user changes a row check state.")
					.WithCategory(TPropertyCategory::Action) },
			TClassConstruction::Concrete,
			{ { "CheckedIndices", TIndexSet{} }, { "GrayedIndices", TIndexSet{} }, { "DisabledIndices", TIndexSet{} }, { "AllowGrayed", false } },
			{ TPropertyGroupDescriptor(
				"CheckedListData", Detail::CheckedListMembers, Detail::ValidateCheckedListData,
				[](TComponent& C, std::span<const TPropertyValue> V)
				{
					Detail::TCheckedItemsAccess::Apply(Detail::DescriptorReceiver<TCheckListBox>(C), V);
				},
				Receiver, Detail::PatchCheckedListData, TPropertyGroupLoadPhase::Ordinary, Detail::TCheckedItemsAccess::Prepare) },
			{}, nullptr, nullptr, nullptr, {}, {}, Replacements);
	}();
	return Type;
}

const TClassIdentity& TCheckListBox::GetClassIdentity() const
{
	return StaticIdentity();
}

void TCompiledFormWrites::CheckedListData(TCheckListBox& Control, const TStringList& Items, std::int64_t SelectionMode,
	const TIndexSet& SelectedIndices, const TIndexSet& CheckedIndices, const TIndexSet& GrayedIndices, const TIndexSet& DisabledIndices,
	bool AllowGrayed)
{
	using namespace Detail;
	const std::array<TPropertyValue, 7> Values{ Items, SelectionMode, SelectedIndices, CheckedIndices, GrayedIndices, DisabledIndices, AllowGrayed };
	TCheckedItemsAccess::Apply(Control, Values);
}
