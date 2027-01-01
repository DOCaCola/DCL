TPreparedPropertyValues EditValues(TTextEdit& Edit, std::initializer_list<TPropertyAssignment> Changes = {})
{
	const auto& Type = Edit.StaticClass();
	const auto Defaults = Type.PreparePersistentValues();
	std::vector<TPropertyAssignment> Values(Defaults.GetValues().begin(), Defaults.GetValues().end());
	for (auto& Value : Values)
		Value.Value = Type.FindProperty(Value.Name)->Get(Edit);
	for (const auto& Change : Changes)
		for (auto& Value : Values)
			if (Value.Name == Change.Name)
				Value.Value = Change.Value;
	return Type.PreparePersistentValues(Values);
}

struct TEditCaptureActor
{
	TTextEdit& Edit;
	HWND Window;
	bool Supersede, Called = false;

	TEditCaptureActor(TTextEdit& Value, bool Replace)
		: Edit(Value)
		, Window(Value.GetHandle())
		, Supersede(Replace)
	{
		CHECK(SetWindowSubclass(Window, Procedure, 91, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TEditCaptureActor()
	{
		if (IsWindow(Window))
			CHECK(RemoveWindowSubclass(Window, Procedure, 91));
	}

	static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& Actor = *reinterpret_cast<TEditCaptureActor*>(Data);
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Procedure, Id);
		if (Message == EM_GETSEL && !Actor.Called)
		{
			Actor.Called = true;
			if (Actor.Supersede)
				Actor.Edit.SetText(L"superseding population");
			else
			{
				*reinterpret_cast<DWORD*>(W) = 4;
				*reinterpret_cast<DWORD*>(L) = MAXDWORD;
				return 0;
			}
		}
		return DefSubclassProc(Window, Message, W, L);
	}
};

void TextStyle(TFixture& F)
{
	auto& Edit = *F.Edit;
	const auto& Type = TTextEdit::StaticClass();
	const auto Defaults = Type.PreparePersistentValues();
	CHECK(Type.CanConstruct() && Type.GetDeclaredGroups().size() == 2 && Type.GetDeclaredGroups()[0].GetName() == "ContentColors" &&
		Type.GetDeclaredGroups()[1].GetName() == "TextStyle");
	CHECK(std::get<std::wstring>(Defaults.Get("Caption")).empty() &&
		std::get<TChildGeometry>(std::get<TControlGeometry>(Defaults.Get("Geometry"))).Width == 80 &&
		std::get<TChildGeometry>(std::get<TControlGeometry>(Defaults.Get("Geometry"))).Height == 24);
	CHECK(!std::get<bool>(Defaults.Get("Multiline")) && !std::get<bool>(Defaults.Get("ReadOnly")) &&
		!std::get<bool>(Defaults.Get("VerticalScroll")) && std::get<bool>(Defaults.Get("Border")) &&
		!std::get<bool>(Defaults.Get("AutoHideVerticalScroll")));
	for (const auto Name : { "Multiline", "ReadOnly", "VerticalScroll", "Border", "AutoHideVerticalScroll", "WordWrap", "HorizontalScroll" })
		CHECK(!Type.FindProperty(Name)->GetDescription().empty());
	for (const auto Name : { "OnEditChange", "OnAccept", "OnCancel" })
		CHECK(!Type.FindEvent(Name)->GetDescription().empty());
	CHECK(Edit.CharCase == TEditCharCase::Normal && Edit.TextHint.empty());
	EditValues(Edit, { { "TextHint", std::wstring(L"Enter name") }, { "CharCase", std::int64_t{ 1 } } }).Apply(Edit);
	wchar_t Hint[40]{};
	CHECK(NativeSendMessage(Edit.GetHandle(), EM_GETCUEBANNER, reinterpret_cast<WPARAM>(Hint), std::size(Hint)) &&
		std::wstring_view(Hint) == L"Enter name");
	Edit.SetText(L"MiXeD");
	CHECK(Edit.GetText() == L"MiXeD" && Edit.GetEditText() == L"MiXeD");
	Edit.SelectAll();
	NativeSendMessage(Edit.GetHandle(), WM_CHAR, L'z', 1);
	CHECK(Edit.GetEditText() == L"Z" && Edit.GetText() == L"MiXeD");
	Edit.CharCase = TEditCharCase::LowerCase;
	Edit.Multiline = true;
	CHECK(Edit.GetEditText() == L"Z" && Edit.GetText() == L"MiXeD");
	Edit.SelectAll();
	NativeSendMessage(Edit.GetHandle(), WM_CHAR, L'B', 1);
	CHECK(Edit.GetEditText() == L"b" && Edit.GetText() == L"MiXeD");
	Edit.Multiline = false;
	Edit.CharCase = TEditCharCase::Normal;
	Edit.TextHint = L"";
	Edit.SetText(L"committed");
	Replace(Edit, L"pending draft");
	Edit.SetSelection({ 2, 8 });
	const auto Window = Edit.GetHandle();
	const auto Changes = F.Changes;
	EditValues(Edit).Apply(Edit);
	CHECK(Edit.GetHandle() == Window && Edit.GetText() == L"committed" && Edit.GetEditText() == L"pending draft" &&
		(Edit.GetSelection() == TTextSelection{ 2, 8 }) && F.Changes == Changes);
	EditValues(Edit, { { "Multiline", true }, { "ReadOnly", true }, { "VerticalScroll", true }, { "Border", false } }).Apply(Edit);
	CHECK(Edit.GetEditText() == L"pending draft" && (Edit.GetSelection() == TTextSelection{ 2, 8 }));
	const auto Style = GetWindowLongPtrW(Edit.GetHandle(), GWL_STYLE);
	CHECK((Style & (ES_MULTILINE | ES_READONLY | WS_VSCROLL)) == (ES_MULTILINE | ES_READONLY | WS_VSCROLL) &&
		!(GetWindowLongPtrW(Edit.GetHandle(), GWL_EXSTYLE) & WS_EX_CLIENTEDGE));
	NativeSendMessage(Edit.GetHandle(), WM_CHAR, L'x', 0);
	CHECK(Edit.GetEditText() == L"pending draft" && F.Changes == Changes);
	CHECK(Throws<std::invalid_argument>(
		[&]
		{
			EditValues(Edit, { { "Multiline", false } });
		}));
	const auto CaptionChanges = F.Changes;
	EditValues(Edit, { { "Caption", std::wstring(L"one\r\ntwo") }, { "ReadOnly", false } }).Apply(Edit);
	CHECK(Edit.GetText() == L"one\r\ntwo" && NativeText(Edit.GetHandle()) == Edit.GetText() && (Edit.GetSelection() == TTextSelection{}) &&
		F.Changes == CaptionChanges + 1);
	Edit.SetText(L"committed");
	const std::wstring LongDraft = std::wstring(350, L'a') + L"\r\nnext line";
	Replace(Edit, LongDraft.c_str());
	Edit.SetSelection({ 348, 356 });
	const auto WrappedWindow = Edit.GetHandle();
	const auto DraftEvents = F.Changes;
	const auto CheckDraft = [&]
	{
		CHECK(Edit.GetText() == L"committed" && Edit.GetEditText() == LongDraft && NativeText(Edit.GetHandle()) == LongDraft);
		CHECK((Edit.GetSelection() == TTextSelection{ 348, 356 }) && F.Changes == DraftEvents && Edit.IsEditModified());
	};
	CHECK(Edit.WordWrap && !Edit.HorizontalScroll && NativeSendMessage(WrappedWindow, EM_GETLINECOUNT, 0, 0) > 2);
	Edit.HorizontalScroll = true;
	CHECK(Edit.GetHandle() == WrappedWindow && !(GetWindowLongPtrW(WrappedWindow, GWL_STYLE) & WS_HSCROLL));
	Edit.WordWrap = false;
	CHECK(NativeSendMessage(Edit.GetHandle(), EM_GETLINECOUNT, 0, 0) == 2);
	CHECK((GetWindowLongPtrW(Edit.GetHandle(), GWL_STYLE) & (ES_AUTOHSCROLL | WS_HSCROLL)) == (ES_AUTOHSCROLL | WS_HSCROLL));
	CheckDraft();
	auto Wrap = Type.PrepareEdit(Edit, std::array{ TPropertyAssignment{ "WordWrap", true } });
	Wrap.Apply();
	CHECK(Edit.WordWrap && Edit.HorizontalScroll && !(GetWindowLongPtrW(Edit.GetHandle(), GWL_STYLE) & (ES_AUTOHSCROLL | WS_HSCROLL)));
	CHECK(NativeSendMessage(Edit.GetHandle(), EM_GETLINECOUNT, 0, 0) > 2);
	CheckDraft();
	EditValues(Edit, { { "WordWrap", false }, { "HorizontalScroll", false } }).Apply(Edit);
	CHECK((GetWindowLongPtrW(Edit.GetHandle(), GWL_STYLE) & (ES_AUTOHSCROLL | WS_HSCROLL)) == ES_AUTOHSCROLL);
	CheckDraft();
	Edit.WordWrap = true;
	CheckDraft();
	Replace(Edit, L"pending\r\nlines");
	const auto Range = Edit.GetSelection();
	EditValues(Edit, { { "Multiline", false }, { "VerticalScroll", false } }).Apply(Edit);
	CHECK(Edit.HandleAllocated() && !Edit.GetMultiline() && !Edit.GetVerticalScroll() && Edit.GetEditText() == L"pending\r\nlines" &&
		Edit.GetSelection() == Range);
	EditValues(Edit, { { "Caption", std::wstring(L"cleaned") }, { "Multiline", false }, { "VerticalScroll", false } }).Apply(Edit);
	CHECK(Edit.GetText() == L"cleaned" && Edit.GetEditText() == Edit.GetText() && !Edit.GetMultiline() && !Edit.GetVerticalScroll() &&
		(Edit.GetSelection() == TTextSelection{}));
	const auto SingleWindow = Edit.GetHandle();
	EditValues(Edit, { { "Caption", std::wstring(L"new caption") }, { "WordWrap", false } }).Apply(Edit);
	CHECK(Edit.GetHandle() == SingleWindow && !Edit.WordWrap && Edit.GetText() == L"new caption");
	EditValues(Edit, { { "Caption", std::wstring(L"cleaned") }, { "WordWrap", true } }).Apply(Edit);
	CHECK(Edit.GetHandle() == SingleWindow && Edit.WordWrap);
	Replace(Edit, L"retained pending");
	Edit.SetSelection({ 1, 4 });
	const auto QuietChanges = F.Changes;
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::ReadText);
	CHECK(Throws<std::system_error>(
		[&]
		{
			Edit.Border = true;
		}));
	CHECK(Edit.GetBorder() && !Edit.HandleAllocated() && Edit.GetText() == L"cleaned" && Edit.GetEditText() == L"retained pending" &&
		(Edit.GetSelection() == TTextSelection{ 1, 4 }));
	Edit.Realize();
	CHECK(NativeText(Edit.GetHandle()) == L"retained pending" && (Edit.GetSelection() == TTextSelection{ 1, 4 }) && F.Changes == QuietChanges);
	auto Coupled =
		EditValues(Edit, { { "Caption", std::wstring(L"new\r\ncomplete") }, { "Multiline", true }, { "VerticalScroll", true }, { "Border", false } });
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::ReadText);
	CHECK(Throws<std::system_error>(
		[&]
		{
			Coupled.Apply(Edit);
		}));
	CHECK(!Edit.HandleAllocated() && Edit.GetMultiline() && Edit.GetVerticalScroll() && !Edit.GetBorder() && Edit.GetText() == L"new\r\ncomplete" &&
		Edit.GetEditText() == Edit.GetText() && (Edit.GetSelection() == TTextSelection{}));
	Edit.Realize();
	CHECK(NativeText(Edit.GetHandle()) == Edit.GetText() && F.Changes == QuietChanges);
	Replace(Edit, L"keep draft");
	Edit.SetSelection({ 1, 3 });
	const auto OldCaption = std::wstring(Edit.GetText());
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::ApplyText);
	CHECK(Throws<std::system_error>(
		[&]
		{
			Edit.SetText(L"caption only failure");
		}));
	CHECK(!Edit.HandleAllocated() && Edit.GetText() == OldCaption && Edit.GetEditText() == L"keep draft" &&
		(Edit.GetSelection() == TTextSelection{ 1, 3 }));
	Edit.Realize();
	{
		TEditCaptureActor Actor(Edit, false);
		CHECK(Throws<std::runtime_error>(
			[&]
			{
				Edit.Border = true;
			}));
		CHECK(Actor.Called);
		CHECK(!Edit.GetBorder() && !Edit.HandleAllocated() && Edit.GetText() == OldCaption && Edit.GetEditText() == L"keep draft" &&
			(Edit.GetSelection() == TTextSelection{ 1, 3 }));
	}
	Edit.Realize();
	{
		TEditCaptureActor Actor(Edit, true);
		CHECK(Throws<std::logic_error>(
			[&]
			{
				Edit.Border = true;
			}));
		CHECK(Actor.Called);
		CHECK(!Edit.GetBorder() && Edit.HandleAllocated() && Edit.GetText() == L"superseding population" &&
			NativeText(Edit.GetHandle()) == Edit.GetText());
	}
	Notify(F, Edit.GetHandle(), EN_MAXTEXT);
	CHECK(Edit.GetEditStatus() == TTextEditStatus::InputLimited);
	NativeSendMessage(Edit.GetHandle(), WM_IME_STARTCOMPOSITION, 0, 0);
	CHECK(Edit.GetEditStatus() == TTextEditStatus::Composing);
	const auto LimitedWindow = Edit.GetHandle();
	const auto LimitedChanges = F.Changes;
	EditValues(Edit).Apply(Edit);
	CHECK(Edit.GetHandle() == LimitedWindow && Edit.GetEditStatus() == TTextEditStatus::Composing);
	Edit.Border = true;
	CHECK(Edit.GetEditStatus() == TTextEditStatus::InputLimited && F.Changes == LimitedChanges);
	Edit.SetText(Edit.GetText());
	CHECK(Edit.GetEditStatus() == TTextEditStatus::Ready);
	Replace(Edit, L"Native undo history");
	CHECK(NativeSendMessage(Edit.GetHandle(), EM_CANUNDO, 0, 0));
	const auto UndoChanges = F.Changes;
	Edit.Border = false;
	CHECK(!NativeSendMessage(Edit.GetHandle(), EM_CANUNDO, 0, 0) && Edit.GetEditText() == L"Native undo history" && F.Changes == UndoChanges &&
		!F.App.GetLastException());
	Edit.SetMaxLength(0);
	CHECK(Edit.GetMultiline() && Edit.GetMaxLength() == 0 && NativeSendMessage(Edit.GetHandle(), EM_GETLIMITTEXT, 0, 0) == UINT_MAX);
	const std::wstring Large(40000, L'x');
	EditValues(Edit, { { "Caption", Large }, { "MaxLength", std::int64_t{ 50000 } } }).Apply(Edit);
	CHECK(Edit.GetText() == Large && NativeText(Edit.GetHandle()) == Large && NativeSendMessage(Edit.GetHandle(), EM_GETLIMITTEXT, 0, 0) == 50000 &&
		F.Changes == UndoChanges + 1);
	Edit.SetText(L"short");
	Replace(Edit, L"retained longer draft");
	const auto CapacityWindow = Edit.GetHandle();
	Edit.SetMaxLength(5);
	CHECK(Edit.GetMaxLength() == 5 && Edit.GetHandle() == CapacityWindow && Edit.GetEditText() == L"retained longer draft");
	const auto DraftChanges = F.Changes;
	EditValues(Edit, { { "Caption", std::wstring(L"tiny") }, { "MaxLength", std::int64_t{ 4 } } }).Apply(Edit);
	CHECK(Edit.GetText() == L"tiny" && Edit.GetEditText() == L"tiny" && NativeText(Edit.GetHandle()) == L"tiny" &&
		NativeSendMessage(Edit.GetHandle(), EM_GETLIMITTEXT, 0, 0) == 4 && F.Changes == DraftChanges + 1);
	EditValues(Edit,
		{ { "Caption", std::wstring(L"baseline") }, { "Multiline", false }, { "VerticalScroll", false }, { "ReadOnly", false }, { "Border", true },
			{ "AutoHideVerticalScroll", false }, { "MaxLength", std::int64_t{ 32767 } } })
		.Apply(Edit);
	const auto PreparedWindow = Edit.GetHandle();
	const auto PreparedChanges = F.Changes;
	auto CaptionWrite = Type.PrepareEdit(Edit, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"prepared caption") } });
	CHECK(Edit.GetText() == L"baseline" && CaptionWrite.IsCurrent());
	CaptionWrite.Apply();
	CHECK(CaptionWrite.WasPublished() && Edit.GetHandle() == PreparedWindow && Edit.GetText() == L"prepared caption" &&
		Edit.GetEditText() == Edit.GetText() && NativeText(Edit.GetHandle()) == Edit.GetText() && F.Changes == PreparedChanges + 1);
	Replace(Edit, L"retained draft");
	Edit.SetSelection({ 2, 5 });
	const auto CurrentChanges = F.Changes;
	auto CapacityWrite = Type.PrepareEdit(
		Edit, std::array{ TPropertyAssignment{ "MaxLength", std::int64_t{ 50000 } }, TPropertyAssignment{ "AutoHideVerticalScroll", true } });
	CapacityWrite.Apply();
	CHECK(CapacityWrite.WasPublished() && Edit.GetHandle() == PreparedWindow && Edit.GetText() == L"prepared caption" &&
		Edit.GetEditText() == L"retained draft" && (Edit.GetSelection() == TTextSelection{ 2, 5 }) &&
		NativeSendMessage(Edit.GetHandle(), EM_GETLIMITTEXT, 0, 0) == 50000 && Edit.GetAutoHideVerticalScroll() && F.Changes == CurrentChanges);
	auto StyleWrite = Type.PrepareEdit(Edit,
		std::array{ TPropertyAssignment{ "Caption", std::wstring(L"one\r\ntwo") }, TPropertyAssignment{ "Multiline", true },
			TPropertyAssignment{ "VerticalScroll", true }, TPropertyAssignment{ "Border", false },
			TPropertyAssignment{ "MaxLength", std::int64_t{ 64 } } });
	StyleWrite.Apply();
	CHECK(StyleWrite.WasPublished() && Edit.HandleAllocated() && Edit.GetMultiline() && Edit.GetVerticalScroll() && !Edit.GetBorder() &&
		Edit.GetMaxLength() == 64 && Edit.GetText() == L"one\r\ntwo" && Edit.GetEditText() == Edit.GetText() &&
		NativeText(Edit.GetHandle()) == Edit.GetText() && (Edit.GetSelection() == TTextSelection{}) && F.Changes == CurrentChanges + 1);
	Edit.SetText(L"single configured");
	auto StaleDraft = Type.PrepareEdit(Edit, std::array{ TPropertyAssignment{ "ReadOnly", true } });
	Replace(Edit, L"user\r\ndraft");
	CHECK(!StaleDraft.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				StaleDraft.Apply();
			}) &&
		!StaleDraft.WasPublished() && !Edit.GetReadOnly() && Edit.GetEditText() == L"user\r\ndraft");
	auto SingleLine = Type.PrepareEdit(Edit, std::array{ TPropertyAssignment{ "Multiline", false }, TPropertyAssignment{ "VerticalScroll", false } });
	SingleLine.Apply();
	CHECK(Edit.HandleAllocated() && !Edit.GetMultiline() && Edit.GetEditText() == L"user\r\ndraft");
	Edit.SetSelection({ 0, 1 });
	auto StaleCaret = Type.PrepareEdit(Edit, std::array{ TPropertyAssignment{ "Border", true } });
	NativeSendMessage(Edit.GetHandle(), EM_SETSEL, 1, 2);
	CHECK(!StaleCaret.IsCurrent() &&
		Throws<std::logic_error>(
			[&]
			{
				StaleCaret.Apply();
			}) &&
		!Edit.GetBorder());
	auto Background = Type.PrepareEdit(Edit, std::array{ TPropertyAssignment{ "BackgroundColor", TColorValue{ TSystemColor::ControlFace } } });
	Replace(Edit, L"new draft");
	CHECK(Background.IsCurrent());
	Background.Apply();
	CHECK(Background.WasPublished() && Edit.GetBackgroundColor() == TColorValue{ TSystemColor::ControlFace } && Edit.GetEditText() == L"new draft");
	auto FailedProjection = Type.PrepareEdit(
		Edit, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"committed failure") }, TPropertyAssignment{ "ReadOnly", true } });
	const auto FailureChanges = F.Changes;
	Detail::TWidgetTestAccess::Fail(Detail::TWidgetFault::ReadText);
	CHECK(Throws<std::system_error>(
			  [&]
			  {
				  FailedProjection.Apply();
			  }) &&
		FailedProjection.WasPublished() && !Edit.HandleAllocated() && Edit.GetText() == L"committed failure" &&
		Edit.GetEditText() == Edit.GetText() && Edit.GetReadOnly());
	Edit.Realize();
	CHECK(NativeText(Edit.GetHandle()) == L"committed failure" && F.Changes == FailureChanges);
	Edit.SetReadOnly(false);
	const auto BeforeRefusal = Edit.GetHandle();
	{
		TEditCaptureActor Actor(Edit, false);
		CHECK(Throws<std::runtime_error>(
			[&]
			{
				Type.PrepareEdit(Edit, std::array{ TPropertyAssignment{ "Border", true } });
			}));
		CHECK(Actor.Called && Edit.GetHandle() == BeforeRefusal && !Edit.GetBorder() && Edit.GetText() == L"committed failure");
	}
	{
		TEditCaptureActor Actor(Edit, true);
		CHECK(Throws<std::logic_error>(
			[&]
			{
				Type.PrepareEdit(Edit, std::array{ TPropertyAssignment{ "Border", true } });
			}));
		CHECK(Actor.Called && Edit.GetHandle() == BeforeRefusal && !Edit.GetBorder() && Edit.GetText() == L"superseding population");
	}
	CHECK(!F.App.GetLastException());
	const auto BaseChanges = F.Changes;
	auto ThroughBase = TControl::StaticClass().PrepareEdit(Edit, std::array{ TPropertyAssignment{ "Caption", std::wstring(L"effective caption") } });
	ThroughBase.Apply();
	CHECK(
		ThroughBase.WasPublished() && Edit.GetText() == L"effective caption" && Edit.GetEditText() == Edit.GetText() && F.Changes == BaseChanges + 1);
	std::printf(
		"PREPARED_TEXT_STYLE caption_same_window=1 capacity_retains_draft=1 group_atomic=1 stale_input=1 background_independent=1 committed_native_failure=1 caret_refusal=1 newer_preserved=1\n");
}

void UnattachedDesignEdit(TFixture& F)
{
	auto Edit = MakeComponent<TTextEdit>(TConstructionContext(F.Ui, TConstructionMode::Design()));
	Edit->Parent = F.Shell.get();
	Edit->SetGeometry(Dcl::TChildGeometry{ { 300, 190 }, 200, 24 });
	Edit->SetText(L"Design caption");
	unsigned Calls = 0;
	for (auto* Event : { &Edit->GetOnEditChange(), &Edit->GetOnAccept(), &Edit->GetOnCancel() })
		Event->BindRuntime(*F.Shell,
			[&](TComponent&)
			{
				++Calls;
			});
	Edit->Realize();
	const auto AssertQuiet = [&]
	{
		CHECK(Edit->GetMode() == TCreationMode::Design && Edit->GetText() == L"Design caption" && Edit->GetEditText() == Edit->GetText() &&
			NativeText(Edit->GetHandle()) == Edit->GetText() && Edit->GetEditStatus() == TTextEditStatus::Ready && Calls == 0 &&
			!F.App.GetLastException());
	};
	AssertQuiet();
	for (auto Message : { WM_CHAR, WM_KEYDOWN, WM_SYSKEYDOWN, WM_IME_STARTCOMPOSITION, WM_IME_COMPOSITION, WM_IME_ENDCOMPOSITION, WM_IME_CHAR,
			 WM_IME_KEYDOWN, WM_IME_KEYUP, WM_CUT, WM_COPY, WM_PASTE, WM_CLEAR, WM_UNDO, WM_CONTEXTMENU })
	{
		NativeSendMessage(Edit->GetHandle(), Message, L'x', 0);
		AssertQuiet();
	}
	NativeSendMessage(Edit->GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"forbidden"));
	for (auto Code : { EN_CHANGE, EN_MAXTEXT, EN_ERRSPACE })
	{
		Notify(F, Edit->GetHandle(), Code);
		AssertQuiet();
	}
	Edit->RequestAccept();
	Edit->CancelEdit();
	AssertQuiet();
	CHECK(!(GetWindowLongPtrW(Edit->GetHandle(), GWL_STYLE) & ES_READONLY));
	Edit->SetBackgroundColor(TSystemColor::ControlFace);
	CHECK(Edit->GetBackgroundColor() == TColorValue{ TSystemColor::ControlFace });
	Edit->SetMaxLength(INT_MAX);
	CHECK(Edit->GetMaxLength() == INT_MAX && NativeSendMessage(Edit->GetHandle(), EM_GETLIMITTEXT, 0, 0) == INT_MAX - 1);
	Edit->SetMaxLength(128);
	CHECK(Edit->GetMaxLength() == 128 && NativeSendMessage(Edit->GetHandle(), EM_GETLIMITTEXT, 0, 0) == 128);
	Edit->SetMaxLength(3);
	CHECK(Edit->GetMaxLength() == 3 && Edit->GetText() == L"Design caption");
	Edit->SetBackgroundColor(TSystemColor::Window);
	Edit->Align = TAlign::Client;
	Edit->LayoutOrder = 1;
	Edit->MinWidth = 1;
	Edit->MinHeight = 1;
	CHECK(Edit->GetAlign() == TAlign::Client && Edit->GetLayoutOrder() == 1 && Edit->GetMinWidth() == 1 && Edit->GetMinHeight() == 1);
	AssertQuiet();
	const auto Old = Edit->GetHandle();
	CHECK(PostMessageW(Old, WM_CHAR, L'z', 0));
	CHECK(PostMessageW(Old, WM_IME_COMPOSITION, 0, 0));
	Edit->Border = false;
	AssertQuiet();
	MSG Pending{};
	CHECK(!PeekMessageW(&Pending, Old, WM_CHAR, WM_CHAR, PM_NOREMOVE));
	CHECK(!PeekMessageW(&Pending, Old, WM_IME_STARTCOMPOSITION, WM_IME_COMPOSITION, PM_NOREMOVE));
	Edit->RecreateHandle();
	AssertQuiet();
	GUITHREADINFO Gui{ sizeof(Gui) };
	CHECK(GetGUIThreadInfo(GetCurrentThreadId(), &Gui) && !(Gui.flags & GUI_INMENUMODE));
	Edit->Align = TAlign::None;
	Edit->SetGeometry(Dcl::TChildGeometry{ { 300, 190 }, 200, 24 });
	Edit->Multiline = true;
	Edit->VerticalScroll = true;
	Edit->AutoHideVerticalScroll = true;
	CHECK(!(GetWindowLongPtrW(Edit->GetHandle(), GWL_STYLE) & WS_VSCROLL));
	Edit->SetText(L"Design\r\nmultiline\r\noverflow");
	CHECK(GetWindowLongPtrW(Edit->GetHandle(), GWL_STYLE) & WS_VSCROLL);
	NativeSendMessage(Edit->GetHandle(), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"forbidden"));
	CHECK(Edit->GetEditText() == L"Design\r\nmultiline\r\noverflow" && Calls == 0);
	Edit->SetText(L"Design caption");
	CHECK(!(GetWindowLongPtrW(Edit->GetHandle(), GWL_STYLE) & WS_VSCROLL));
	Edit->RecreateHandle();
	CHECK(Edit->GetAutoHideVerticalScroll() && !(GetWindowLongPtrW(Edit->GetHandle(), GWL_STYLE) & WS_VSCROLL) && Calls == 0);
	Edit->Parent = nullptr;
	CHECK(!Edit->HandleAllocated());
}
