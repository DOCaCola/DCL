namespace Detail
{
	namespace
	{
		void CheckImageSize(TPixelSize Size)
		{
			if (Size.Width < 1 || Size.Height < 1)
				PngError(TImageErrorCode::LimitExceeded, "Image dimensions must be positive.");
		}

		void CheckImageProfile(TPixelSize Source, TLogicalSize Display, TImageColorDepth Depth)
		{
			CheckImageSize(Source);
			if (Display.Width < 1 || Display.Height < 1)
				PngError(TImageErrorCode::LimitExceeded, "Image display dimensions must be positive.");
			if (std::int64_t{ Source.Width } * Display.Height != std::int64_t{ Source.Height } * Display.Width)
				PngError(TImageErrorCode::SizeMismatch, "Image source and display dimensions must have the same aspect ratio.");
			(void)ImageFlags(Depth);
		}

		TImageEntry PngEntry(TPixelSize Size, std::span<const std::byte> Bytes)
		{
			return TImageEntry(TPngImageView{ Size.Width, Size.Height, Bytes });
		}

		void CheckImageEntries(const TImageAccess::TEntries& Entries, TPixelSize Size, std::size_t First = 0)
		{
			CheckImageSize(Size);
			for (std::size_t Slot = 0; Slot < Entries.size(); ++Slot)
			{
				const auto& Asset = Entries[Slot];
				bool Nominal = false;
				for (std::size_t I = 0; I < Asset.GetVariantCount(); ++I)
				{
					const auto& Variant = Asset.GetVariant(I);
					// The immutable asset already requires one aspect for all variants.
					Nominal = Nominal || (Variant.GetWidth() == Size.Width && Variant.GetHeight() == Size.Height);
				}
				if (!Nominal)
					throw TImageError(TImageErrorCode::SizeMismatch,
						"Image asset slot " + std::to_string(First + Slot) + " lacks the nominal " + std::to_string(Size.Width) + "x" +
							std::to_string(Size.Height) + " source variant.");
			}
		}

		bool SameImages(const TImageAccess::TEntries& Entries, const TImageCollection& Images)
		{
			if (Entries.size() != Images.GetCount())
				return false;
			for (std::size_t I = 0; I < Entries.size(); ++I)
				if (Entries[I] != Images.GetAsset(I))
					return false;
			return true;
		}
	}
}

void TImageList::SetSourceSize(TPixelSize Size)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Size == Size_)
		return;
	Detail::CheckImageProfile(Size, DisplaySize_, Depth_);
	Detail::TImageAccess::Commit(*this, State_->Entries, Size, DisplaySize_, Depth_);
}

void TImageList::SetDisplaySize(TLogicalSize Size)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Size == DisplaySize_)
		return;
	Detail::CheckImageProfile(Size_, Size, Depth_);
	Detail::TImageAccess::Commit(*this, State_->Entries, Size_, Size, Depth_);
}

void TImageList::SetColorDepth(TImageColorDepth Depth)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (Depth == Depth_)
		return;
	Detail::CheckImageProfile(Size_, DisplaySize_, Depth);
	Detail::TImageAccess::Commit(*this, State_->Entries, Size_, DisplaySize_, Depth);
}

TImageCollection TImageList::GetImages() const
{
	GetContext().CheckThread();
	for (const auto& View : State_->Views)
		if (View.Revision == State_->Revision)
			if (auto P = View.Projection.lock())
				Detail::TImageAccess::ValidateProjection(*P);
	return TImageCollection(State_->Entries);
}

void TImageList::SetImages(const TImageCollection& Images)
{
	TDispatchScope Scope(GetContext());
	Detail::TImageAccess::RequireMutation(*this);
	if (Detail::SameImages(State_->Entries, Images))
		return;
	Detail::TImageAccess::TEntries Entries;
	Entries.reserve(Images.GetCount());
	for (std::size_t I = 0; I < Images.GetCount(); ++I)
		Entries.emplace_back(Images.GetAsset(I));
	Detail::TImageAccess::Commit(*this, std::move(Entries), Size_, DisplaySize_, Depth_);
}

int TImageList::AddAsset(const TImageAsset& Entry)
{
	TDispatchScope Scope(GetContext());
	Detail::TImageAccess::RequireMutation(*this);
	const auto Index = GetCount();
	if (Index >= INT_MAX)
		throw TImageError(TImageErrorCode::LimitExceeded, "Native image count does not fit an int.");
	Detail::TImageAccess::Append(*this, Entry);
	return static_cast<int>(Index);
}

int TImageList::AddImage(const TImageEntry& Entry)
{
	TDispatchScope Scope(GetContext());
	Detail::TImageAccess::RequireMutation(*this);
	return AddAsset(TImageAsset(Entry));
}

void TImageList::ReplaceImage(std::size_t Index, const TImageEntry& Entry)
{
	TDispatchScope Scope(GetContext());
	Detail::TImageAccess::RequireMutation(*this);
	ReplaceAsset(Index, TImageAsset(Entry));
}

int TImageList::AddPng(std::span<const std::byte> Png)
{
	TDispatchScope Scope(GetContext());
	Detail::TImageAccess::RequireMutation(*this);
	return AddImage(Detail::PngEntry(Size_, Png));
}

void TImageList::ReplaceAsset(std::size_t Index, const TImageAsset& Entry)
{
	TDispatchScope Scope(GetContext());
	Detail::TImageAccess::RequireMutation(*this);
	if (State_->Entries.at(Index) == Entry)
		return;
	auto Entries = State_->Entries;
	Entries[Index] = Entry;
	Detail::TImageAccess::Commit(*this, std::move(Entries), Size_, DisplaySize_, Depth_);
}

void TImageList::ReplacePng(std::size_t Index, std::span<const std::byte> Png)
{
	TDispatchScope Scope(GetContext());
	Detail::TImageAccess::RequireMutation(*this);
	const auto& Existing = State_->Entries.at(Index);
	if (Existing.GetVariantCount() == 1 && Existing.GetVariant(0).GetKind() == TImageKind::Png)
	{
		const auto Old = std::get<TPngImageView>(Existing.GetVariant(0).GetSource()).Png;
		if (Old.size() == Png.size() && std::equal(Old.begin(), Old.end(), Png.begin()))
			return;
	}
	ReplaceImage(Index, Detail::PngEntry(Size_, Png));
}

void TImageList::Remove(std::size_t Index)
{
	TDispatchScope Scope(GetContext());
	Detail::TImageAccess::RequireMutation(*this);
	if (Index >= GetCount())
		throw std::out_of_range("Image index is outside list.");
	auto Entries = State_->Entries;
	Entries.erase(Entries.begin() + static_cast<std::ptrdiff_t>(Index));
	Detail::TImageAccess::Commit(*this, std::move(Entries), Size_, DisplaySize_, Depth_);
}

void TImageList::Move(std::size_t From, std::size_t To)
{
	TDispatchScope Scope(GetContext());
	Detail::TImageAccess::RequireMutation(*this);
	if (From >= GetCount() || To >= GetCount())
		throw std::out_of_range("Image move index is outside list.");
	if (From == To)
		return;
	auto Entries = State_->Entries;
	if (From < To)
		std::rotate(Entries.begin() + From, Entries.begin() + From + 1, Entries.begin() + To + 1);
	else
		std::rotate(Entries.begin() + To, Entries.begin() + From, Entries.begin() + From + 1);
	Detail::TImageAccess::Commit(*this, std::move(Entries), Size_, DisplaySize_, Depth_);
}
