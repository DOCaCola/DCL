namespace Detail
{
	void TWidgetAccess::PrepareTextScroll(TTextEdit& C, bool Force)
	{
		const auto S = C.Widget_;
		if (!Force && !C.AutoHideVerticalScroll_ && !S->ScrollManaged)
			return;
		if (S->ScrollRevision == UINT64_MAX)
			throw std::overflow_error("Edit scrollbar revision exhausted.");
		if (!C.Handle_ || !TLayoutAccess::Ready(C) || (C.Design_ && C.Design_->Building))
			return;
		auto Prepared = TLayoutAccess::PrepareChange(C);
		TLayoutAccess::PrepareRequests(C, false);
		Prepared.Install();
	}

	void TWidgetAccess::RequestTextScroll(TTextEdit& C)
	{
		const auto S = C.Widget_;
		if (!C.AutoHideVerticalScroll_ && !S->ScrollManaged)
		{
			S->ScrollDirty = false;
			return;
		}
		if (S->ScrollRevision == UINT64_MAX)
			throw std::overflow_error("Edit scrollbar revision exhausted.");
		++S->ScrollRevision;
		S->ScrollDirty = true;
		if (C.Handle_ && TLayoutAccess::Ready(C))
			TLayoutAccess::RequestProjection(C);
	}

	bool TWidgetAccess::TextScrollActive(const TTextEdit& C)
	{
		return (C.AutoHideVerticalScroll_ || C.Widget_->ScrollManaged) && (C.Widget_->ScrollArranging || C.Widget_->ScrollDirty);
	}

	bool TWidgetAccess::ClientDependentIntrinsic(const TTextEdit& C)
	{
		return C.AutoHideVerticalScroll_ && C.VerticalScroll_;
	}

	void TWidgetAccess::ArrangeTextScroll(TTextEdit& C)
	{
		const auto S = C.Widget_;
		if (!C.Handle_ || !TLayoutAccess::Ready(C) || S->ScrollArranging || (!C.AutoHideVerticalScroll_ && !S->ScrollManaged))
			return;
		const auto Basis = TLayoutAccess::Basis(C);
		const auto Generation = S->Generation, Revision = S->ScrollRevision;
		const auto Window = C.Handle_;
		const auto Current = [&]
		{
			return TLayoutAccess::Current(Basis) && S->Self.Get() == &C && C.Widget_ == S && S->Generation == Generation &&
				S->ScrollRevision == Revision;
		};
		RECT Outer{}, Before{};
		if (!GetWindowRect(Window, &Outer) || !GetClientRect(Window, &Before))
			NativeError("Edit scrollbar bounds");
		const SIZE Extent{ Outer.right - Outer.left, Outer.bottom - Outer.top };
		const auto Dpi = GetDpiForWindow(Window);
		if (!S->ScrollDirty && Extent.cx == S->ScrollOuter.cx && Extent.cy == S->ScrollOuter.cy && Dpi == S->ScrollDpi)
			return;
		S->ScrollDirty = true;
		S->ScrollArranging = true;

		struct TActive
		{
			std::shared_ptr<TWidgetState> State;

			~TActive()
			{
				State->ScrollArranging = false;
			}
		} Active{ S };

		bool Changed = false;
		{
			TWidgetSuppression Quiet(S);
			++C.Suppressed_;

			struct TResizeSuppression
			{
				TComponentRef<TTextEdit> Control;

				~TResizeSuppression()
				{
					if (auto* Live = Control.Get())
						--Live->Suppressed_;
				}
			} Suppression{ TComponentRef<TTextEdit>(C) };

			const auto Send = [&](UINT M, WPARAM W = 0, LPARAM L = 0)
			{
				return CallbackSendMessage(Window, M, W, L);
			};
			const auto Visible = [&](bool Show)
			{
				if (((GetWindowLongPtrW(Window, GWL_STYLE) & WS_VSCROLL) != 0) != Show)
				{
					if (!ShowScrollBar(Window, SB_VERT, Show))
						NativeError("Edit scrollbar visibility");
					if (!Current())
						return false;
					if (((GetWindowLongPtrW(Window, GWL_STYLE) & WS_VSCROLL) != 0) != Show)
						throw std::runtime_error("Native edit scrollbar visibility differs.");
				}
				return Current();
			};
			const auto FirstLine = Send(EM_GETFIRSTVISIBLELINE);
			if (!Current())
				return;
			const auto FirstCharacter = C.Multiline_ ? Send(EM_LINEINDEX, FirstLine) : 0;
			if (!Current())
				return;
			const bool Automatic = ClientDependentIntrinsic(C);
			bool Show = C.VerticalScroll_;
			LONG LineHeight = 0;
			if (C.Multiline_)
			{
				const auto Dc = GetDC(Window);
				if (!Dc)
					NativeError("Edit scrollbar metrics DC");

				struct TDc
				{
					HWND Window;
					HDC Dc;

					~TDc()
					{
						if (!ReleaseDC(Window, Dc))
							FatalNativeCleanup();
					}
				} DcGuard{ Window, Dc };

				TNativeDcState Saved(Dc);
				auto Font = TNativeFontAccess::Select(C, Dc);
				TEXTMETRICW Metrics{};
				if (!GetTextMetricsW(Dc, &Metrics))
					NativeError("Edit scrollbar line metrics");
				if (Metrics.tmHeight <= 0)
					throw std::runtime_error("Invalid native edit line metrics.");
				LineHeight = Metrics.tmHeight;
			}
			if (Automatic)
			{
				if (!Visible(false))
					return;
				const auto Lines = Send(EM_GETLINECOUNT);
				if (!Current())
					return;
				RECT Format{};
				Send(EM_GETRECT, 0, reinterpret_cast<LPARAM>(&Format));
				if (!Current())
					return;
				if (Lines < 1)
					throw std::runtime_error("Invalid native edit line count.");
				Show = !S->Draft.empty() && static_cast<std::int64_t>(Lines) * LineHeight > static_cast<std::int64_t>(Format.bottom) - Format.top;
			}
			if (!Visible(Show))
				return;
			if (C.Multiline_ && FirstCharacter >= 0)
			{
				const auto Line = Send(EM_LINEFROMCHAR, FirstCharacter);
				if (!Current())
					return;
				const auto Lines = Send(EM_GETLINECOUNT);
				if (!Current())
					return;
				RECT Format{};
				Send(EM_GETRECT, 0, reinterpret_cast<LPARAM>(&Format));
				if (!Current())
					return;
				const auto Page = (std::max)(LRESULT{ 1 }, static_cast<LRESULT>((Format.bottom - Format.top) / LineHeight));
				const auto Last = (std::max)(LRESULT{ 0 }, Lines - Page);
				const auto Target = Show ? (std::min)(Line, Last) : 0;
				const auto Actual = Send(EM_GETFIRSTVISIBLELINE);
				if (!Current())
					return;
				if (Target != Actual)
				{
					Send(EM_LINESCROLL, 0, Target - Actual);
					if (!Current())
						return;
				}
			}
			RECT After{};
			if (!GetClientRect(Window, &After))
				NativeError("Edit final scrollbar bounds");
			Changed = !EqualRect(&Before, &After);
			S->ScrollManaged = Automatic;
			S->ScrollDirty = false;
			S->ScrollOuter = Extent;
			S->ScrollDpi = Dpi;
		}
		S->ScrollArranging = false;
		if (Current() && !C.Suppressed_ && !TFormAccess::PresentationDeliveryHeld(C) && !C.NativeState_->SizingIntrinsic)
			TLayoutAccess::NativeMessage(C, Changed);
	}
}
