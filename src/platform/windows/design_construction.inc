namespace Detail
{
	struct TDesignInputQuery
	{
		virtual bool Blocks(const TButtonControl&) const = 0;
		virtual bool Blocks(const TListView&) const = 0;
		virtual bool Blocks(const TTreeView&) const = 0;
		virtual bool Blocks(const TDateTimePicker&) const = 0;
		virtual bool Blocks(const TMonthCalendar&) const = 0;
		virtual bool Blocks(const TTrackBar&) const = 0;
		virtual bool Blocks(const TProgressBar&) const = 0;
		virtual bool Blocks(const TScrollBar&) const = 0;
		virtual bool Blocks(const TUpDown&) const = 0;
		virtual bool Blocks(const TToolBar&) const = 0;
		virtual bool Blocks(const TStatusBar&) const = 0;
	};

	struct TDesignConstruction
	{
		static const TDesignConstruction* For(const TComponent& C) noexcept
		{
			return C.Construction_.Mode_.Projection_;
		}

		static bool QueryInput(const TWinControl& Control, const TDesignInputQuery& Query)
		{
			return Control.FilterDesignInput(Query);
		}

		virtual bool BlocksInput(const TWinControl&, UINT, bool, bool) const = 0;
		virtual void Prepare(TPreparedCommandInvalidation&, TActionList&) const = 0;
		virtual void Invalidate(const TPreparedCommandInvalidation&) const noexcept = 0;
		virtual bool Project(TActionList&, const TPreparedCommandInvalidation&) const noexcept = 0;
		virtual bool Related(const TCommandViewConsumer&, TActionList&) const = 0;
	};
}
