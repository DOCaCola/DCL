namespace Detail
{
	namespace
	{
		void CheckImageProfile(TPixelSize, TLogicalSize, TImageColorDepth);

		void ImageResult(bool Result, const char* Operation)
		{
			if (!Result)
				throw TImageError(TImageErrorCode::NativeProjectionFailed, Operation);
		}
	}

	std::uint64_t ImageRevision(const TImageList& Images)
	{
		return TImageAccess::Revision(Images);
	}

	TImageProjection::~TImageProjection() noexcept
	{
		Storage.RequireCleanup();
		if (Handle)
		{
			if (ImageHandleDestroyHook)
				ImageHandleDestroyHook(Handle);
			if (!ImageList_Destroy(Handle))
				FatalNativeCleanup();
			++ImageHandlesDestroyed;
		}
	}

	namespace
	{
		struct TIconInfo
		{
			ICONINFO Value{};

			explicit TIconInfo(HICON Icon)
			{
				ImageResult(GetIconInfo(Icon, &Value) != FALSE, "GetIconInfo failed.");
				ImageResourcesCreated[10] += static_cast<unsigned>(Value.hbmColor != nullptr) + static_cast<unsigned>(Value.hbmMask != nullptr);
			}

			~TIconInfo()
			{
				if (Value.hbmColor && !DeleteObject(Value.hbmColor))
					FatalNativeCleanup();
				if (Value.hbmMask && !DeleteObject(Value.hbmMask))
					FatalNativeCleanup();
				ImageResourcesReleased[10] += static_cast<unsigned>(Value.hbmColor != nullptr) + static_cast<unsigned>(Value.hbmMask != nullptr);
			}
		};

		BITMAP ImageBitmap(HBITMAP Handle)
		{
			BITMAP Info{};
			ImageResult(GetObjectW(Handle, sizeof(Info), &Info) == sizeof(Info), "GetObjectW image bitmap failed.");
			return Info;
		}

		void ImageDimensions(const BITMAP& Bitmap, TPixelSize Size, bool Mask = false)
		{
			if (Bitmap.bmWidth != Size.Width || Bitmap.bmHeight != Size.Height || (Mask && Bitmap.bmPlanes * Bitmap.bmBitsPixel != 1))
				throw std::invalid_argument("Image dimensions or mask format do not match the image list.");
		}

		TImageEntry SnapshotIcon(HICON, TPixelSize);
		TImageEntry SnapshotBitmap(HBITMAP, HBITMAP, TBitmapAlphaMode, TPixelSize);

		struct TResourceIcon
		{
			HICON Handle;

			~TResourceIcon()
			{
				if (Handle)
				{
					if (!DestroyIcon(Handle))
						FatalNativeCleanup();
					++ImageResourcesReleased[9];
				}
			}
		};

		struct TResourceBitmap
		{
			HBITMAP Handle;

			~TResourceBitmap()
			{
				if (Handle)
				{
					if (!DeleteObject(Handle))
						FatalNativeCleanup();
					++ImageResourcesReleased[10];
				}
			}
		};
	}

	namespace
	{
		UINT ImageFlags(TImageColorDepth Depth)
		{
			switch (Depth)
			{
				case TImageColorDepth::Color16:
					return ILC_MASK | ILC_COLOR16;
				case TImageColorDepth::Color24:
					return ILC_MASK | ILC_COLOR24;
				case TImageColorDepth::Color32:
					return ILC_MASK | ILC_COLOR32;
			}
			throw std::invalid_argument("Unknown image color depth.");
		}

		unsigned ImageBits(TImageColorDepth Depth)
		{
			switch (Depth)
			{
				case TImageColorDepth::Color16:
					return 16;
				case TImageColorDepth::Color24:
					return 24;
				case TImageColorDepth::Color32:
					return 32;
			}
			throw std::invalid_argument("Unknown image color depth.");
		}

		void CheckProjectionSize(TPixelSize Size)
		{
			if (Size.Width < 1 || Size.Height < 1)
				throw TImageError(TImageErrorCode::LimitExceeded, "Image projection dimensions must be positive.");
		}

		std::uint64_t ImagePixelBytes(TPixelSize Size, unsigned Bits, std::size_t Count)
		{
			const auto Width = static_cast<std::uint64_t>(Size.Width);
			const auto Stride = Width * (Bits / 8) + (Width + 7) / 8;
			if (Count > UINT64_MAX / Stride / Size.Height)
				throw std::overflow_error("Native image projection storage overflow.");
			return Stride * Size.Height * Count;
		}

		std::uint64_t ImagePlaneBytes(HBITMAP Bitmap)
		{
			BITMAP Info{};
			if (GetObjectW(Bitmap, sizeof(Info), &Info) != sizeof(Info) || Info.bmWidthBytes <= 0 || Info.bmHeight <= 0)
				throw TImageError(TImageErrorCode::NativeProjectionFailed, "GetObjectW native image atlas measurement failed.");
			return static_cast<std::uint64_t>(Info.bmWidthBytes) * Info.bmHeight;
		}

		void MeasureProjection(TImageProjection& Projection, std::uint64_t Minimum = 0)
		{
			IMAGEINFO Info{};
			if (!ImageList_GetImageInfo(Projection.Handle, 0, &Info))
				throw TImageError(TImageErrorCode::NativeProjectionFailed, "ImageList_GetImageInfo native atlas failed.");
			Projection.Storage.SetMeasuredBytes(std::max(Minimum, ImagePlaneBytes(Info.hbmImage) + ImagePlaneBytes(Info.hbmMask)));
		}
	}

	std::shared_ptr<TImageProjection> TImageAccess::Create(
		TImageProjectionReservation Reservation, TPixelSize Size, TImageColorDepth Depth, std::size_t Count)
	{
		CheckProjectionSize(Size);
		if (Count > INT_MAX)
			throw TImageError(TImageErrorCode::LimitExceeded, "Native image count does not fit an int.");
		const auto Flags = ImageFlags(Depth);
		auto Result = std::make_shared<TImageProjection>(std::move(Reservation), Size, Depth, Count);
		EnsureCommonControls();
		Result->Handle =
			ConsumeImageFault(TImageFault::Create) ? nullptr : ImageList_Create(Size.Width, Size.Height, Flags, static_cast<int>(Count), 0);
		ImageResult(Result->Handle != nullptr, "ImageList_Create failed.");
		++ImageHandlesCreated;
		if (!Count)
		{
			ImageResult(ImageList_SetImageCount(Result->Handle, 1) != FALSE, "ImageList_SetImageCount query cell creation failed.");
			MeasureProjection(*Result);
			ImageResult(ImageList_SetImageCount(Result->Handle, 0) != FALSE, "ImageList_SetImageCount query cell retirement failed.");
			ValidateProjection(*Result);
		}
		return Result;
	}

	void TImageAccess::ValidateProjection(const TImageProjection& Projection)
	{
		int Width = 0, Height = 0;
		if (!ImageList_GetIconSize(Projection.Handle, &Width, &Height) || TPixelSize{ Width, Height } != Projection.Pixels ||
			ImageList_GetImageCount(Projection.Handle) != static_cast<int>(Projection.Count))
			throw TImageError(
				TImageErrorCode::NativeProjectionFailed, "ImageList_GetIconSize/ImageList_GetImageCount differs from the prepared view.");
	}

	void TImageAccess::PublishData(TImageList& Images, TEntries& Entries, std::vector<TCachedImageView>& Views, TMenuImages& Menus, TPixelSize Size,
		TLogicalSize Display, TImageColorDepth Depth) noexcept
	{
		Images.State_->Entries.swap(Entries);
		Images.State_->Views.swap(Views);
		Images.State_->PreparedMenus.swap(Menus);
		Images.Size_ = Size;
		Images.DisplaySize_ = Display;
		Images.Depth_ = Depth;
		Images.State_->ContentRevision = ++Images.State_->Revision;
	}

	std::array<std::size_t, 3> TImageTestAccess::Clients(const TImageList& Images)
	{
		const auto S = Images.State_;
		std::array<std::size_t, 3> Result{};
		for (const auto& W : S->GetClients())
			if (auto Owner = W.lock(); Owner && Owner->BoundImages().Get() == &Images)
				++Result[0];
		if (const auto Trees = TCollectionAccess::TreeImageClients(*const_cast<TImageList*>(&Images)))
			Result[1] = Trees->size();
		if (const auto Lists = TCollectionAccess::ListImageClients(*const_cast<TImageList*>(&Images)))
			Result[2] = Lists->size();
		return Result;
	}

	std::size_t TImageTestAccess::ActionClients(const TImageList& Images)
	{
		return static_cast<std::size_t>(std::count_if(Images.State_->GetActions().begin(), Images.State_->GetActions().end(),
			[&](const auto& Ref)
			{
				return Ref && Ref.Get()->GetImages().Get() == &Images;
			}));
	}

	std::array<std::size_t, 5> TImageTestAccess::RegistrySizes(const TImageList& Images)
	{
		const auto& S = *Images.State_;
		return { S.GetClients().size(), S.GetButtons().size(), S.GetTrees().size(), S.GetLists().size(), S.GetActions().size() };
	}

	std::uint64_t TImageTestAccess::MembershipRevision(const TImageList& Images)
	{
		return Images.State_->MembershipRevision;
	}

	void TImageTestAccess::SetMembershipRevision(TImageList& Images, std::uint64_t Value)
	{
		Images.State_->MembershipRevision = Value;
	}

	void TImageTestAccess::ForgetCachedViews(TImageList& Images)
	{
		Images.State_->Views.clear();
	}

	std::array<const void*, 4> TImageTestAccess::InstalledOwnership(const TTreeView& C)
	{
		return TCollectionAccess::ImageOwnership(C);
	}

	std::array<const void*, 4> TImageTestAccess::InstalledOwnership(const TListView& C)
	{
		return TCollectionAccess::ImageOwnership(C);
	}
}

TNativeImageView::TNativeImageView(std::shared_ptr<Detail::TImageProjection> Projection, TDpi Dpi)
	: Projection_(std::move(Projection))
	, Dpi_(Dpi)
{
	Projection_->Storage.CheckThread();
}

TNativeImageView::TNativeImageView(const TNativeImageView& Other)
	: Projection_(Other.Projection_)
	, Dpi_(Other.Dpi_)
{
	Projection_->Storage.CheckThread();
}

TNativeImageView& TNativeImageView::operator=(const TNativeImageView& Other)
{
	Projection_->Storage.CheckThread();
	Other.Projection_->Storage.CheckThread();
	auto Next = Other.Projection_;
	Projection_.swap(Next);
	Dpi_ = Other.Dpi_;
	return *this;
}

TNativeImageView::~TNativeImageView() noexcept
{
	Projection_->Storage.RequireCleanup();
}

HIMAGELIST TNativeImageView::GetHandle() const
{
	Projection_->Storage.CheckThread();
	return Projection_->Handle;
}

TDpi TNativeImageView::GetDpi() const
{
	Projection_->Storage.CheckThread();
	return Dpi_;
}

TPixelSize TNativeImageView::GetPixelSize() const
{
	Projection_->Storage.CheckThread();
	return Projection_->Pixels;
}

TImageList::TImageList(TConstructionKey Key, TPixelSize Size, TImageColorDepth Depth, TLogicalSize Display)
	: TComponent(Key)
	, Size_(Size)
	, DisplaySize_(Display)
	, Depth_(Depth)
	, State_(std::make_shared<Detail::TImageState>())
{
	Detail::CheckImageProfile(Size, Display, Depth);
}

TImageList::~TImageList() noexcept = default;

void TImageList::PrepareDisposal() noexcept
{
	Detail::TImageAccess::DisposeImages(*this);
}

TPixelSize TImageList::GetSourceSize() const
{
	GetContext().CheckThread();
	return Size_;
}

TLogicalSize TImageList::GetDisplaySize() const
{
	GetContext().CheckThread();
	return DisplaySize_;
}

TImageColorDepth TImageList::GetColorDepth() const
{
	GetContext().CheckThread();
	return Depth_;
}

std::size_t TImageList::GetCount() const
{
	GetContext().CheckThread();
	return State_->Entries.size();
}

TNativeImageView TImageList::AcquireNativeView(TDpi Dpi) const
{
	TDispatchScope Scope(GetContext());
	return TNativeImageView(Detail::TImageAccess::Acquire(*this, Dpi), Dpi);
}

int TImageList::AddIcon(HICON Icon)
{
	TDispatchScope Scope(GetContext());
	Detail::TImageAccess::RequireMutation(*this);
	return AddImage(Detail::SnapshotIcon(Icon, Size_));
}

int TImageList::AddBitmap(HBITMAP Bitmap, TBitmapAlphaMode Alpha, HBITMAP Mask)
{
	TDispatchScope Scope(GetContext());
	Detail::TImageAccess::RequireMutation(*this);
	return AddImage(Detail::SnapshotBitmap(Bitmap, Mask, Alpha, Size_));
}

int TImageList::AddIconResource(HINSTANCE Module, LPCWSTR Name)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TResourceIcon Icon{ static_cast<HICON>(LoadImageW(Module, Name, IMAGE_ICON, Size_.Width, Size_.Height, 0)) };
	Detail::ImageResult(Icon.Handle != nullptr, "LoadImageW icon resource failed.");
	++Detail::ImageResourcesCreated[9];
	return AddIcon(Icon.Handle);
}

int TImageList::AddBitmapResource(HINSTANCE Module, LPCWSTR Name, TBitmapAlphaMode Alpha, HBITMAP Mask)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	Detail::TResourceBitmap Bitmap{ static_cast<HBITMAP>(LoadImageW(Module, Name, IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION)) };
	Detail::ImageResult(Bitmap.Handle != nullptr, "LoadImageW bitmap resource failed.");
	++Detail::ImageResourcesCreated[10];
	return AddBitmap(Bitmap.Handle, Alpha, Mask);
}

const TClassIdentity& TImageList::GetClassIdentity() const
{
	return StaticIdentity();
}

namespace Detail
{
	void TImageAccess::DisposeImages(TImageList& Images) noexcept
	{
		const auto State = Images.State_;
		try
		{
			const auto Contents = State->GetButtonContents();
			for (const auto& Weak : Contents)
				if (auto Content = Weak.lock(); Content && Content->Self && Content->Images.GetIdentity() == Images.GetIdentity())
					Content->DropImages();
			const auto Buttons = State->GetButtonLists();
			for (const auto& Ref : Buttons)
				if (Ref)
					Ref.Get()->SetImages({});
			const auto Trays = State->GetTrays();
			for (const auto& Ref : Trays)
				if (Ref)
					Ref.Get()->SetIcons({});
			const auto Headers = State->GetHeaders();
			for (const auto& Ref : Headers)
				if (auto* Header = Ref.Get())
					Header->SetImages({});
			const auto Bars = State->GetCoolBars();
			for (const auto& Ref : Bars)
				if (auto* Bar = Ref.Get())
					Bar->SetImages({});
			const auto Groups = State->GetCategoryGroups();
			for (const auto& Ref : Groups)
				if (auto* Group = Ref.Get())
					Group->SetImages({});
			const auto Tabs = State->GetTabControls();
			for (const auto& Ref : Tabs)
				if (auto* Client = Ref.Get())
					Client->SetImages({});
			const auto ButtonedEdits = State->GetButtonedEdits();
			for (const auto& Ref : ButtonedEdits)
				if (auto* Client = Ref.Get())
					Client->SetImages({});
			const auto PageControls = State->GetPageControls();
			for (const auto& Ref : PageControls)
				if (auto* Client = Ref.Get())
					Client->SetImages({});
			const auto ContextMenus = State->GetContextMenus();
			for (const auto& Ref : ContextMenus)
				if (auto* Client = Ref.Get())
					Client->SetImages({});
			const auto MainMenus = State->GetMainMenus();
			for (const auto& Ref : MainMenus)
				if (auto* Client = Ref.Get())
					Client->SetImages({});
			const auto Combos = State->GetImageCombos();
			for (const auto& Ref : Combos)
				if (auto* Combo = Ref.Get())
					Combo->SetImages({});
			const auto Subscribers = State->GetSubscribers();
			for (const auto& Ref : Subscribers)
				if (auto Client = Ref.lock(); Client && Client->Self)
					Client->DetachImages(Images);
			bool Related = false;
			for (const auto& Ref : State->GetActions())
				if (auto* List = Ref.Get(); List && List->GetImages().GetIdentity() == Images.GetIdentity())
				{
					Related = true;
					break;
				}
			if (Related)
			{
				const auto Actions = State->GetActions();
				for (const auto& Ref : Actions)
					if (auto* List = Ref.Get(); List && List->GetImages().GetIdentity() == Images.GetIdentity())
						List->SetImages({});
			}
			TCollectionAccess::DisposeTreeImages(Images);
			TCollectionAccess::DisposeListImages(Images);
			const auto Clients = State->GetClients();
			for (const auto& Weak : Clients)
				if (auto Owner = Weak.lock())
					Owner->DetachImages(Images);
		}
		catch (...)
		{
			FatalNativeCleanup();
		}
	}
}
