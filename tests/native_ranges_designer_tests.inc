void NativeRangeDesigner()
{
	TFixture F;
	auto& S = *F.Shell;
	auto E = F.Session().BeginEdit("Range reference graph");
	const auto Host = E.Insert("TPanel", F.Root(), F.Root(), "RangeHost", false);
	const auto Track = E.Insert("TTrackBar", F.Root(), Host, "DesignTrack", false);
	const auto Progress = E.Insert("TProgressBar", F.Root(), Host, "DesignProgress", false);
	const auto Buddy = E.Insert("TTextEdit", F.Root(), Host, "DesignBuddy", false);
	const auto Spin = E.Insert("TUpDown", F.Root(), Host, "DesignSpin", false);
	E.SetProperties(Spin, std::array{ TFormProperty{ "Associate", TDocumentReference(Buddy) }, TFormProperty{ "Position", std::int64_t{ 7 } } });
	E.SetProperties(Track, std::array{ TFormProperty{ "Max", std::int64_t{ 100 } }, TFormProperty{ "Position", std::int64_t{ 20 } } });
	CHECK(F.Session().Commit(std::move(E)));
	Access::Settle(S);
	for (const auto& Id : std::array{ Track, Progress, Spin })
	{
		F.Select(Id);
		const auto Class = Node(F.Snapshot().GetDocument(), Id).Class;
		const auto& Entry = Access::Catalog(S).Find(Class);
		CHECK(Entry.IsPlaceable() && Entry.IsVisual());
		CHECK(!F.Row("Min").ReadOnly && !F.Row("Max").ReadOnly && !F.Row("Position").ReadOnly);
	}
	F.Select(Spin);
	CHECK(F.Row("Associate").Editor == TPropertyEditorKind::Reference && !F.Row("OnChanging").Description.empty() &&
		!F.Row("OnClick").Description.empty());
	const auto Before = F.Snapshot();
	F.Type("OnChanging", L"CanStep");
	F.Commit();
	Access::Settle(S);
	F.Type("OnClick", L"Stepped");
	F.Commit();
	Access::Settle(S);
	CHECK(Access::Preview(S).GetReference<TUpDown>(Spin).Get()->GetOnChanging().GetBindingKind() == TEventBindingKind::Empty);
	F.Select(Host);
	F.Click(K::Copy);
	F.Select(F.Root());
	F.Click(K::Paste);
	const auto Copy = Access::Selected(S);
	CHECK(Copy != Host);
	const auto CopySnapshot = F.Snapshot();
	const auto& D = CopySnapshot.GetDocument();
	const auto& CopyHost = Node(D, Copy);
	std::string CopySpin, CopyBuddy;
	for (const auto& N : D.GetData().Nodes)
		if (N.HasParent && N.Parent.Id == Copy)
		{
			if (N.Class == "TUpDown")
				CopySpin = N.Id;
			if (N.Class == "TTextEdit")
				CopyBuddy = N.Id;
		}
	CHECK(!CopySpin.empty() && !CopyBuddy.empty() && CopyBuddy != Buddy && CopyHost.Class == "TPanel");
	CHECK(std::get<TDocumentReference>(Value(Node(D, CopySpin), "Associate")).Id == CopyBuddy);
	CHECK(Access::Preview(S).GetReference<TUpDown>(CopySpin).Get()->GetAssociate().Get() == Access::Preview(S).GetReference(CopyBuddy).Get());
	F.Click(K::Undo);
	Access::Settle(S);
	F.Select(Buddy);
	const auto Retained = F.Snapshot();
	F.Click(K::Delete);
	Access::Settle(S);
	CHECK(!Access::Preview(S).GetReference<TUpDown>(Spin).Get()->GetAssociate());
	F.Click(K::Undo);
	Access::Settle(S);
	CHECK(F.Snapshot().GetDocument() == Retained.GetDocument());
	auto Wrong = F.Session().BeginEdit("Reject wrong-class buddy");
	Wrong.SetProperties(Spin, std::array{ TFormProperty{ "Associate", TDocumentReference(Track) } });
	CHECK(Throws<TFormError>(
		[&]
		{
			Wrong.Validate();
		}));
	F.Select(Spin);
	const auto Saved = F.Snapshot();
	F.Click(K::Undo);
	F.Click(K::Redo);
	CHECK(F.Snapshot().GetDocument() == Saved.GetDocument());
	CHECK(!F.App.GetLastException() && !F.App.GetLastDeferredFailure());
	std::puts("NATIVE_RANGES_DESIGNER toolbox=3 rows=typed descriptions=exact clipboard_buddy=remapped delete=cleared history=exact");
}
