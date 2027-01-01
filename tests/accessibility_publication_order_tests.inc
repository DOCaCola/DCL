template<bool FailRaise>
struct TAccessiblePublicationOrderTag
{
};

template<bool FailRaise>
void AccessibilityPublicationDisconnectOrder()
{
	using A = Detail::TNativeAccessibilityTestAccess;
	using F = A::TNotificationFault;
	TNativeFixtureLease<TAccessiblePublicationOrderTag<FailRaise>> Fixture;
	auto& Root = *Fixture.Host();
	auto& List = Root.Create<TListBox>();
	List.Parent = &Root;
	List.SetGeometry(TChildGeometry{ { 0, 0 }, 200, 80 });
	const std::array<std::wstring_view, 2> Rows{ L"old 0", L"old 1" };
	List.SetItems(Rows, 0);
	RealizeHost(Root, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(List);
	const auto Obtained = ObtainListFragments(Raw);
	const auto Parts = Detail::TListBoxAccessibilityAccess::Parts(List);
	const std::vector<TAccessiblePartId> OldIds(Parts.begin(), Parts.end());
	unsigned Deferred = 0;
	Fixture.App().GetOnDeferredFailure().BindRuntime(Root,
		[&](std::exception_ptr Error, TDeferredFailureSource Source)
		{
			++Deferred;
			CHECK(Source == TDeferredFailureSource::ControlViews);
			CHECK(Throws<std::system_error>(
				[&]
				{
					std::rethrow_exception(Error);
				}));
		});
	TAccessiblePublicationTrace Trace(List.GetHandle());
	if constexpr (FailRaise)
		A::FailNotification(F::EventRaise);
	List.SetItems({});
	A::FailNotification(F::None);
	CHECK(Deferred == (FailRaise ? 1u : 0u) && List.HandleAllocated() && List.GetItemCount() == 0);
	const auto Entries = Trace.Entries();
	const auto Find = [&](std::string_view Event, TAccessiblePartId Part)
	{
		for (std::size_t I = 0; I < Entries.size(); ++I)
			if (Event == Entries[I].Event && Entries[I].Part == Part)
				return I;
		return Entries.size();
	};
	const auto Projection = Find("projection", 0), Raised = Find("structure-raise", 0);
	CHECK(Projection < Entries.size() && Raised < Entries.size() && Projection < Raised);
	for (const auto Id : OldIds)
	{
		const auto Retired = Find("retire", Id), Disconnected = Find("disconnect", Id);
		CHECK(Retired < Projection && Raised < Disconnected && Disconnected < Entries.size());
		CHECK(std::count_if(Entries.begin(), Entries.end(),
				  [&](const auto& O)
				  {
					  return std::string_view(O.Event) == "disconnect" && O.Part == Id && O.Code == S_OK;
				  }) == 1);
		CHECK(std::none_of(Entries.begin() + Retired, Entries.end(),
			[&](const auto& O)
			{
				return std::string_view(O.Event) == "source-read" && O.Part == Id;
			}));
	}
	const std::array<std::wstring_view, 1> Next{ L"next" };
	List.SetItems(Next, 0);
	CHECK(Deferred == (FailRaise ? 1u : 0u) && List.HandleAllocated() && !Fixture.App().GetLastException() && !Trace.Overflow);
	const auto Removed = std::count_if(Trace.Entries().begin(), Trace.Entries().end(),
		[](const auto& O)
		{
			return std::string_view(O.Event) == "automation-raise" && O.Result == UIA_SelectionItem_ElementRemovedFromSelectionEventId;
		});
	CHECK(Removed == 0);
	Fixture.App().GetOnDeferredFailure().Clear();
	std::printf(
		"ACCESSIBILITY_PUBLICATION_ORDER raise_failure=%d retired_before_projection=1 structure_before_disconnect=1 deleted_member_quiet=1 disconnect_once=1 no_old_reads=1 next_adopted=1 no_replay=1\n",
		FailRaise);
}

struct TAccessibleRemovedSnapshotTag
{
};
