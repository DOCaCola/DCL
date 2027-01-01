void Detail::ArrangeStatusChildren(TStatusBar& Bar)
{
	TLayoutAccess::RequestProjection(Bar);
	TLayoutAccess::Flush(Bar);
}

void Detail::CompleteBarSize(TWinControl& Bar)
{
	// A bar placed by its parent's own layout, such as a band of a control
	// bar, is sized by that layout.
	const bool Placed = Bar.GetAlign() == TAlign::None && !TLayoutAccess::ManagesChildren(Bar.GetParent());
	if (!Bar.GetParent() || Placed)
		TBarAccess::ApplyMeasuredBounds(Bar);
	else
	{
		TLayoutAccess::RequestProjection(Bar, true);
		TLayoutAccess::Flush(Bar);
	}
}
