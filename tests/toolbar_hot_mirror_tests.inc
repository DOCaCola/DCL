struct TToolbarHotMirrorObserver
{
	HWND Root, Toolbar;
	unsigned LeavesWorking = 0;

	static LRESULT CALLBACK Observe(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TToolbarHotMirrorObserver*>(Data);
		if (Message == WM_NOTIFY)
		{
			const auto& Header = *reinterpret_cast<NMHDR*>(L);
			if (Header.hwndFrom == S.Toolbar && Header.code == TBN_HOTITEMCHANGE)
			{
				const auto& Hot = *reinterpret_cast<NMTBHOTITEM*>(L);
				if ((Hot.dwFlags & HICF_LEAVING) && Access::NativeState(S.Toolbar).Working)
					++S.LeavesWorking;
			}
		}
		if (Message == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Observe, Id);
		return DefSubclassProc(Window, Message, W, L);
	}

	explicit TToolbarHotMirrorObserver(TFixture& F)
		: Root(F.Form->GetHandle())
		, Toolbar(F.Toolbar.GetHandle())
	{
		CHECK(SetWindowSubclass(Root, Observe, 0x7C3, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TToolbarHotMirrorObserver()
	{
		CHECK(RemoveWindowSubclass(Root, Observe, 0x7C3));
	}
};

std::optional<std::size_t> NativeToolbarHotIndex(TToolBar& Bar, LRESULT* RawIndex = nullptr, int* Command = nullptr)
{
	const auto Index = NativeSendMessage(Bar.GetHandle(), TB_GETHOTITEM, 0, 0);
	if (RawIndex)
		*RawIndex = Index;
	if (Command)
		*Command = -1;
	if (Index < 0)
		return {};
	TBBUTTON Button{};
	CHECK(NativeSendMessage(Bar.GetHandle(), TB_GETBUTTON, Index, reinterpret_cast<LPARAM>(&Button)));
	if (Command)
		*Command = Button.idCommand;
	for (std::size_t I = 0; I < Bar.GetItemCount(); ++I)
		if (Bar.GetItem(I).GetStyle() != TToolBarButtonStyle::Separator && Bar.GetItem(I).GetNativeCommandId() == Button.idCommand)
			return I;
	return {};
}

void ToolbarHotGatedLeave()
{
	TFixture F;
	auto& Item = F.Toolbar.AddItem(TToolBarButtonStyle::Push);
	Item.SetLocalCaption(L"Hot item");
	F.Toolbar.SetAlign(TAlign::Top);
	auto& Body = F.Form->Create<TCustomProbe>();
	Body.Parent = F.Form.get();
	Body.SetAlign(TAlign::Client);
	F.Realize();
	const auto Window = F.Toolbar.GetHandle();
	const auto Original = reinterpret_cast<HFONT>(NativeSendMessage(Window, WM_GETFONT, 0, 0));
	LOGFONTW Description{};
	CHECK(GetObjectW(Original, sizeof(Description), &Description) == sizeof(Description));
	Description.lfHeight = -40;
	const auto Large = CreateFontIndirectW(&Description);
	CHECK(Large);

	struct TRestore
	{
		TFixture& F;
		TCustomProbe& Body;
		HFONT Original, Large;

		~TRestore()
		{
			Body.OnResize = {};
			if (F.Toolbar.HandleAllocated())
				::SendMessageW(F.Toolbar.GetHandle(), WM_SETFONT, reinterpret_cast<WPARAM>(Original), FALSE);
			CHECK(DeleteObject(Large));
		}
	} Restore{ F, Body, Original, Large };

	unsigned Events = 0;
	bool Outside = true;
	F.Toolbar.GetOnHotItemChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Events;
			Outside &= !Access::NativeState(Window).Working;
		});
	const auto Hover = [&]
	{
		const auto R = Detail::PixelBoundsToRect(F.Toolbar.GetItemRect(0).value());
		NativeSendMessage(Window, WM_MOUSEMOVE, 0, MAKELPARAM((R.left + R.right) / 2, (R.top + R.bottom) / 2));
	};
	Hover();
	CHECK(F.Toolbar.GetHotItem() == 0 && NativeToolbarHotIndex(F.Toolbar) == 0);
	Events = 0;
	NativeSendMessage(Window, WM_MOUSELEAVE, 0, 0);
	CHECK(!F.Toolbar.GetHotItem() && !NativeToolbarHotIndex(F.Toolbar) && Events == 1);
	Hover();
	Events = 0;
	bool Fired = false, Working = false, ImmediateMirror = false;
	unsigned During = 0;
	Body.OnResize = [&]
	{
		if (Fired)
			return;
		Fired = true;
		Working = Access::NativeState(Window).Working;
		Hover();
		NativeSendMessage(Window, WM_MOUSELEAVE, 0, 0);
		const auto Native = NativeToolbarHotIndex(F.Toolbar), Stored = F.Toolbar.GetHotItem();
		ImmediateMirror = !Native && Stored == Native;
		During = Events;
		std::printf("TOOLBAR_HOT_GATED_LEAVE working=%d native=%lld dcl=%lld events_during=%u\n", Working,
			Native ? static_cast<long long>(*Native) : -1, Stored ? static_cast<long long>(*Stored) : -1, During);
	};
	NativeSendMessage(Window, WM_SETFONT, reinterpret_cast<WPARAM>(Large), FALSE);
	Body.OnResize = {};
	CHECK(Fired && Working && ImmediateMirror && During == 0 && Events == 1 && Outside &&
		F.Toolbar.GetHotItem() == NativeToolbarHotIndex(F.Toolbar) && !F.App.GetLastException());
	std::printf(
		"TOOLBAR_HOT_GATED_RESULT fired=%d working=%d immediate_mirror=%d events=%u outside=%d\n", Fired, Working, ImmediateMirror, Events, Outside);
}

void ToolbarHotMirror()
{
	TFixture F;
	auto& First = F.Toolbar.AddItem(TToolBarButtonStyle::Check);
	First.SetLocalCaption(L"First");
	auto& Second = F.Toolbar.AddItem(TToolBarButtonStyle::Push);
	Second.SetLocalCaption(L"Second");
	F.Realize();
	TToolbarHotMirrorObserver Observer(F);
	const auto SetHot = [&](std::size_t Index)
	{
		NativeSendMessage(F.Toolbar.GetHandle(), TB_SETHOTITEM, Index, 0);
		CHECK(F.Toolbar.GetHotItem() == Index && NativeToolbarHotIndex(F.Toolbar) == Index);
	};
	SetHot(0);
	unsigned Events = 0;
	bool CallbackOutsideWorking = true, CallbackMatches = true;
	const char* Phase = "rebuild";
	F.Toolbar.GetOnHotItemChange().BindRuntime(*F.Form,
		[&](TComponent&)
		{
			++Events;
			const auto Working = Access::NativeState(F.Toolbar.GetHandle()).Working;
			LRESULT Index = -1;
			int Command = -1;
			const auto Native = NativeToolbarHotIndex(F.Toolbar, &Index, &Command), Stored = F.Toolbar.GetHotItem();
			CallbackOutsideWorking &= !Working;
			CallbackMatches &= Stored == Native;
			std::printf("TOOLBAR_HOT_CALLBACK phase=%s event=%u native_index=%lld native_id=%d mapped=%lld dcl=%lld working=%d\n", Phase, Events,
				static_cast<long long>(Index), Command, Native ? static_cast<long long>(*Native) : -1, Stored ? static_cast<long long>(*Stored) : -1,
				Working);
		});
	First.SetLocalCaption(L"First rebuilt caption");
	const auto Native = NativeToolbarHotIndex(F.Toolbar), Stored = F.Toolbar.GetHotItem();
	std::printf(
		"TOOLBAR_HOT_MIRROR_REBUILD native=%lld dcl=%lld leaving_while_working=%u events=%u callback_outside_working=%d callback_matches=%d\n",
		Native ? static_cast<long long>(*Native) : -1, Stored ? static_cast<long long>(*Stored) : -1, Observer.LeavesWorking, Events,
		CallbackOutsideWorking, CallbackMatches);
	CHECK(!Native && Stored == Native && Events == 1 && CallbackOutsideWorking && CallbackMatches);
	if (Failures)
		throw TScenarioFailure{};
	Phase = "arm-same";
	SetHot(0);
	Events = 0;
	CallbackOutsideWorking = true;
	CallbackMatches = true;
	Observer.LeavesWorking = 0;
	Phase = "same";
	First.SetLocalChecked(true);
	CHECK(NativeToolbarHotIndex(F.Toolbar) == 0 && F.Toolbar.GetHotItem() == 0 && Events == 0 && Observer.LeavesWorking == 0);
	Phase = "arm-move";
	SetHot(1);
	Events = 0;
	CallbackOutsideWorking = true;
	CallbackMatches = true;
	Observer.LeavesWorking = 0;
	const auto Id = Second.GetNativeCommandId();
	const auto BeforeMove = F.Toolbar.GetHotItem();
	Phase = "move";
	F.Toolbar.Erase(First);
	CHECK(Second.GetNativeCommandId() == Id && &F.Toolbar.GetItem(0) == &Second);
	LRESULT NativeIndex = -1;
	int NativeId = -1;
	const auto Mapped = NativeToolbarHotIndex(F.Toolbar, &NativeIndex, &NativeId);
	const auto AfterMove = F.Toolbar.GetHotItem();
	std::printf(
		"TOOLBAR_HOT_MOVED before_dcl=%lld after_dcl=%lld native_index=%lld native_id=%d mapped=%lld moved_id=%u events=%u rule2_expected=%u outside=%d callback_matches=%d\n",
		BeforeMove ? static_cast<long long>(*BeforeMove) : -1, AfterMove ? static_cast<long long>(*AfterMove) : -1,
		static_cast<long long>(NativeIndex), NativeId, Mapped ? static_cast<long long>(*Mapped) : -1, Id, Events, BeforeMove != Mapped ? 1u : 0u,
		CallbackOutsideWorking, CallbackMatches);
	CHECK(AfterMove == Mapped);
	CHECK(Events == 1);
	CHECK(CallbackOutsideWorking);
	CHECK(CallbackMatches);
	CHECK(!IsWindowVisible(F.Form->GetHandle()) && !F.App.GetLastException());
	if (!Failures)
		std::printf(
			"TOOLBAR_HOT_MIRROR rebuild=1 observed_leaves_working=%u native_mapped=1 event_once_after_working=1 same_path_quiet=1 moved_command_id=1 hidden=1\n",
			Observer.LeavesWorking);
}
