namespace
{
	namespace fs = std::filesystem;

	fs::path ResolveFileControlDirectory(const fs::path& Base, const fs::path& Input)
	{
		if (Input.has_root_name() && !Input.is_absolute())
			throw std::invalid_argument("Use an absolute drive path.");
		const auto Path = fs::canonical(Base / Input);
		if (!fs::is_directory(Path))
			throw std::invalid_argument("The path is not a directory.");
		return Path;
	}

	wchar_t FileControlDrive(const fs::path& Path)
	{
		const auto Root = Path.root_name().wstring();
		return Root.size() == 2 && Root[1] == L':' ? static_cast<wchar_t>(towupper(Root[0])) : 0;
	}

	fs::path DriveRoot(wchar_t Drive)
	{
		Drive = static_cast<wchar_t>(towupper(Drive));
		if (Drive < L'A' || Drive > L'Z')
			throw std::invalid_argument("Drive requires a letter from A through Z.");
		return std::wstring(1, Drive) + L":\\";
	}

	std::vector<std::wstring_view> FileControlViews(const std::vector<std::wstring>& Rows)
	{
		return { Rows.begin(), Rows.end() };
	}

	std::vector<std::wstring> SplitFileSpec(std::wstring_view Value, wchar_t Separator)
	{
		std::vector<std::wstring> Parts;
		while (true)
		{
			const auto Pos = Value.find(Separator);
			if (Pos == 0 || Value.empty())
				throw std::invalid_argument("An empty file pattern or filter entry is invalid.");
			Parts.emplace_back(Value.substr(0, Pos));
			if (Pos == Value.npos)
				return Parts;
			Value.remove_prefix(Pos + 1);
		}
	}

	void CheckFileMask(std::wstring_view Value)
	{
		for (const auto& Mask : SplitFileSpec(Value, L';'))
		{
			if (Mask.find_first_of(LR"(/\:|)") != Mask.npos || Mask.find(L'\0') != Mask.npos)
				throw std::invalid_argument("Mask requires file name patterns.");
		}
	}

	std::vector<std::wstring> FileFilterPairs(std::wstring_view Value)
	{
		if (Value.empty())
			return {};
		auto Parts = SplitFileSpec(Value, L'|');
		if (Parts.size() % 2)
			throw std::invalid_argument("Filter requires description and mask pairs.");
		for (std::size_t I = 1; I < Parts.size(); I += 2)
			CheckFileMask(Parts[I]);
		return Parts;
	}

	constexpr unsigned FileTypeMask = 127;

	void ValidateFileType(const TPropertyValue& Value)
	{
		const auto Flags = std::get<std::int64_t>(Value);
		if (Flags < 0 || Flags > FileTypeMask)
			throw std::out_of_range("Invalid file type flags.");
	}

	struct TFileNamesLess
	{
		bool operator()(const std::wstring& A, const std::wstring& B) const
		{
			return CompareStringOrdinal(A.c_str(), -1, B.c_str(), -1, TRUE) == CSTR_LESS_THAN;
		}
	};
} // namespace

namespace Detail
{
	struct TFileListGlyphs
	{
		using TIcon = std::unique_ptr<std::remove_pointer_t<HICON>, decltype(&DestroyIcon)>;
		std::map<std::pair<SHSTOCKICONID, bool>, TIcon> Icons;
		TFixedListRowMetrics Metrics{};

		void Measure(HWND Window, bool Glyphs, int Gap)
		{
			const TDpi Dpi(GetDpiForWindow(Window));
			const auto Dc = GetDC(Window);
			if (!Dc)
				NativeError("Measure file list");
			const auto Font = reinterpret_cast<HFONT>(SendMessageW(Window, WM_GETFONT, 0, 0));
			const auto Old = SelectObject(Dc, Font);
			TEXTMETRICW Text{};
			const auto Measured = GetTextMetricsW(Dc, &Text);
			SelectObject(Dc, Old);
			ReleaseDC(Window, Dc);
			if (!Measured)
				NativeError("Measure file list text");
			const SIZE Size{ GetSystemMetricsForDpi(SM_CXSMICON, Dpi.Value), GetSystemMetricsForDpi(SM_CYSMICON, Dpi.Value) };
			if (!Glyphs || Size.cx != Metrics.Artwork.cx)
				Icons.clear();
			const auto Spacing = LogicalToPixels(TLogicalSize{ 2, Gap }, Dpi);
			Metrics = Glyphs ? TFixedListRowMetrics{ Spacing.Width, Size, static_cast<int>(std::max(Text.tmHeight, Size.cy + Spacing.Height)) }
							 : TFixedListRowMetrics{ 1, {}, Text.tmHeight };
		}

		void SizeList(HWND Window, bool Glyphs = true)
		{
			if (!Window)
				return;
			Measure(Window, Glyphs, 1);
			if (SendMessageW(Window, LB_SETITEMHEIGHT, 0, Metrics.Height) == LB_ERR)
				throw std::runtime_error("Set file list row height");
			InvalidateRect(Window, nullptr, TRUE);
		}

		void SizeCombo(HWND Window)
		{
			if (!Window)
				return;
			Measure(Window, true, 0);
			if (SendMessageW(Window, CB_SETITEMHEIGHT, 0, Metrics.Height) == CB_ERR ||
				SendMessageW(Window, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), Metrics.Height) == CB_ERR)
				throw std::runtime_error("Set drive row height");
		}

		HICON Icon(SHSTOCKICONID Kind, bool Current)
		{
			const std::pair Key{ Kind, Current };
			const auto Found = Icons.find(Key);
			if (Found != Icons.end())
				return Found->second.get();
			SHSTOCKICONINFO Info{ sizeof(Info) };
			const auto Size = Metrics.Artwork.cx > GetSystemMetrics(SM_CXSMICON) ? SHGSI_LARGEICON : SHGSI_SMALLICON;
			const auto Result = SHGetStockIconInfo(Kind, SHGSI_ICON | Size | (Current ? SHGSI_SELECTED : 0), &Info);
			if (FAILED(Result))
				throw std::system_error(Result, std::system_category(), "Get file list icon");
			return Icons.emplace(Key, TIcon(Info.hIcon, DestroyIcon)).first->second.get();
		}

		void Draw(TWinControl& Control, const DRAWITEMSTRUCT& Item, std::wstring_view Label, SHSTOCKICONID Kind, int Level = 0, bool Current = false)
		{
			const auto View = TNativeContentAccess::View(Control);
			if (!View || !TNativeContentAccess::Current(Control, *View))
				return;
			const bool Selected = (Item.itemState & ODS_SELECTED) != 0;
			const bool Disabled = (Item.itemState & ODS_DISABLED) || !Control.GetEnabled();
			const TFixedListRowColors Colors{ Selected ? ::Dcl::SystemColorBrush(COLOR_HIGHLIGHT) : View->Background->GetHandle(),
				Disabled       ? View->DisabledText->GetProjection().Color
					: Selected ? ::Dcl::SystemColor(COLOR_HIGHLIGHTTEXT)
							   : View->Text->GetProjection().Color };
			const auto Font = reinterpret_cast<HFONT>(SendMessageW(Item.hwndItem, WM_GETFONT, 0, 0));
			const auto Indent = Level * 2 * Metrics.Padding;
			auto Row = Metrics;
			Row.Artwork.cx += Indent;
			DrawFixedListRow(Item, Row, Font, Colors, Label,
				[&](HDC Dc, RECT Bounds)
				{
					if (Metrics.Artwork.cx &&
						!DrawIconEx(
							Dc, Bounds.left + Indent, Bounds.top, Icon(Kind, Current), Metrics.Artwork.cx, Metrics.Artwork.cy, 0, nullptr, DI_NORMAL))
						NativeError("Draw file list icon");
				});
		}
	};

	SHSTOCKICONID DriveIcon(UINT Type)
	{
		switch (Type)
		{
			case DRIVE_REMOVABLE:
				return SIID_DRIVEREMOVE;
			case DRIVE_FIXED:
				return SIID_DRIVEFIXED;
			case DRIVE_REMOTE:
				return SIID_DRIVENET;
			case DRIVE_CDROM:
				return SIID_DRIVECD;
			case DRIVE_RAMDISK:
				return SIID_DRIVERAM;
			default:
				return SIID_DRIVEUNKNOWN;
		}
	}

	SHSTOCKICONID FileIcon(std::wstring_view Name)
	{
		const auto Dot = Name.rfind(L'.');
		if (Dot != Name.npos)
		{
			const auto Ext = Name.substr(Dot);
			for (auto Value : { L".exe", L".com", L".bat", L".pif" })
				if (CompareStringOrdinal(Ext.data(), static_cast<int>(Ext.size()), Value, -1, TRUE) == CSTR_EQUAL)
					return SIID_APPLICATION;
		}
		return SIID_DOCNOASSOC;
	}

	struct TFileControlAccess
	{
		template<class C, class T, auto Field>
		static void Assign(C& Owner, TComponentRef<T> Value)
		{
			Owner.CheckMutable();
			if (Value.GetIdentity())
			{
				if (!Value)
					throw std::invalid_argument("File control link has expired.");
				Owner.CheckRelationship(*Value.Get());
			}
			auto Before = Owner.*Field;
			Owner.*Field = Value;
			Connect(Owner, Before, Value);
		}

		static void UpdatePartner(TFileListBox& F)
		{
			F.UpdateEdit();
		}

		static void UpdatePartner(TDirectoryListBox& D)
		{
			if (auto* Label = D.DirLabel_.Get())
				Label->SetCaption(D.Directory_.wstring());
		}

		template<class C>
		static void LinkPartner(C& Source)
		{
			if (Source.GetMode() != TCreationMode::Runtime)
				return;
			if (!Source.IsLoading())
			{
				UpdatePartner(Source);
				return;
			}

			// The partner's authored caption must survive verification of the full form.
			struct TLinkedCaption final : TFormPublication
			{
				void Prepare(TComponent& Component) const override
				{
					UpdatePartner(static_cast<C&>(Component));
				}
			};

			static const TLinkedCaption Publication;
			Publication.Register(Source);
		}

		static void Connect(TFileListBox& F, TComponentRef<TTextEdit>, TComponentRef<TTextEdit>)
		{
			LinkPartner(F);
		}

		static void Connect(TDirectoryListBox& D, TComponentRef<TLabel>, TComponentRef<TLabel>)
		{
			LinkPartner(D);
		}

		static void Connect(TDirectoryListBox& D, TComponentRef<TFileListBox> Old, TComponentRef<TFileListBox> F)
		{
			if (Old && Old.Get()->DirectoryList_.Get() == &D)
				Old.Get()->DirectoryList_ = {};
			if (F)
			{
				F.Get()->DirectoryList_ = TComponentRef<TDirectoryListBox>(D);
				if (D.GetMode() == TCreationMode::Runtime)
					F.Get()->SetDirectory(D.Directory_);
			}
		}

		static void Connect(TDriveComboBox& B, TComponentRef<TDirectoryListBox> Old, TComponentRef<TDirectoryListBox> D)
		{
			if (Old && Old.Get()->DriveCombo_.Get() == &B)
				Old.Get()->DriveCombo_ = {};
			if (D)
			{
				D.Get()->DriveCombo_ = TComponentRef<TDriveComboBox>(B);
				B.SelectDrive(D.Get()->GetDrive());
			}
		}

		static void Connect(TFilterComboBox& B, TComponentRef<TFileListBox>, TComponentRef<TFileListBox> F)
		{
			if (F && B.GetMode() == TCreationMode::Runtime)
				F.Get()->SetMask(B.GetMask());
		}

		template<class C, class T, auto Field>
		struct TWrite final : TPreparedPropertyWrite
		{
			TComponentRef<C> Owner;
			TComponentRef<T> Before, After;

			TWrite(C& Ctl, TComponentRef<T> Value)
				: Owner(Ctl)
				, Before(Ctl.*Field)
				, After(Value)
			{
				if (After)
					Ctl.CheckRelationship(*After.Get());
			}

			bool IsCurrent() const override
			{
				return Owner && (Owner.Get()->*Field).GetIdentity() == Before.GetIdentity() && (!After.GetIdentity() || After);
			}

			void Publish() noexcept override
			{
				Owner.Get()->*Field = After;
			}

			void Complete() override
			{
				if (Owner)
					Connect(*Owner.Get(), Before, After);
			}
		};

		template<class T>
		static TComponentRef<T> Decode(const TPropertyValue& V)
		{
			const auto& R = std::get<TComponentRef<TComponent>>(V);
			return R ? TComponentRef<T>(DescriptorReceiver<T>(*R.Get())) : TComponentRef<T>{};
		}

		template<class C, class T, auto Field>
		static TPropertyDescriptor Link(const char* Name, std::wstring_view Description)
		{
			return { Name, TValueKind::ComponentReference,
				[](const TComponent& O) -> TPropertyValue
				{
					return TComponentRef<TComponent>(DescriptorReceiver<C>(O).*Field);
				},
				[](TComponent& O, const TPropertyValue& V)
				{
					Assign<C, T, Field>(DescriptorReceiver<C>(O), Decode<T>(V));
				},
				&T::StaticIdentity(), TPropertyRole::PersistentValue, nullptr, nullptr,
				[](TComponent& O)
				{
					(void)DescriptorReceiver<C>(O);
				},
				Description, {}, TReferenceLoadPhase::References, nullptr,
				[](TComponent& O, std::span<const TPropertyValue>, std::span<const TPropertyValue> V) -> std::unique_ptr<TPreparedPropertyWrite>
				{
					return std::make_unique<TWrite<C, T, Field>>(DescriptorReceiver<C>(O), Decode<T>(V.front()));
				},
				{}, TReferenceDeletion::Clear };
		}

		static void ProjectFileGlyphs(TComponent& Target)
		{
			auto& List = static_cast<TFileListBox&>(Target);
			List.Glyphs_->SizeList(List.GetHandle(), List.ShowGlyphs_);
		}

		static void Draw(TFileListBox& List, const DRAWITEMSTRUCT& Item, std::wstring_view Label)
		{
			List.Glyphs_->Draw(List, Item, Label,
				!List.ShowGlyphs_                        ? SIID_DOCNOASSOC
					: Item.itemID < List.DirectoryCount_ ? SIID_FOLDER
														 : FileIcon(Label));
		}

		static void Draw(TDirectoryListBox& List, const DRAWITEMSTRUCT& Item, std::wstring_view Label)
		{
			const auto Index = static_cast<std::size_t>(Item.itemID);
			const bool Child = Index > List.CurrentDirectory_;
			List.Glyphs_->Draw(List, Item, Label, Child ? SIID_FOLDER : SIID_FOLDEROPEN, static_cast<int>(Child ? List.CurrentDirectory_ + 1 : Index),
				Index == List.CurrentDirectory_);
		}

		static void Draw(TDriveComboBox& Combo, const DRAWITEMSTRUCT& Item, std::wstring_view Label)
		{
			const auto Type = Label.empty() || Label.front() < L'A' || Label.front() > L'Z' ? DRIVE_UNKNOWN : Combo.DriveTypes_[Label.front() - L'A'];
			Combo.Glyphs_->Draw(Combo, Item, Label, DriveIcon(Type));
		}

		template<class C>
		static bool DrawItem(C& Control, UINT Message, LPARAM LParam, LRESULT& Result)
		{
			if (Message != WM_DRAWITEM)
				return false;
			const auto& Item = *reinterpret_cast<const DRAWITEMSTRUCT*>(LParam);
			if (Item.itemID == UINT(-1))
				Draw(Control, Item, {});
			else if (Item.itemID < Control.GetItemCount())
				Draw(Control, Item, Control.GetItem(Item.itemID));
			Result = TRUE;
			return true;
		}

		static void Sync(TDirectoryListBox& D)
		{
			if (D.DriveCombo_)
				D.DriveCombo_.Get()->SelectDrive(D.GetDrive());
			if (D.FileList_)
				D.FileList_.Get()->SetDirectory(D.Directory_);
			LinkPartner(D);
		}
	};
} // namespace Detail

bool TFileListBox::GetShowGlyphs() const
{
	GetContext().CheckThread();
	return ShowGlyphs_;
}

void TFileListBox::SetShowGlyphs(bool Value)
{
	CheckMutable();
	if (ShowGlyphs_ == Value)
		return;
	ShowGlyphs_ = Value;
	Detail::TFileControlAccess::ProjectFileGlyphs(*this);
}

DWORD TFileListBox::AdditionalWindowStyle() const noexcept
{
	return LBS_OWNERDRAWFIXED | LBS_HASSTRINGS;
}

bool TFileListBox::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	return Detail::TFileControlAccess::DrawItem(*this, Message, LParam, Result) || TListBox::ReflectedQuery(Message, WParam, LParam, Result);
}

void TFileListBox::PresentationChanged(const TPresentationChange& Change)
{
	TListBox::PresentationChanged(Change);
	if ((Change.Flags & (TPresentationChangeFlags::Dpi | TPresentationChangeFlags::Font)) != TPresentationChangeFlags::None)
		Detail::TFileControlAccess::ProjectFileGlyphs(*this);
}

TFileListBox::TFileListBox(TConstructionKey Key)
	: TListBox(Key)
	, Glyphs_(std::make_shared<Detail::TFileListGlyphs>())
	, Directory_(fs::current_path())
	, OnChange_(*this)
{
}

DWORD TDirectoryListBox::AdditionalWindowStyle() const noexcept
{
	return LBS_OWNERDRAWFIXED | LBS_HASSTRINGS;
}

bool TDirectoryListBox::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	return Detail::TFileControlAccess::DrawItem(*this, Message, LParam, Result) || TListBox::ReflectedQuery(Message, WParam, LParam, Result);
}

void TDirectoryListBox::PresentationChanged(const TPresentationChange& Change)
{
	TListBox::PresentationChanged(Change);
	if ((Change.Flags & (TPresentationChangeFlags::Dpi | TPresentationChangeFlags::Font)) != TPresentationChangeFlags::None)
		Glyphs_->SizeList(GetHandle());
}

TDirectoryListBox::TDirectoryListBox(TConstructionKey Key)
	: TListBox(Key)
	, Glyphs_(std::make_shared<Detail::TFileListGlyphs>())
	, Directory_(fs::current_path())
	, OnChange_(*this)
{
}

DWORD TDriveComboBox::AdditionalWindowStyle() const noexcept
{
	return CBS_OWNERDRAWFIXED | CBS_HASSTRINGS;
}

bool TDriveComboBox::ReflectedQuery(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	return Detail::TFileControlAccess::DrawItem(*this, Message, LParam, Result) || TComboBox::ReflectedQuery(Message, WParam, LParam, Result);
}

void TDriveComboBox::PresentationChanged(const TPresentationChange& Change)
{
	TComboBox::PresentationChanged(Change);
	if ((Change.Flags & (TPresentationChangeFlags::Dpi | TPresentationChangeFlags::Font)) != TPresentationChangeFlags::None)
		Glyphs_->SizeCombo(GetHandle());
}

TDriveComboBox::TDriveComboBox(TConstructionKey Key)
	: TComboBox(Key)
	, Glyphs_(std::make_shared<Detail::TFileListGlyphs>())
	, Drive_(FileControlDrive(fs::current_path()))
{
}

TFilterComboBox::TFilterComboBox(TConstructionKey Key)
	: TComboBox(Key)
{
}

std::wstring TFileListBox::GetMask() const
{
	GetContext().CheckThread();
	return Mask_;
}

void TFileListBox::SetMask(const std::wstring& Value)
{
	CheckMutable();
	CheckFileMask(Value);
	if (Mask_ == Value)
		return;
	Mask_ = Value;
	Refresh();
}

TFileType TFileListBox::GetFileType() const
{
	GetContext().CheckThread();
	return FileType_;
}

void TFileListBox::SetFileType(TFileType Value)
{
	CheckMutable();
	ValidateFileType(static_cast<std::int64_t>(Value));
	if (FileType_ == Value)
		return;
	FileType_ = Value;
	Refresh();
}

fs::path TFileListBox::GetDirectory() const
{
	GetContext().CheckThread();
	return Directory_;
}

void TFileListBox::SetDirectory(const fs::path& Path)
{
	CheckMutable();
	const auto Next = ResolveFileControlDirectory(Directory_, Path);
	if (Directory_ == Next)
		return;
	Directory_ = Next;
	Refresh();
}

wchar_t TFileListBox::GetDrive() const
{
	return FileControlDrive(GetDirectory());
}

void TFileListBox::SetDrive(wchar_t Value)
{
	SetDirectory(DriveRoot(Value));
}

std::wstring_view TFileListBox::FileNameAt(std::size_t Index) const
{
	const auto EntryName = GetItem(Index);
	return Index < DirectoryCount_ ? EntryName.substr(1, EntryName.size() - 2) : EntryName;
}

fs::path TFileListBox::GetFileName() const
{
	const auto Index = GetCurrentIndex();
	return Index ? Directory_ / FileNameAt(*Index) : fs::path{};
}

void TFileListBox::SetFileName(const fs::path& Path)
{
	CheckMutable();
	if (Path.has_parent_path())
	{
		const auto Dir = ResolveFileControlDirectory(Directory_, Path.parent_path());
		if (DirectoryList_)
			DirectoryList_.Get()->SetDirectory(Dir);
		SetDirectory(Dir);
	}
	const auto FilePart = Path.filename().wstring();
	std::optional<std::size_t> Match;
	if (!FilePart.empty())
	{
		const auto Count = GetItemCount();
		for (std::size_t I = 0; I < Count; ++I)
		{
			const auto EntryName = FileNameAt(I);
			if (CompareStringOrdinal(EntryName.data(), static_cast<int>(EntryName.size()), FilePart.c_str(), -1, TRUE) == CSTR_EQUAL)
			{
				Match = I;
				break;
			}
		}
		if (!Match)
			throw std::invalid_argument("File is outside the displayed list.");
	}
	SetSelectedIndex(Match);
	UpdateEdit();
}

void TFileListBox::UpdateEdit()
{
	if (auto* Edit = FileEdit_.Get(); Edit && GetMode() == TCreationMode::Runtime)
	{
		const auto File = GetFileName();
		Edit->SetText(File.empty() ? Mask_ : File.filename().wstring());
		Edit->SelectAll();
	}
}

void TFileListBox::NativeHandleCreated()
{
	TListBox::NativeHandleCreated();
	Detail::TFileControlAccess::ProjectFileGlyphs(*this);
	Refresh();
}

void TFileListBox::Refresh()
{
	if (HandleAllocated() && GetMode() == TCreationMode::Runtime)
		Update();
}

void TFileListBox::Update()
{
	CheckMutable();
	// The first six bits correspond to the directory search attributes. Normal is a separate inclusion rule.
	const auto Flags = static_cast<unsigned>(FileType_);
	const auto Attributes = Flags & ~static_cast<unsigned>(TFileType::Normal);
	const auto Excluded = (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM) & ~Attributes;
	const bool Normal = (Flags & static_cast<unsigned>(TFileType::Normal)) != 0;
	std::set<std::wstring, TFileNamesLess> Directories, Names;
	for (const auto& Pattern : SplitFileSpec(Mask_, L';'))
	{
		WIN32_FIND_DATAW Data{};
		const auto Search = FindFirstFileW((Directory_ / Pattern).c_str(), &Data);
		if (Search == INVALID_HANDLE_VALUE)
		{
			if (GetLastError() == ERROR_FILE_NOT_FOUND)
				continue;
			NativeError("Enumerate file list");
		}

		struct TClose
		{
			HANDLE Search;

			~TClose()
			{
				FindClose(Search);
			}
		} Close{ Search };

		do
		{
			const auto Actual = Data.dwFileAttributes;
			if ((Actual & Excluded) || (!Normal && !(Actual & Attributes)))
				continue;
			if (Actual & FILE_ATTRIBUTE_DIRECTORY)
				Directories.emplace(L"[" + std::wstring(Data.cFileName) + L"]");
			else
				Names.emplace(Data.cFileName);
		}
		while (FindNextFileW(Search, &Data));
		if (GetLastError() != ERROR_NO_MORE_FILES)
			NativeError("Enumerate next file");
	}
	std::vector<std::wstring_view> Views;
	Views.reserve(Directories.size() + Names.size());
	Views.insert(Views.end(), Directories.begin(), Directories.end());
	Views.insert(Views.end(), Names.begin(), Names.end());
	DirectoryCount_ = Directories.size();
	SetItems(Views);
	UpdateEdit();
}

fs::path TDirectoryListBox::GetDirectory() const
{
	GetContext().CheckThread();
	return Directory_;
}

wchar_t TDirectoryListBox::GetDrive() const
{
	return FileControlDrive(GetDirectory());
}

void TDirectoryListBox::SetDrive(wchar_t Value)
{
	SetDirectory(DriveRoot(Value));
}

void TDirectoryListBox::SetDirectory(const fs::path& Path)
{
	CheckMutable();
	const auto Next = ResolveFileControlDirectory(Directory_, Path);
	if (Directory_ == Next)
		return;
	Directory_ = Next;
	Refresh();
	Detail::TFileControlAccess::Sync(*this);
	if (IsApplicationReady())
		OnChange_.Invoke();
}

void TDirectoryListBox::NativeHandleCreated()
{
	TListBox::NativeHandleCreated();
	Glyphs_->SizeList(GetHandle());
	Refresh();
}

void TDirectoryListBox::Refresh()
{
	if (HandleAllocated() && GetMode() == TCreationMode::Runtime)
		Update();
}

void TDirectoryListBox::Update()
{
	CheckMutable();
	std::vector<fs::path> Paths;
	for (auto P = Directory_;; P = P.parent_path())
	{
		Paths.push_back(P);
		if (P == P.root_path())
			break;
	}
	std::ranges::reverse(Paths);
	const auto Current = Paths.size() - 1;
	std::set<std::wstring, TFileNamesLess> Subdirs;
	for (const auto& Entry : fs::directory_iterator(Directory_))
		if (Entry.is_directory())
			Subdirs.insert(Entry.path().filename().wstring());
	for (const auto& Child : Subdirs)
		Paths.push_back(Directory_ / Child);
	std::vector<std::wstring> Names;
	for (const auto& P : Paths)
		Names.push_back((P == P.root_path() ? P : P.filename()).wstring());
	CurrentDirectory_ = Current;
	SetItems(FileControlViews(Names), Current);
	Paths_.swap(Paths);
}

void TDirectoryListBox::OpenCurrent()
{
	if (const auto I = GetCurrentIndex())
		SetDirectory(Paths_.at(*I));
}

wchar_t TDriveComboBox::GetDrive() const
{
	GetContext().CheckThread();
	return Drive_;
}

void TDriveComboBox::SelectDrive(wchar_t Value)
{
	Drive_ = Value;
	for (std::size_t I = 0; I < GetItemCount(); ++I)
		if (GetItem(I).front() == Value)
		{
			SetSelectedIndex(I);
			return;
		}
	SetSelectedIndex(std::nullopt);
}

void TDriveComboBox::SetDrive(wchar_t Value)
{
	CheckMutable();
	const auto Root = DriveRoot(Value);
	if (DirList_ && GetMode() == TCreationMode::Runtime && DirList_.Get()->GetDrive() != FileControlDrive(Root))
		DirList_.Get()->SetDirectory(Root);
	SelectDrive(FileControlDrive(Root));
}

void TDriveComboBox::Update()
{
	CheckMutable();
	const DWORD Bits = GetLogicalDrives();
	if (!Bits)
		NativeError("Enumerate logical drives");
	std::vector<std::wstring> Drives;
	for (int I = 0; I < 26; ++I)
		if (Bits & (DWORD{ 1 } << I))
		{
			Drives.push_back(DriveRoot(static_cast<wchar_t>(L'A' + I)).wstring());
			DriveTypes_[I] = GetDriveTypeW(Drives.back().c_str());
		}
	SetItems(FileControlViews(Drives));
	SelectDrive(Drive_);
}

void TDriveComboBox::NativeHandleCreated()
{
	TComboBox::NativeHandleCreated();
	Glyphs_->SizeCombo(GetHandle());
	Refresh();
}

void TDriveComboBox::Refresh()
{
	if (HandleAllocated() && GetMode() == TCreationMode::Runtime)
		Update();
}

std::wstring TFilterComboBox::GetFilter() const
{
	GetContext().CheckThread();
	return Filter_;
}

void TFilterComboBox::SetFilter(const std::wstring& Value)
{
	CheckMutable();
	(void)FileFilterPairs(Value);
	Filter_ = Value;
	Refresh();
}

void TFilterComboBox::NativeHandleCreated()
{
	TComboBox::NativeHandleCreated();
	Refresh();
}

void TFilterComboBox::Refresh()
{
	const auto Parts = FileFilterPairs(Filter_);
	std::vector<std::wstring> Labels, Masks;
	for (std::size_t I = 0; I < Parts.size(); I += 2)
	{
		Labels.push_back(Parts[I]);
		Masks.push_back(Parts[I + 1]);
	}
	SetItems(FileControlViews(Labels), Labels.empty() ? std::optional<std::size_t>{} : 0u);
	Masks_.swap(Masks);
	SelectionChanged();
}

std::wstring TFilterComboBox::GetMask() const
{
	const auto I = GetCurrentIndex();
	return I ? Masks_.at(*I) : L"*.*";
}

void TFilterComboBox::SetFilterIndex(std::size_t Index)
{
	SetSelectedIndex(Index);
	SelectionChanged();
}

void TFileListBox::SelectionChanged()
{
	UpdateEdit();
	if (IsApplicationReady())
		OnChange_.Invoke();
}

void TDriveComboBox::SelectionChanged()
{
	if (const auto Index = GetCurrentIndex())
		SetDrive(GetItem(*Index).front());
}

void TFilterComboBox::SelectionChanged()
{
	Detail::TFileControlAccess::Connect(*this, {}, FileList_);
}

bool TDirectoryListBox::NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_KEYDOWN && WParam == VK_RETURN && IsApplicationReady())
	{
		OpenCurrent();
		Result = 0;
		return true;
	}
	return TListBox::NativeMessage(Message, WParam, LParam, Result);
}

bool TDirectoryListBox::ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result)
{
	if (Message == WM_COMMAND && HIWORD(WParam) == LBN_DBLCLK && Detail::TControlInputAccess::Eligible(*this))
	{
		const TComponentRef<TDirectoryListBox> Live(*this);
		Detail::TControlInputAccess::NativeDoubleClick(*this);
		if (Live)
			OpenCurrent();
		Result = 0;
		return true;
	}
	return TListBox::ReflectedMessage(Message, WParam, LParam, Result);
}
