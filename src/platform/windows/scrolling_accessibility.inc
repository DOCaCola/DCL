namespace Detail
{
	TAccessibleScroll TScrollingAccess::AccessibleScroll(const TScrollingWinControl& C)
	{
		C.GetContext().CheckThread();
		const auto S = State(C);
		TAccessibleScroll Result;
		if (!S->Configuration.Active() || !C.Handle_ || S->ProjectedNativeGeneration != C.NativeGeneration_)
			return Result;
		const auto Axis = [](const TScrollAxisGeometry& Geometry, int Position, bool& Scrollable, double& Percent, double& ViewSize)
		{
			Scrollable = Geometry.Visible && Geometry.Last > 0;
			if (Scrollable)
			{
				Percent = 100.0 * Position / Geometry.Last;
				ViewSize = std::clamp(100.0 * Geometry.Page / Geometry.Extent, 0.0, 100.0);
			}
		};
		Axis(S->Geometry.Horizontal, S->Offset.X, Result.HorizontalScrollable, Result.HorizontalPercent, Result.HorizontalViewSize);
		Axis(S->Geometry.Vertical, S->Offset.Y, Result.VerticalScrollable, Result.VerticalPercent, Result.VerticalViewSize);
		return Result;
	}

	namespace
	{
		std::int64_t AccessibleScrollDelta(TAccessibleScrollAmount Amount, const TScrollAxisGeometry& Axis, int Line)
		{
			switch (Amount)
			{
				case TAccessibleScrollAmount::None:
					return 0;
				case TAccessibleScrollAmount::SmallDecrement:
					return -static_cast<std::int64_t>(Line);
				case TAccessibleScrollAmount::SmallIncrement:
					return Line;
				case TAccessibleScrollAmount::LargeDecrement:
					return -static_cast<std::int64_t>(std::max(1, Axis.Page));
				case TAccessibleScrollAmount::LargeIncrement:
					return std::max(1, Axis.Page);
				default:
					throw std::invalid_argument("Invalid viewport scroll amount.");
			}
		}
	}

	void TScrollingAccess::ValidateAccessible(TScrollingWinControl& C, const TAccessibleRequest& R)
	{
		if (R.Part)
			throw std::invalid_argument("Viewport scrolling requires its root.");
		if (C.GetMode() != TCreationMode::Runtime || !TControlInputAccess::Eligible(C))
			throw std::logic_error("The viewport cannot accept accessible input.");
		const auto S = RequireView(C);
		if (R.Operation == TAccessibleOperation::Scroll)
		{
			const auto* Value = std::get_if<TAccessibleScrollRequest>(&R.Argument);
			if (!Value)
				throw std::invalid_argument("Viewport scrolling requires amounts.");
			for (const auto& [Amount, Axis, Bar] : std::array{ std::tuple{ Value->Horizontal, S->Geometry.Horizontal, S->Configuration.Horizontal },
					 std::tuple{ Value->Vertical, S->Geometry.Vertical, S->Configuration.Vertical } })
			{
				(void)AccessibleScrollDelta(Amount, Axis, Bar.Increment);
				if (Amount != TAccessibleScrollAmount::None && (!S->Configuration.Active() || !Axis.Visible || !Axis.Last))
					throw std::logic_error("The viewport axis cannot scroll.");
			}
		}
		else if (R.Operation == TAccessibleOperation::SetScrollPercent)
		{
			const auto* Value = std::get_if<TAccessibleScrollPercent>(&R.Argument);
			if (!Value)
				throw std::invalid_argument("Viewport scrolling requires percentages.");
			for (const auto& [Percent, Axis] :
				std::array{ std::pair{ Value->Horizontal, S->Geometry.Horizontal }, std::pair{ Value->Vertical, S->Geometry.Vertical } })
			{
				if (!std::isfinite(Percent) || (Percent != -1 && (Percent < 0 || Percent > 100)))
					throw std::invalid_argument("Invalid viewport scroll percentage.");
				if (Percent != -1 && (!S->Configuration.Active() || !Axis.Visible || !Axis.Last))
					throw std::logic_error("The viewport axis cannot scroll.");
			}
		}
		else
			throw std::invalid_argument("Unsupported viewport accessibility operation.");
	}

	void TScrollingAccess::ExecuteAccessible(TScrollingWinControl& C, const TAccessibleRequest& R)
	{
		ValidateAccessible(C, R);
		const auto S = RequireView(C);
		auto Position = S->Offset;
		if (R.Operation == TAccessibleOperation::Scroll)
		{
			const auto& Amount = std::get<TAccessibleScrollRequest>(R.Argument);
			Position.X = ShiftScrollAxis(Position.X,
				AccessibleScrollDelta(Amount.Horizontal, S->Geometry.Horizontal, S->Configuration.Horizontal.Increment), S->Geometry.Horizontal.Last);
			Position.Y = ShiftScrollAxis(Position.Y,
				AccessibleScrollDelta(Amount.Vertical, S->Geometry.Vertical, S->Configuration.Vertical.Increment), S->Geometry.Vertical.Last);
		}
		else
		{
			const auto& Percent = std::get<TAccessibleScrollPercent>(R.Argument);
			if (Percent.Horizontal != -1)
				Position.X = static_cast<int>(std::llround(Percent.Horizontal * S->Geometry.Horizontal.Last / 100.0));
			if (Percent.Vertical != -1)
				Position.Y = static_cast<int>(std::llround(Percent.Vertical * S->Geometry.Vertical.Last / 100.0));
		}
		SetOffset(C, Position);
	}
}
