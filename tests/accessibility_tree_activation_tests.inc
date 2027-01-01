struct TAccessibleTreeActivationTag
{
};

bool TreeActivationObservation(const Detail::TNativeAccessibilityTestAccess::TObservation& O) noexcept
{
	return TAccessiblePublicationTrace::Automation(O) || std::string_view(O.Event) == "property-raise" ||
		std::string_view(O.Event) == "property-raised";
}

struct TTreeActivationReentry
{
	TTreeView& Tree;
	bool Fired = false;
	UINT Enclosing = 0;
	UINT RequiredMessage = 0;
	std::exception_ptr Error;

	explicit TTreeActivationReentry(TTreeView& C, UINT Required = 0)
		: Tree(C)
		, RequiredMessage(Required)
	{
		CHECK(SetWindowSubclass(C.GetHandle(), Procedure, 0x7B2, reinterpret_cast<DWORD_PTR>(this)));
	}

	~TTreeActivationReentry()
	{
		CHECK(RemoveWindowSubclass(Tree.GetHandle(), Procedure, 0x7B2));
	}

	static LRESULT CALLBACK Procedure(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		auto& S = *reinterpret_cast<TTreeActivationReentry*>(Data);
		const auto Previous = S.Enclosing;
		if (Message == WM_SETFOCUS || Message == WM_KEYDOWN || Message == WM_LBUTTONDBLCLK || Message == TVM_SELECTITEM || Message == TVM_EXPAND)
			S.Enclosing = Message;
		const auto Result = DefSubclassProc(Window, Message, W, L);
		if (Message == TVM_GETITEMRECT && !S.Fired && (!S.RequiredMessage || S.Enclosing == S.RequiredMessage))
		{
			S.Fired = true;
			std::printf("TREE_ACTIVATION_ABA_GETTER enclosing_message=%u focus=%p tree=%p\n", S.Enclosing, GetFocus(), Window);
			try
			{
				S.Tree.SetEnabled(false);
				S.Tree.SetEnabled(true);
			}
			catch (...)
			{
				S.Error = std::current_exception();
			}
		}
		S.Enclosing = Previous;
		return Result;
	}
};
