namespace Detail
{
	class TNativeDesignInput final : public TDesignInputQuery
	{
	public:
		TNativeDesignInput(UINT Id, bool Surface, bool Color)
			: Message(Id)
			, Attached(Surface)
			, ProjectingColor(Color)
		{
		}

	private:
		UINT Message;
		bool Attached, ProjectingColor;

		bool Blocks(const TButtonControl&) const override
		{
			return (!Attached && WidgetUserInput(Message)) || Message == BM_CLICK || Message == BM_SETSTATE || Message == BM_SETCHECK;
		}

		bool Blocks(const TListView&) const override
		{
			return !ProjectingColor && ((!Attached && WidgetUserInput(Message)) || TCollectionAccess::ListRawMutation(Message));
		}

		bool Blocks(const TTreeView&) const override
		{
			return !ProjectingColor && ((!Attached && WidgetUserInput(Message)) || TCollectionAccess::TreeRawMutation(Message));
		}

		bool Blocks(const TDateTimePicker&) const override
		{
			return WidgetUserInput(Message) || Message == WM_GETDLGCODE || Message == DTM_SETSYSTEMTIME || Message == DTM_SETRANGE ||
				Message == DTM_SETFORMATW || Message == DTM_SETFORMATA;
		}

		bool Blocks(const TMonthCalendar&) const override
		{
			return WidgetUserInput(Message) || Message == WM_GETDLGCODE || Message == MCM_SETCURSEL || Message == MCM_SETSELRANGE ||
				Message == MCM_SETRANGE || Message == MCM_SETCURRENTVIEW || Message == MCM_SETFIRSTDAYOFWEEK || Message == MCM_SETMAXSELCOUNT ||
				Message == MCM_SETDAYSTATE;
		}

		bool Blocks(const TTrackBar&) const override
		{
			switch (Message)
			{
				case TBM_SETPOS:
				case TBM_SETRANGEMIN:
				case TBM_SETRANGEMAX:
				case TBM_SETRANGE:
				case TBM_SETSEL:
				case TBM_SETSELSTART:
				case TBM_SETSELEND:
				case TBM_SETTIC:
				case TBM_CLEARTICS:
				case TBM_SETTICFREQ:
				case TBM_SETLINESIZE:
				case TBM_SETPAGESIZE:
					return true;
				default:
					return WidgetUserInput(Message) || Message == WM_GETDLGCODE;
			}
		}

		bool Blocks(const TProgressBar&) const override
		{
			switch (Message)
			{
				case PBM_SETPOS:
				case PBM_DELTAPOS:
				case PBM_STEPIT:
				case PBM_SETSTEP:
				case PBM_SETRANGE:
				case PBM_SETRANGE32:
				case PBM_SETMARQUEE:
				case PBM_SETSTATE:
					return true;
				default:
					return WidgetUserInput(Message) || Message == WM_GETDLGCODE;
			}
		}

		bool Blocks(const TScrollBar&) const override
		{
			switch (Message)
			{
				case SBM_SETPOS:
				case SBM_SETRANGE:
				case SBM_SETRANGEREDRAW:
				case SBM_SETSCROLLINFO:
				case SBM_ENABLE_ARROWS:
					return true;
				default:
					return WidgetUserInput(Message) || Message == WM_GETDLGCODE;
			}
		}

		bool Blocks(const TUpDown&) const override
		{
			switch (Message)
			{
				case UDM_SETPOS:
				case UDM_SETPOS32:
				case UDM_SETRANGE:
				case UDM_SETRANGE32:
				case UDM_SETBUDDY:
				case UDM_SETACCEL:
					return true;
				default:
					return WidgetUserInput(Message) || Message == WM_GETDLGCODE;
			}
		}

		bool Blocks(const TToolBar&) const override
		{
			return (!Attached && TNativeControlOwnerAccess::InputMessage(Message)) || Message == TB_CHECKBUTTON || Message == TB_PRESSBUTTON ||
				Message == TB_SETSTATE || Message == TB_ENABLEBUTTON || Message == TB_HIDEBUTTON || Message == TB_INDETERMINATE;
		}

		bool Blocks(const TStatusBar&) const override
		{
			return TNativeControlOwnerAccess::InputMessage(Message) || Message == WM_SETTEXT || Message == SB_SETPARTS || Message == SB_SETTEXTW ||
				Message == SB_SETTEXTA || Message == SB_SETICON || Message == SB_SETMINHEIGHT || Message == SB_SIMPLE;
		}
	};

	class TDesignCommands final : public TDesignConstruction
	{
		bool BlocksInput(const TWinControl& Control, UINT Message, bool Attached, bool ProjectingColor) const override
		{
			return QueryInput(Control, TNativeDesignInput(Message, Attached, ProjectingColor));
		}

		bool Related(const TCommandViewConsumer& View, TActionList& List) const override
		{
			auto* Control = View.CommandControl();
			if (!Control || Control->GetMode() != TCreationMode::Design)
				return false;
			if (auto* Managed = View.ManagedActionList())
				return Managed == &List;
			for (auto* Link = View.ActionLinks; Link; Link = Link->OwnerNext)
				if (Link->Binding && Link->Action && Link->Action.Get()->GetActionList().Get() == &List)
					return true;
			return false;
		}

		void Prepare(TPreparedCommandInvalidation& P, TActionList& List) const override
		{
			P.DesignActions = TComponentRef<TActionList>(List);
			const auto Session = ExistingSession(List.GetContext());
			if (!Session)
				return;
			for (const auto Stage : { TCommandViewStage::Compound, TCommandViewStage::Single })
			{
				bool Work = false;
				VisitCommandViews(*Session, Stage,
					[&](const auto& V)
					{
						if (Related(*V, List))
							Work = true;
					});
				if (Work)
					CommandViews(P, Stage) = SnapshotCommandViews(*Session, Stage);
			}
			P.Claims.clear();
			CaptureCommandClaims(P, TCommandViewStage::Compound);
			CaptureCommandClaims(P, TCommandViewStage::Single);
			for (const auto Stage : { TCommandViewStage::Compound, TCommandViewStage::Single })
				for (const auto& W : CommandViews(P, Stage))
					if (auto V = W.lock(); V && Related(*V, List) && P.Affects(*V))
					{
						V->ReserveCommand(P);
						V->PrepareCommandRetirement(P);
					}
			P.CheckCurrent();
		}

		void Invalidate(const TPreparedCommandInvalidation& P) const noexcept override
		{
			auto* List = P.DesignActions.Get();
			if (!List)
				return;
			for (const auto Stage : { TCommandViewStage::Compound, TCommandViewStage::Single })
				for (const auto& W : CommandViews(P, Stage))
					if (auto V = W.lock(); V && Related(*V, *List) && P.Affects(*V))
						V->InvalidateCommand(P, true);
		}

		bool Project(TActionList& List, const TPreparedCommandInvalidation& P) const noexcept override
		{
			TProjectionFailureScope Projection(TDeferredFailureSource::EditorPreview);
			const auto Session = ExistingSession(List.GetContext());
			try
			{
				for (const auto Stage : { TCommandViewStage::Compound, TCommandViewStage::Single })
					for (const auto& W : CommandViews(P, Stage))
						if (auto V = W.lock(); V && P.DesignActions && Related(*V, *P.DesignActions.Get()))
							V->ProjectCommand(P.State, TCommandViewProjection::Design);
			}
			catch (...)
			{
				const auto Error = std::current_exception();
				RetireCommandViews(P);
				ReportCommandProjectionFailure(Session, Error, TProjectionContext::Reporting, TDeferredFailureSource::Buttons);
				return false;
			}
			return true;
		}
	};
}

TConstructionMode TConstructionMode::Design() noexcept
{
	static const Detail::TDesignCommands Projection;
	TConstructionMode Mode;
	Mode.Projection_ = &Projection;
	return Mode;
}
