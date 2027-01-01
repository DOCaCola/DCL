namespace Detail
{
	struct TProjectedImageRaster;

	struct TImageProjection
	{
		HIMAGELIST Handle = nullptr;
		const TPixelSize Pixels;
		const TImageColorDepth Depth;
		std::size_t Count;
		TImageProjectionReservation Storage;
		std::shared_ptr<TImageProjection> Disabled;
		std::vector<std::shared_ptr<const TProjectedImageRaster>> Rasters;

		TImageProjection(TImageProjectionReservation Reservation, TPixelSize ValuePixels, TImageColorDepth ValueDepth, std::size_t ValueCount)
			: Pixels(ValuePixels)
			, Depth(ValueDepth)
			, Count(ValueCount)
			, Storage(std::move(Reservation))
		{
		}

		~TImageProjection() noexcept;
	};

	struct TCachedImageView
	{
		std::uint64_t Revision;
		TDpi Dpi;
		int Slot;
		std::weak_ptr<TImageProjection> Projection;
	};

	struct TImageState
	{
		const std::shared_ptr<TImageProjectionBudget> Budget = std::make_shared<TImageProjectionBudget>();
		std::vector<TCachedImageView> Views;
		std::vector<TImageAsset> Entries = std::vector<TImageAsset>{};
		std::uint64_t Revision = 1, ContentRevision = 1, MembershipRevision = 1;
		std::shared_ptr<const std::vector<std::shared_ptr<const TMenuImage>>> PreparedMenus;

		TImageState()
		{
			++ImageResourcesCreated[7];
		}

		~TImageState()
		{
			++ImageResourcesReleased[7];
		}

		const std::vector<std::weak_ptr<TNativeControlOwner>>& GetClients() const noexcept
		{
			return Clients_;
		}

		const std::vector<std::weak_ptr<TTreeState>>& GetTrees() const noexcept
		{
			return Trees_;
		}

		const std::vector<std::weak_ptr<TListViewState>>& GetLists() const noexcept
		{
			return Lists_;
		}

		const std::vector<std::weak_ptr<TWidgetState>>& GetButtons() const noexcept
		{
			return Buttons_;
		}

		const auto& GetButtonContents() const noexcept
		{
			return Contents_;
		}

		const auto& GetCategoryGroups() const noexcept
		{
			return CategoryGroups_;
		}

		const auto& GetButtonLists() const noexcept
		{
			return ButtonLists_;
		}

		const auto& GetHeaders() const noexcept
		{
			return Headers_;
		}

		const auto& GetCoolBars() const noexcept
		{
			return CoolBars_;
		}

		const auto& GetTabControls() const noexcept
		{
			return TabControls_;
		}

		const auto& GetButtonedEdits() const noexcept
		{
			return ButtonedEdits_;
		}

		const auto& GetPageControls() const noexcept
		{
			return PageControls_;
		}

		const auto& GetContextMenus() const noexcept
		{
			return ContextMenus_;
		}

		const auto& GetMainMenus() const noexcept
		{
			return MainMenus_;
		}

		const auto& GetImageCombos() const noexcept
		{
			return ImageCombos_;
		}

		const auto& GetTrays() const noexcept
		{
			return Trays_;
		}

		const auto& GetSubscribers() const noexcept
		{
			return Subscribers_;
		}

		const std::vector<TComponentRef<TActionList>>& GetActions() const noexcept
		{
			return Actions_;
		}

	private:
		std::vector<std::weak_ptr<TButtonContent>> Contents_;
		std::vector<TComponentRef<TTrayIcon>> Trays_;
		std::vector<std::weak_ptr<TImageSubscriber>> Subscribers_;
		std::vector<TComponentRef<TCategoryPanelGroup>> CategoryGroups_;
		std::vector<TComponentRef<TCustomButtonList>> ButtonLists_;
		std::vector<TComponentRef<THeaderControl>> Headers_;
		std::vector<TComponentRef<TCoolBar>> CoolBars_;
		std::vector<TComponentRef<TTabControl>> TabControls_;
		std::vector<TComponentRef<TButtonedEdit>> ButtonedEdits_;
		std::vector<TComponentRef<TPageControl>> PageControls_;
		std::vector<TComponentRef<TContextMenu>> ContextMenus_;
		std::vector<TComponentRef<TMainMenu>> MainMenus_;
		std::vector<TComponentRef<TComboBoxEx>> ImageCombos_;
		// Membership registries; TImageMembershipWrite is their only writer.
		friend struct TImageMembershipWrite;
		std::vector<std::weak_ptr<TNativeControlOwner>> Clients_ = std::vector<std::weak_ptr<TNativeControlOwner>>(0);
		std::vector<std::weak_ptr<TTreeState>> Trees_ = std::vector<std::weak_ptr<TTreeState>>(0);
		std::vector<std::weak_ptr<TListViewState>> Lists_ = std::vector<std::weak_ptr<TListViewState>>(0);
		std::vector<std::weak_ptr<TWidgetState>> Buttons_ = std::vector<std::weak_ptr<TWidgetState>>(0);
		std::vector<TComponentRef<TActionList>> Actions_ = std::vector<TComponentRef<TActionList>>(0);
	};

	struct TImageAccess
	{
		static TPngInfo VerifiedPng(const TImageEntry& Entry, std::optional<TPngInfo> Scanned = {})
		{
			const auto Png = std::get<TPngImageView>(Entry.GetSource());
			const TPixelSize Size{ Png.Width, Png.Height };
			std::call_once(Entry.Value_->Verified,
				[&]
				{
					const auto Info = Scanned ? *Scanned : ScanPng(Png.Png, Size);
					VerifyPngData(Png.Png, Size, Info.Bits);
				});
			return { Size, PngByte(Png.Png[25]) == 2 ? 24u : 32u };
		}

		static void RefreshColors(TComponent& Owner)
		{
			if (Owner.GetClassIdentity().IsA(TImageList::StaticIdentity()))
				static_cast<TImageList&>(Owner).ColorModeChanged();
			else
				for (std::size_t I = 0; I < Owner.GetComponentCount(); ++I)
					RefreshColors(Owner.GetComponent(I));
		}

		struct TDataWrite;
		static void DisposeImages(TImageList&) noexcept;
		static TNativeImageView PictureView(const TImageAsset&, TDpi, TPixelSize, bool, const std::shared_ptr<TImageProjectionBudget>&);
		struct TRemapWrite;
		struct TViewSource;
		struct TNotifications;
		struct TSourceCandidate;
		struct TSourceWrite;

		static std::shared_ptr<TPreparedImageClient> PrepareClient(TComponent& C, TImageSourceChange& Change)
		{
			return C.PrepareImageSourceChange(Change);
		}

		static std::shared_ptr<TNotifications> PrepareNotifications(std::span<const TComponentRef<TWinControl>>);
		static bool NotificationsCurrent(const std::shared_ptr<TNotifications>&);
		static void CompleteNotifications(const std::shared_ptr<TNotifications>&);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareData(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);

		static std::uint64_t Revision(const TImageList& Images)
		{
			return Images.State_->Revision;
		}

		static const std::shared_ptr<TImageState>& State(const TImageList& Images)
		{
			return Images.State_;
		}

		using TEntries = std::vector<TImageAsset>;

		static void RequireMutation(TImageList& Images)
		{
			Images.CheckMutable();
			if (!Images.IsApplicationReady())
				throw std::logic_error("Image mutation requires committed ancestry.");
		}

		static void ReplaceData(TImageList&, TPixelSize, TLogicalSize, TImageColorDepth, const TImageCollection&);
		static void ApplyData(TImageList&, std::span<const TPropertyValue>);
		static std::shared_ptr<const TMenuImage> MenuImage(const TMenuImageRequest&, TDpi, const std::shared_ptr<const TMenuImage>&);
		static std::shared_ptr<const TMenuImage> CreateMenuImage(TViewSource&, TDpi, const TMenuImageRequest&);
		static void Append(TImageList&, const TImageAsset&);
		static void Commit(TImageList&, TEntries, TPixelSize, TLogicalSize, TImageColorDepth);
		using TMenuImages = std::shared_ptr<const std::vector<std::shared_ptr<const TMenuImage>>>;
		static void PublishData(
			TImageList&, TEntries&, std::vector<TCachedImageView>&, TMenuImages&, TPixelSize, TLogicalSize, TImageColorDepth) noexcept;
		static std::shared_ptr<TImageProjection> Create(TImageProjectionReservation, TPixelSize, TImageColorDepth, std::size_t);
		static std::shared_ptr<TImageProjection> ToolbarImages(const TImageList&, TDpi, TViewSource* = nullptr);
		static void ValidateProjection(const TImageProjection&);
		static std::shared_ptr<TImageProjection> Acquire(const TImageList&, TDpi, int Slot = -1);
		static TImageProjectionInfo Describe(const TNativeImageView&, std::size_t Slot);
		static std::shared_ptr<TImageProjection> PrepareView(TViewSource&, TDpi, int Slot = -1);

		static bool Current(TComponentRef<TImageList> Ref, const std::shared_ptr<TImageState>& State, std::uint64_t Revision)
		{
			return Ref && Ref.Get()->State_ == State && State->Revision == Revision;
		}
	};

	namespace
	{
		enum class TImageFault
		{
			None,
			Create,
			Add
		};
		thread_local TImageFault ImageFault = TImageFault::None;
		thread_local unsigned ImageFaultRemaining = 0;
		thread_local void (*ImageHandleDestroyHook)(HIMAGELIST) = nullptr;
		std::atomic<std::uint64_t> ImageHandlesCreated{ 0 }, ImageHandlesDestroyed{ 0 }, ImageDetaches{ 0 };

		bool ConsumeImageFault(TImageFault Fault)
		{
			if (ImageFault != Fault)
				return false;
			if (ImageFaultRemaining)
			{
				--ImageFaultRemaining;
				return false;
			}
			ImageFault = TImageFault::None;
			return true;
		}
	}
}
