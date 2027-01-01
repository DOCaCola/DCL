// A batch slot retains only the previous plot pixels and displayed samples. The
// destination may be a fresh paint DC, or may have been covered by another graph.
struct TTrendScrollImage
{
	static bool Eligible(
		bool Retained, HDC Dc, const RECT& Clip, const RECT& Plot, const TTrendStyle& Style, const TTrendHistory& History, const TTrendInks& Inks)
	{
		if (Style.Rendering != TTrendRendering::Antialiased || (!Style.ScrollGrid && Style.GridSpacingSamples) ||
			History.Count() < static_cast<std::size_t>(Style.VisibleSamples) || Inks.Series.empty() || IsRectEmpty(&Plot))
			return false;
		if (std::ranges::any_of(Inks.Series,
				[](const auto& S)
				{
					return S.Dashed;
				}))
			return false;
		return Clip.left <= Plot.left && Clip.top <= Plot.top && Clip.right >= Plot.right && Clip.bottom >= Plot.bottom &&
			(Retained ||
				(GetMapMode(Dc) == MM_TEXT && GetGraphicsMode(Dc) == GM_COMPATIBLE && GetLayout(Dc) == 0 &&
					GetDeviceCaps(Dc, TECHNOLOGY) == DT_RASDISPLAY));
	}

	// A vertex whose rounded displacement differs from the scroll step changes the segments on both sides.
	// Merge their pixel columns, including pen coverage and endpoint caps. Scroll only if some columns survive.
	void PrepareRepairs(int Width, int Slots, int Reach)
	{
		if (PlanWidth_ == Width && PlanSlots_ == Slots && PlanReach_ == Reach)
			return;
		PlanWidth_ = Width;
		PlanSlots_ = Slots;
		PlanReach_ = Reach;
		Repairs_.clear();
		const int Span = Width - 1;
		const int Step = MulDiv(1, Span, Slots);
		if (!Step)
			return;
		const auto X = [&](int Age)
		{
			return Span - MulDiv(Age, Span, Slots);
		};
		const auto Add = [&](int Left, int Right)
		{
			Left = std::max(0, Left);
			Right = std::min(Width, Right);
			if (!Repairs_.empty() && Left <= Repairs_.back().second)
				Repairs_.back().second = std::max(Repairs_.back().second, Right);
			else
				Repairs_.emplace_back(Left, Right);
		};
		Add(0, X(Slots - 1) + Reach + 1);
		if (Span % Slots)
		{
			for (int Age = Slots - 1; Age > 0; --Age)
			{
				if (X(Age - 1) - X(Age) != Step)
					Add(X(Age + 1) - Reach - 1, X(Age - 1) + Reach + 1);
			}
		}
		Add(X(1) - Reach - 1, Width);
		int Dirty = 0;
		for (const auto& [Left, Right] : Repairs_)
			Dirty += Right - Left;
		// At about 90% damage the row moves and range traversal cost as much as a full raster pass.
		if (static_cast<std::int64_t>(Dirty) * 10 >= static_cast<std::int64_t>(Width) * 9)
			Repairs_.clear();
	}

	void Overwritten(const RECT& Bounds) noexcept
	{
		if (Valid_ && Bounds.left < Plot_.right && Plot_.left < Bounds.right && Bounds.top < Plot_.bottom && Plot_.top < Bounds.bottom)
			Valid_ = false;
	}

#ifdef DCL_RUNTIME_INSTRUMENTED
	std::size_t PixelBytes() const noexcept
	{
		return Storage_.capacity() * sizeof(DWORD);
	}
#endif

	bool HasReusableColumns() const noexcept
	{
		return !Repairs_.empty();
	}

	template<class DrawArea>
	void Paint(const RECT& Plot, const TTrendStyle& Style, const TTrendHistory& History, double Maximum, TDpi Dpi,
		const Detail::TNativeColorEnvironment& Environment, const TTrendInks& Inks, TTrendPixelBuffer Pixels, DrawArea&& Draw)
	{
		const int Width = Plot.right - Plot.left, Height = Plot.bottom - Plot.top, Slots = Style.VisibleSamples - 1;
		int Reach = Style.ReferenceLine ? LogicalToPixels(TLogicalSize{ 1, 0 }, Dpi).Width : 1;
		for (const auto& S : Inks.Series)
			Reach = std::max(Reach, S.Width / 2 + 2);
		PrepareRepairs(Width, Slots, Reach);
		if (!HasReusableColumns())
		{
			Valid_ = false;
			std::vector<DWORD>().swap(Storage_);
			Draw(Pixels, {});
			return;
		}
		bool Shift = std::exchange(Valid_, false) && Source_ == &History && Version_ + 1 == History.Version() && EqualRect(&Plot, &Plot_) &&
			Dpi_ == Dpi && Maximum_ == Maximum && Environment_ == Environment && Style_ == Style;
		// Clients may submit unrelated single graphs through one renderer. Start retaining
		// pixels only when the same slot is seen again in the same position.
		if (Source_ != &History || !EqualRect(&Plot, &Plot_))
		{
			Source_ = &History;
			Plot_ = Plot;
			Draw(Pixels, {});
			return;
		}
		const auto Series = std::min(Style.Series.size(), History.SeriesCount());
		const auto Count = static_cast<std::size_t>(Style.VisibleSamples);
		Shift = Shift && Samples_.size() == Series * Count;
		Samples_.resize(Series * Count);
		// A history can be assigned a different ring with a consecutive version, even at the same address.
		for (std::size_t S = 0; S < Series; ++S)
			for (std::size_t I = 0; I < Count; ++I)
			{
				auto V = History.Sample(S, History.Count() - Count + I);
				auto K = S * Count + I;
				if (!std::isfinite(V) || (Shift && I + 1 < Count && Samples_[K + 1] != V))
					Shift = false;
				Samples_[K] = V;
			}
		if (Pixels.Data)
			std::vector<DWORD>().swap(Storage_);
		else
		{
			Storage_.resize(static_cast<std::size_t>(Width) * Height);
			Pixels = { Storage_.data(), Width };
		}
		if (Shift)
		{
			const auto Step = MulDiv(1, Width - 1, Slots);
			for (LONG Y = 0; Y < Height; ++Y)
			{
				auto* Row = Pixels.Data + static_cast<std::size_t>(Y) * Pixels.Stride;
				std::memmove(Row, Row + Step, (Width - Step) * sizeof(DWORD));
			}
		}
		Draw(Pixels, Shift ? TTrendRaster::TColumns(Repairs_) : TTrendRaster::TColumns{});
		Style_ = Style;
		Environment_ = Environment;
		Dpi_ = Dpi;
		Maximum_ = Maximum;
		Plot_ = Plot;
		Version_ = History.Version();
		Source_ = &History;
		Valid_ = true;
	}

private:
	int PlanWidth_ = 0, PlanSlots_ = 0, PlanReach_ = 0;
	std::vector<std::pair<int, int>> Repairs_;
	bool Valid_ = false;
	const TTrendHistory* Source_ = nullptr;
	std::uint64_t Version_ = 0;
	TDpi Dpi_{ 96 };
	double Maximum_ = 0;
	RECT Plot_{};
	TTrendStyle Style_;
	Detail::TNativeColorEnvironment Environment_;
	std::vector<DWORD> Storage_;
	std::vector<float> Samples_;
};
