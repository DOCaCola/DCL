namespace Detail
{
	std::unique_ptr<TPreparedPropertyWrite> TCheckAccess::PrepareCheckedGroup(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> Values)
	{
		return std::make_unique<TGroupWrite>(DescriptorReceiver<TCheckGroup>(C), Values);
	}

	void TCheckAccess::ApplyCheckedGroup(
		TCheckGroup& C, const TStringList& Items, const TIndexSet& Checked, const TIndexSet& Disabled, int Columns, const TCheckedItemDraft* Draft)
	{
		TDispatchScope Dispatch(C.GetContext());
		C.CheckMutable();
		const std::array<TPropertyValue, 4> Values{ Items, Checked, std::int64_t{ Columns }, Disabled };
		TGroupWrite Write(C, Values, Draft);
		if (!Write.IsCurrent())
			throw std::logic_error("Check group preparation was superseded.");
		TAccessiblePublicationBatch Publication(C.GetContext());
		Write.Publish();
		Write.Complete();
	}

	template<class F>
	void EditCheckGroup(TCheckGroup& C, F Change)
	{
		TCheckedItemDraft Draft({ C.GetItems(), {}, { C.GetCheckedIndices(), {}, C.GetDisabledIndices() } });
		Change(Draft);
		const auto Values = Draft.Values();
		TCheckAccess::ApplyCheckedGroup(C, Values.Items, Values.Sets.Checked, Values.Sets.Disabled, C.GetColumns(), &Draft);
	}
} // namespace Detail

std::shared_ptr<Detail::TRadioGroupState> TCheckGroup::ChoiceItems() const
{
	return Group_;
}

TCheckGroup::TCheckGroup(TConstructionKey Key)
	: TGroupBox(Key, TNativeKind::RadioGroup)
	, Group_(std::make_shared<Detail::TCheckGroupState>(*this))
	, OnItemClick_(*this)
{
	Detail::TControlInputAccess::Route(*this, Detail::TControlClickRoute::Composite);
	SetGeometry(TChildGeometry{ { 0, 0 }, 160, 100 });
}

TStringList TCheckGroup::GetItems() const
{
	GetContext().CheckThread();
	return Group_->Items;
}

void TCheckGroup::SetItems(std::span<const std::wstring_view> Items, const TIndexSet& Checked, const TIndexSet& Disabled)
{
	Detail::TCheckAccess::ApplyCheckedGroup(*this, TStringList(Items), Checked, Disabled, GetColumns());
}

int TCheckGroup::GetColumns() const
{
	GetContext().CheckThread();
	return Group_->Columns;
}

void TCheckGroup::SetColumns(int Value)
{
	Detail::TCheckAccess::ApplyCheckedGroup(*this, GetItems(), GetCheckedIndices(), GetDisabledIndices(), Value);
}

TIndexSet TCheckGroup::GetCheckedIndices() const
{
	GetContext().CheckThread();
	return Group_->Checked;
}

TIndexSet TCheckGroup::GetDisabledIndices() const
{
	GetContext().CheckThread();
	return Group_->Disabled;
}

void TCheckGroup::SetCheckedIndices(const TIndexSet& Value)
{
	Detail::TCheckAccess::ApplyCheckedGroup(*this, GetItems(), Value, GetDisabledIndices(), GetColumns());
}

void TCheckGroup::SetDisabledIndices(const TIndexSet& Value)
{
	Detail::TCheckAccess::ApplyCheckedGroup(*this, GetItems(), GetCheckedIndices(), Value, GetColumns());
}

void TCheckGroup::InsertItem(std::size_t Index, std::wstring_view Label)
{
	Detail::EditCheckGroup(*this,
		[&](auto& Draft)
		{
			Draft.Insert(Index, std::wstring(Label));
		});
}

void TCheckGroup::DeleteItem(std::size_t Index)
{
	Detail::EditCheckGroup(*this,
		[&](auto& Draft)
		{
			Draft.Erase(Index);
		});
}

void TCheckGroup::MoveItem(std::size_t From, std::size_t To)
{
	Detail::EditCheckGroup(*this,
		[&](auto& Draft)
		{
			Draft.Move(From, To);
		});
}

TEvent<int>& TCheckGroup::GetOnItemClick() noexcept
{
	return OnItemClick_;
}

void TCheckGroup::SizeNativeIntrinsic()
{
	Detail::TCheckAccess::Arrange(*this);
}

void TCheckGroup::ProjectNativeIntrinsic()
{
	Detail::TCheckAccess::Arrange(*this);
}

bool TCheckGroup::NativeIntrinsicLayoutActive() const
{
	return Detail::TCheckAccess::Arranging(*this);
}

bool TCheckGroup::NativeIntrinsicClientDependent() const
{
	return true;
}

const TClassIdentity& TCheckGroup::StaticIdentity()
{
	static const TClassIdentity Id("TCheckGroup", &TGroupBox::StaticIdentity(),
		[]
		{
			auto Traits = TGroupBox::StaticIdentity().GetTraits();
			Traits.Visual = { true, false, false, false, false };
			Traits.HostsNativeChildren = true;
			Traits.Geometry = Dcl::TChildGeometry{ { 0, 0 }, 160, 100 };
			return Traits;
		}());
	return Id;
}

const TClassDescriptor& TCheckGroup::StaticClass()
{
	static const TClassDescriptor Type = []
	{
		const auto Receiver = +[](TComponent& C)
		{
			(void)Detail::DescriptorReceiver<TCheckGroup>(C);
		};
		const auto Editor = Detail::CheckedItemsPresentation();
		const std::array<std::string_view, 4> Members{ "Items", "CheckedIndices", "Columns", "DisabledIndices" };
		const auto Patch = +[](std::span<const TPropertyValue> Before, std::span<TPropertyValue> Values, std::span<const std::string_view> Supplied)
		{
			const auto Has = [&](std::string_view Name)
			{
				return std::ranges::find(Supplied, Name) != Supplied.end();
			};
			if (!Has("Items") || std::get<TStringList>(Before[0]) == std::get<TStringList>(Values[0]))
				return;
			if (!Has("CheckedIndices"))
				Values[1] = TIndexSet{};
			if (!Has("DisabledIndices"))
				Values[3] = TIndexSet{};
		};
		std::vector<TPropertyDescriptor> Properties{ TPropertyDescriptor(
														 "Items", TValueKind::Utf16StringList,
														 [](const TComponent& C) -> TPropertyValue
														 {
															 return Detail::DescriptorReceiver<TCheckGroup>(C).GetItems();
														 },
														 [](TComponent& C, const TPropertyValue& Value)
														 {
															 auto& Group = Detail::DescriptorReceiver<TCheckGroup>(C);
															 Detail::TCheckAccess::ApplyCheckedGroup(
																 Group, std::get<TStringList>(Value), {}, {}, Group.GetColumns());
														 },
														 nullptr, TPropertyRole::PersistentValue, nullptr, nullptr, Receiver)
														 .WithCategory(TPropertyCategory::Data)
														 .WithPresentation(Editor),
			MakeProperty<TCheckGroup, TIndexSet, &TCheckGroup::GetCheckedIndices, &TCheckGroup::SetCheckedIndices>(
				"CheckedIndices", nullptr, TPropertyRole::PersistentValue)
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(Editor),
			MakeProperty<TCheckGroup, TIndexSet, &TCheckGroup::GetDisabledIndices, &TCheckGroup::SetDisabledIndices>(
				"DisabledIndices", nullptr, TPropertyRole::PersistentValue)
				.WithCategory(TPropertyCategory::Behavior)
				.WithPresentation(Editor),
			MakeProperty<TCheckGroup, std::int64_t, &TCheckGroup::GetColumns, &TCheckGroup::SetColumns>(
				"Columns", nullptr, TPropertyRole::PersistentValue)
				.WithCategory(TPropertyCategory::Data) };
		return TClassDescriptor(StaticIdentity(), &TGroupBox::StaticClass(), std::move(Properties),
			{ MakeEvent<TCheckGroup, &TCheckGroup::GetOnItemClick>("OnItemClick", L"After a user changes a group item, before OnClick.")
					.WithCategory(TPropertyCategory::Action) },
			TClassConstruction::Concrete,
			{ { "Items", TStringList{} }, { "CheckedIndices", TIndexSet{} }, { "DisabledIndices", TIndexSet{} }, { "Columns", std::int64_t{ 1 } },
				{ "Geometry", TControlGeometry{ TChildGeometry{ { 0, 0 }, 160, 100 } } } },
			{ TPropertyGroupDescriptor(
				"CheckGroupData", Members, Detail::ValidateCheckedGroup,
				[](TComponent& C, std::span<const TPropertyValue> V)
				{
					Detail::TCheckAccess::ApplyCheckedGroup(Detail::DescriptorReceiver<TCheckGroup>(C), std::get<TStringList>(V[0]),
						std::get<TIndexSet>(V[1]), std::get<TIndexSet>(V[3]), static_cast<int>(std::get<std::int64_t>(V[2])));
				},
				Receiver, Patch, TPropertyGroupLoadPhase::Ordinary, Detail::TCheckAccess::PrepareCheckedGroup) },
			TVisualCapabilities{ true, false, false });
	}();
	return Type;
}

const TClassIdentity& TCheckGroup::GetClassIdentity() const
{
	return StaticIdentity();
}

void TCompiledFormWrites::CheckGroupData(
	TCheckGroup& Control, const TStringList& Items, const TIndexSet& CheckedIndices, std::int64_t Columns, const TIndexSet& DisabledIndices)
{
	using namespace Detail;
	TCheckAccess::ApplyCheckedGroup(Control, Items, CheckedIndices, DisabledIndices, static_cast<int>(Columns));
}
