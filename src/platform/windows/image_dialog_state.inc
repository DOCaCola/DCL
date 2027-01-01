namespace Detail
{
	struct TImageListDialogState
	{
		struct TAsset
		{
			TImageAsset Image;
			std::optional<std::size_t> Original;
			std::uint64_t Token;
		};

		using TAssets = std::vector<std::shared_ptr<const TAsset>>;

		struct TSnapshot
		{
			TAssets Assets;
			TPixelSize Source{ 16, 16 };
			TLogicalSize Display{ 16, 16 };
			TImageColorDepth Depth = TImageColorDepth::Color32;
			std::optional<std::uint64_t> Selected;
			std::optional<TPixelSize> Variant;
		};

		using TSnapshotPtr = std::shared_ptr<const TSnapshot>;
		enum class TPublication
		{
			Edit,
			Selection,
			Reset,
			History
		};

		struct TPreparedView
		{
			std::shared_ptr<TImageList> GridSource;
			std::optional<TNativeImageView> GridView;
			std::shared_ptr<const TImageDialogPreviewState> Preview;
			TListItemCollection AssetRows, VariantRows;
			bool PopulateProfile = true;
		};

		TComponentRef<TImageListDialog> Dialog;
		TImageListDialogOptions Options;
		TSnapshotPtr Draft = std::make_shared<const TSnapshot>();
		std::vector<TSnapshotPtr> History;
		std::size_t HistoryPosition = 0;
		std::shared_ptr<TImageList> GridSource;
		std::optional<TNativeImageView> GridView;
		std::shared_ptr<const TImageDialogPreviewState> Preview;
		std::optional<TPropertyDialogValue> Accepted;
		std::exception_ptr Error;
		std::uint64_t Generation = 0, NextToken = 1;
		bool Executing = false, Aborted = false, Projecting = false, ViewPending = false, Configured = false;

		TPanel *Content, *AssetPane, *DetailsPane, *ProfilePane, *PreviewPane;
		TToolBar *Toolbar, *VariantToolbar, *ProfileToolbar, *HistoryToolbar;
		TListView *Grid, *Variants;
		TActionList* Actions;
		TImageList *CommandImages = nullptr, *HistoryImages = nullptr, *ProfileImages = nullptr;
		std::array<TAction*, 5> AssetCommands{};
		std::array<TAction*, 3> VariantCommands{};
		std::array<TAction*, 2> HistoryCommands{};
		TAction* ProfileCommand = nullptr;
		std::array<TTextEdit*, 4> ProfileFields{};
		std::array<TLabel*, 5> ProfileLabels{};
		TComboBox* Depth;
		TComboBox* ImportAlpha;
		TPanel* ImportPane;
		std::array<TImageVariantPreview*, 4> PreviewControls{};
		std::array<TLabel*, 4> PreviewLabels{};
		TLabel *Status, *Help;
		TButton *Ok, *Cancel, *None;
		TCheckBox* ConfirmIndexes;

		bool ChangesSharedIndexes(const TImageListEditValue& Value) const
		{
			if (Options.Mode == TImageListDialogMode::EditShared)
				for (std::size_t Index = 0; Index < Value.OriginalToFinal.size(); ++Index)
					if (Value.OriginalToFinal[Index] != Index)
						return true;
			return false;
		}

		explicit TImageListDialogState(TImageListDialog&);

		TImageListDialog& Form() const
		{
			return *Dialog.Get();
		}

		bool Current();
		bool ImportCurrent(std::uint64_t);
		void Abort();
		void Configure();
		void Resize(TPixelSize);
		void CloseNativePreviews() noexcept;
		TImageListDialogResult Execute(TForm&, const TImageListDialogOptions&, int);
		static bool SameContent(const TSnapshot&, const TSnapshot&);
		static std::optional<std::size_t> Selected(const TSnapshot&);
		static std::string VariantKey(TPixelSize);
		TImageListEditValue Candidate(const TSnapshot&) const;
		TPreparedView PrepareView(const TSnapshot&);
		void Publish(TSnapshotPtr, TPublication = TPublication::Edit, std::optional<std::size_t> Position = {});
		void ProjectRows(const TPreparedView&);
		void ProjectViewNoThrow() noexcept;
		void SelectAsset();
		void SelectVariant();
		void UpdateActions();
		void UpdateProfileFields();
		void ApplyProfile();
		void ApplyProfile(TPixelSize, TLogicalSize, TImageColorDepth);
		void HistoryStep(bool);
		void Import(const std::filesystem::path&, bool);
		void ImportVariant(const std::filesystem::path&, bool);
		void ChooseFile(bool, bool Variant = false);
		void Remove();
		void RemoveVariant();
		void Move(int);
		void Accept();
		void AcceptValue(const TPropertyDialogValue&);

		template<class F>
		void Edit(F&& Operation, const std::filesystem::path* Path = nullptr)
		{
			if (ViewPending || Options.Mode == TImageListDialogMode::Choose || !Current())
				return;
			const auto Before = Draft;
			try
			{
				Operation();
			}
			catch (const TImageError&)
			{
				Refused(std::current_exception(), Before, Path);
			}
			catch (const std::invalid_argument&)
			{
				Refused(std::current_exception(), Before, Path);
			}
		}

		void Refused(std::exception_ptr, const TSnapshotPtr&, const std::filesystem::path*);
	};
}
