void AccessibilityStatusBarPublication()
{
	using A = Detail::TNativeAccessibilityTestAccess;

	struct TStatusPublicationTag
	{
	};

	TNativeFixtureLease<TStatusPublicationTag> Fixture;
	auto& Form = *Fixture.Host();
	auto& Bar = Form.Create<TStatusBar>();
	Bar.Parent = &Form;
	Bar.SetPanels(std::array{ TStatusBarPanel{ L"A", -1 } });
	RealizeHost(Form, TDesktopPolicy::Hidden);
	auto Raw = NativeAccessibleRaw(Bar);
	// Property changes are published for panels for which a client holds a provider.
	const auto Panel = ToolbarChild(*Raw.Get(), 0);
	ToolbarText(*Panel.Get(), UIA_NamePropertyId, L"A");
	TAccessibilityEventClient Client(Bar.GetHandle());
	CHECK(Client.Code == S_OK);
	const auto SlotRuntime = Client.FirstChildRuntime();
	CHECK(Client.Code == S_OK && !SlotRuntime.empty());
	auto Peer = Detail::TAccessibilityAccess::Peer(Bar);
	const auto SlotId = Peer->Children(0).front().Part;
	TAccessiblePublicationTrace Trace(
		Bar.GetHandle(), nullptr,
		+[](const A::TObservation& O) noexcept
		{
			const std::string_view Event = O.Event;
			return Event == "property-raised" || Event == "structure-raised" || Event == "automation-raised" || Event == "focus-raised";
		});
	std::vector<TAccessibleClientExpectedEvent> Properties, Structure;
	std::size_t Seen = 0;
	const auto Await = [&]
	{
		const auto Entries = Trace.Entries();
		for (; Seen < Entries.size(); ++Seen)
		{
			const auto& O = Entries[Seen];
			const std::string_view Event = O.Event;
			CHECK(O.Code == S_OK);
			if (Event == "property-raised")
			{
				CHECK(O.Part == SlotId && (O.Result == UIA_NamePropertyId || O.Result == UIA_FullDescriptionPropertyId));
				Properties.push_back({ static_cast<int>(O.Result), SlotRuntime });
			}
			else if (Event == "structure-raised")
			{
				CHECK(!O.Part);
				Structure.push_back({ StructureChangeType_ChildrenInvalidated, Client.RootRuntime });
			}
			else
				CHECK(false);
		}
		Client.Wait(
			[&](const auto& Events)
			{
				return AccessibleClientSequenceMatches(
						   Events, UIA_AutomationPropertyChangedEventId, Properties, false, TAccessibleClientEvent::TKind::Property) &&
					AccessibleClientSequenceMatches(Events, UIA_StructureChangedEventId, Structure);
			});
	};
	Bar.SetPanelText(0, L"B");
	Await();
	CHECK(Properties.size() == 1 && Properties.back().Id == UIA_NamePropertyId && Structure.empty());
	Bar.SetPanelText(0, L"B");
	Await();
	CHECK(Properties.size() == 1);
	{
		Detail::TAccessiblePublicationBatch Batch(Bar.GetContext());
		Bar.SetPanelText(0, L"C");
		Bar.SetPanelText(0, L"D");
	}
	Await();
	CHECK(Properties.size() == 2 && Properties.back().Id == UIA_NamePropertyId);
	Bar.SetPanelKind(0, TStatusBarPanelKind::Warning);
	Await();
	CHECK(Properties.size() == 3 && Properties.back().Id == UIA_FullDescriptionPropertyId);
	Bar.SetPanelWidth(0, 200);
	Await();
	CHECK(Properties.size() == 3 && Structure.empty());
	Bar.SetPanels(std::array{ Bar.GetPanel(0), TStatusBarPanel{ L"New", -1 } });
	Await();
	CHECK(Structure.size() == 1);
	Bar.SetPanels(std::array{ TStatusBarPanel{ L"D", -1, TStatusBarPanelKind::Warning } });
	Await();
	CHECK(Structure.size() == 2);
	Client.Close();
	CHECK(AccessibleClientSequenceMatches(
			  Client.Events(), UIA_AutomationPropertyChangedEventId, Properties, true, TAccessibleClientEvent::TKind::Property) &&
		AccessibleClientSequenceMatches(Client.Events(), UIA_StructureChangedEventId, Structure, true));
	CHECK(!Fixture.App().GetLastException() && !Fixture.App().GetLastDeferredFailure());
	std::puts(
		"ACCESSIBILITY_STATUSBAR_PUBLICATION name=1 noop_quiet=1 batch_final=1 kind_description=1 structure=2 client_sequence=1 no_focus_live=1");
}
