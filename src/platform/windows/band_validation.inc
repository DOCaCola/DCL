namespace Detail
{
	template<int Minimum>
	void BandMinimum(const TPropertyValue& V)
	{
		if (CheckedIntegerCast<int>(std::get<std::int64_t>(V)) < Minimum)
			throw std::out_of_range("Band value is too small.");
	}

	void BandOwner(const TClassDescriptor& Owner)
	{
		if (!Owner.IsA(TCoolBar::StaticIdentity()))
			throw std::invalid_argument("A cool band requires a cool bar owner.");
	}

	void BandLeaf(std::span<const TOwnedComponentValues> Children, const TComponentGraphView&)
	{
		if (!Children.empty())
			throw std::invalid_argument("A cool band cannot own components.");
	}

	void BandChildren(std::span<const TOwnedComponentValues> Children, const TComponentGraphView& Graph)
	{
		for (const auto& Child : Children)
			Graph.CheckRule(
				[&]
				{
					const auto& Type = Child.RequireClass("Bands");
					if (!Type.IsA(TCoolBand::StaticIdentity()) && !Type.IsA(TWinControl::StaticIdentity()))
						throw std::invalid_argument("A cool bar owns bands and windowed controls.");
				});
	}

	void BandGraph(const TComponentGraphNode& Bar, const TComponentGraphView& Graph)
	{
		for (const auto Id : Bar.VisualChildren)
			Graph.CheckRule(
				[&]
				{
					if (!Graph.Find(Id).RequireClass("Bands").IsA(TWinControl::StaticIdentity()))
						throw TComponentGraphError(TComponentGraphErrorKind::Reference, Id, "Parent", "A cool bar hosts windowed controls.");
				});
		std::vector<std::string_view> Used;
		for (const auto Id : Bar.Children)
			Graph.CheckRule(
				[&]
				{
					const auto& Band = Graph.Find(Id);
					if (!Band.RequireClass("Bands").IsA(TCoolBand::StaticIdentity()))
						return;
					const auto Control = Band.GetReference("Control", "Bands");
					if (!Control)
						return;
					if (Graph.Find(*Control).Parent != Bar.Id || std::ranges::find(Used, *Control) != Used.end())
						throw TComponentGraphError(
							TComponentGraphErrorKind::Reference, Id, "Control", "A band control must be a distinct visual child of its bar.");
					Used.push_back(*Control);
				});
	}
}
