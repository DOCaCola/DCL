void StoredFileLinks(TUiContext& Ui)
{
	const auto Check = [](const TLoadedForm& Form, bool Design)
	{
		const auto& Root = Form.GetRoot();
		auto& Files = *GetFormComponent<TFileListBox>(Root, "Files").Get();
		auto& Directories = *GetFormComponent<TDirectoryListBox>(Root, "Directories").Get();
		auto& Edit = *GetFormComponent<TTextEdit>(Root, "FileName").Get();
		auto& Label = *GetFormComponent<TLabel>(Root, "Path").Get();
		CHECK(Files.ShowGlyphs);
		CHECK(Files.GetFileEdit().Get() == &Edit && Directories.GetDirLabel().Get() == &Label && Directories.GetFileList().Get() == &Files);
		CHECK(Edit.GetText() == (Design ? L"Choose a file" : L"*.txt"));
		CHECK(Label.GetCaption() == (Design ? L"Current folder" : Directories.GetDirectory().wstring()));
	};
	Check(DclForm_FileLinks::Load(Ui), false);
	TFormLoadOptions Options;
	Options.Components = DclForm_FileLinks::MakeComponentSet();
	const auto Document = ReadForm(DclForm_FileLinks::GetSource(), Options.Components->GetCatalog());
	Check(LoadForm(Ui, Document, Options), false);
	Options.Mode = TConstructionMode::Design();
	auto Design = LoadForm(Ui, Document, Options);
	Check(Design, true);
	CHECK(Design.GetSource() == Document);
}

void ClassicControls()
{
	TOwnedLease Lease;
	StoredFileLinks(Lease.Ui());
	auto& Form = *Lease.Host();
	Form.Name = "Classic";
	auto& Outline = Form.Create<TOutline>();
	Outline.Name = "Outline";
	Outline.Parent = &Form;
	Outline.Lines = TStringList(std::array<std::wstring_view, 3>{ L"First", L"\tChild", L"Second" });
	auto& Header = Form.Create<THeader>();
	Header.Name = "Header";
	Header.Parent = &Form;
	Header.Sections = TStringList(std::array<std::wstring_view, 2>{ L"Name", L"Location" });
	auto& Book = Form.Create<TTabbedNotebook>();
	Book.Name = "Book";
	Book.Parent = &Form;
	Book.Pages = TStringList(std::array<std::wstring_view, 4>{ L"One", L"Two", L"Three", L"Four" });
	for (std::size_t I = 0; I < Book.GetPageCount(); ++I)
		Book.GetPage(I).Name = "Page" + std::to_string(I + 1);
	auto& Files = Form.Create<TFileListBox>();
	Files.Name = "Files";
	CHECK(!Files.ShowGlyphs);
	Files.ShowGlyphs = true;
	Files.Parent = &Form;
	Files.Mask = L"*.txt;*.bin";
	Files.FileType = TFileType::Normal | TFileType::Hidden;
	CHECK(Files.StaticClass().FindProperty("FileType")->GetSetMembers().size() == 7);
	Form.Realize();
	int Expanded = 0;
	Outline.GetOnExpand().BindRuntime(Form,
		[&](TComponent&, int Index)
		{
			Expanded += Index == 0;
		});
	Outline.FullExpand();
	Outline.SetSelectedIndex(1);
	CHECK(Outline.GetRowCount() == 3 && Outline.GetFullPath(1) == LR"(First\Child)" && Expanded == 1);
	Outline.FullCollapse();
	CHECK(Outline.GetSelectedIndex() == 0 && Outline.GetRowCount() == 2);
	Outline.GetOnExpand().Clear();
	const auto Dpi = Header.GetWindowDpi()->GetValue();
	const auto Drag = [&](UINT Message, int X, WPARAM Flags)
	{
		NativeSendMessage(Header.GetHandle(), Message, Flags, MAKELPARAM(MulDiv(X, Dpi, 96), 5));
	};
	Drag(WM_LBUTTONDOWN, 75, MK_LBUTTON);
	Drag(WM_MOUSEMOVE, 90, MK_LBUTTON);
	Drag(WM_LBUTTONUP, 90, 0);
	CHECK(Header.GetSectionWidth(0) == 90);
	Book.PageIndex = 3;
	CHECK(Book.GetPage(3).GetVisible() && !Book.GetPage(0).GetVisible());
	CHECK(NativeSendMessage(Book.GetHandle(), TCM_GETROWCOUNT, 0, 0) == 2);
	const auto Document = CaptureForm(Form).GetDocument();
	auto Loaded = LoadForm(Lease.Ui(), WriteForm(Document, GetBuiltinFormComponents()->GetCatalog()));
	auto& Copy = *GetFormComponent<TFileListBox>(Loaded.GetRoot(), "Files").Get();
	CHECK(Copy.ShowGlyphs && Copy.FileType == Files.FileType && Copy.Mask == Files.Mask);
	CHECK(CaptureForm(Loaded).GetDocument() == Document);
}

class TCountingFileList final : public TFileListBox
{
public:
	using TFileListBox::TFileListBox;
	unsigned Updates = 0;

	void SetItems(std::span<const std::wstring_view> Labels, const TIndexSet& Selection) override
	{
		++Updates;
		TListBox::SetItems(Labels, Selection);
	}
};

struct TFileListRedraw
{
	int Stops = 0, Starts = 0, Resets = 0;
	bool Exposed = false;

	static LRESULT CALLBACK Message(HWND Window, UINT Msg, WPARAM W, LPARAM L, UINT_PTR, DWORD_PTR Data)
	{
		auto& Trace = *reinterpret_cast<TFileListRedraw*>(Data);
		if (Msg == WM_SETREDRAW)
			++(W ? Trace.Starts : Trace.Stops);
		if (Msg == LB_RESETCONTENT)
			++Trace.Resets;
		if (Msg == LB_RESETCONTENT || Msg == LB_ADDSTRING)
			Trace.Exposed |= Trace.Stops != Trace.Starts + 1;
		return DefSubclassProc(Window, Msg, W, L);
	}

	void Attach(TListBox& List)
	{
		CHECK(SetWindowSubclass(List.GetHandle(), Message, 1, reinterpret_cast<DWORD_PTR>(this)));
	}

	void Finish(TListBox& List)
	{
		CHECK(RemoveWindowSubclass(List.GetHandle(), Message, 1));
		CHECK(Resets == 1 && Starts == 1 && Stops == 1 && !Exposed);
	}
};

void CheckFileGlyph(TWinControl& Control, UINT Row, UINT Kind, int Indent = 0)
{
	const auto Window = Control.GetHandle();
	const auto Dpi = GetDpiForWindow(Window);
	const int Size = GetSystemMetricsForDpi(SM_CXSMICON, Dpi);
	const int Height = static_cast<int>(NativeSendMessage(Window, Kind == ODT_LISTBOX ? LB_GETITEMHEIGHT : CB_GETITEMHEIGHT, 0, 0));
	CHECK(Height >= Size + (Kind == ODT_LISTBOX ? MulDiv(1, static_cast<int>(Dpi), 96) : 0));
	TPaintedMemoryDc Image(240, Height);
	Image.Fill(RGB(255, 0, 255));
	DRAWITEMSTRUCT Draw{ Kind, Control.GetControlId(), Row, ODA_DRAWENTIRE, 0, Window, Image.Get(), { 0, 0, 240, Height } };
	CHECK(NativeSendMessage(GetParent(Window), WM_DRAWITEM, Draw.CtlID, reinterpret_cast<LPARAM>(&Draw)));
	const int Start = (1 + 2 * Indent) * MulDiv(2, static_cast<int>(Dpi), 96);
	bool Artwork = false;
	for (int Y = 0; Y < Height; ++Y)
		for (int X = Start; X < Start + Size; ++X)
			Artwork |= Image.Pixel(X, Y) != Image.Pixel(0, 0);
	CHECK(Artwork);
}

void ClassicFiles(const std::filesystem::path& Root)
{
	namespace fs = std::filesystem;
	const auto Original = fs::current_path();
	const auto Dir = Root / L"subdir";
	fs::create_directories(Dir / L"Folder.TXT");
	const auto File = [&](const wchar_t* Name, DWORD Attributes)
	{
		const auto Path = Dir / Name;
		std::ofstream(Path) << "1";
		CHECK(SetFileAttributesW(Path.c_str(), Attributes));
	};
	File(L"first.txt", FILE_ATTRIBUTE_NORMAL);
	File(L"other.bin", FILE_ATTRIBUTE_ARCHIVE);
	File(L"Secret.Txt", FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_ARCHIVE);
	File(L"System.txt", FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
	File(L"Fixed.bin", FILE_ATTRIBUTE_READONLY);
	File(L"[real]", FILE_ATTRIBUTE_NORMAL);
	TOwnedLease Lease;
	auto& Form = *Lease.Host();
	auto& Files = Form.Create<TCountingFileList>();
	Files.Parent = &Form;
	Files.Directory = Root;
	auto& Directories = Form.Create<TDirectoryListBox>();
	Directories.Parent = &Form;
	Directories.Directory = Root;
	auto& Filter = Form.Create<TFilterComboBox>();
	Filter.Parent = &Form;
	Filter.Filter = L"All|*.*|Text|*.txt|Both|*.TXT;*.bin;first.*";
	auto& Drive = Form.Create<TDriveComboBox>();
	Drive.Parent = &Form;
	auto& Edit = Form.Create<TTextEdit>();
	Edit.Parent = &Form;
	auto& Label = Form.Create<TLabel>();
	Label.Parent = &Form;
	Directories.FileList = TComponentRef<TFileListBox>(Files);
	Directories.DirLabel = TComponentRef<TLabel>(Label);
	Drive.DirList = TComponentRef<TDirectoryListBox>(Directories);
	Files.FileEdit = TComponentRef<TTextEdit>(Edit);
	Filter.FileList = TComponentRef<TFileListBox>(Files);
	Form.Realize();
	TFileListRedraw DirectoriesTrace, FilesTrace;
	DirectoriesTrace.Attach(Directories);
	FilesTrace.Attach(Files);
	Files.Updates = 0;
	Directories.SetDirectory(L"subdir");
	DirectoriesTrace.Finish(Directories);
	FilesTrace.Finish(Files);
	CheckFileGlyph(Directories, 0, ODT_LISTBOX);
	const auto Index = static_cast<UINT>(Directories.GetCurrentIndex().value());
	CheckFileGlyph(Directories, Index, ODT_LISTBOX, Index);
	CheckFileGlyph(Directories, Index + 1, ODT_LISTBOX, Index + 1);
	CheckFileGlyph(Drive, 0, ODT_COMBOBOX);
	CHECK(Files.Updates == 1 && Files.FileType == TFileType::Normal && Files.GetItemCount() == 4);
	Files.FileName = L"[real]";
	Files.ShowGlyphs = true;
	CheckFileGlyph(Files, 0, ODT_LISTBOX);
	Files.ShowGlyphs = false;
	CHECK(Files.Updates == 1);
	CHECK(Files.GetFileName() == Dir / L"[real]");
	Filter.SetFilterIndex(1);
	CHECK(Files.Updates == 2 && Edit.GetText() == L"*.txt");
	CHECK(Files.GetItemCount() == 1 && Files.GetItem(0) == L"first.txt");
	Files.FileName = L"first.txt";
	CHECK(Files.GetFileName() == Root / L"subdir" / L"first.txt" && Edit.GetText() == L"first.txt");
	CHECK(Label.GetCaption() == Directories.GetDirectory().wstring() && Drive.GetDrive() == Directories.GetDrive());
	Files.FileType = TFileType::Hidden;
	CHECK(Files.GetItemCount() == 1 && Files.GetItem(0) == L"Secret.Txt");
	Files.FileType = TFileType::Hidden | TFileType::System;
	CHECK(Files.GetItemCount() == 2 && Files.GetItem(1) == L"System.txt");
	Files.FileType = TFileType::Directory;
	CHECK(Files.GetItemCount() == 1 && Files.GetItem(0) == L"[Folder.TXT]");
	Files.ShowGlyphs = true;
	CheckFileGlyph(Files, 0, ODT_LISTBOX);
	Files.FileName = L"folder.txt";
	CHECK(Files.GetFileName() == Dir / L"Folder.TXT" && Edit.GetText() == L"Folder.TXT");
	const auto Types = TFileType::Normal | TFileType::Hidden | TFileType::Directory;
	Files.FileType = Types;
	Files.Updates = 0;
	NativeSendMessage(Filter.GetHandle(), CB_SETCURSEL, 2, 0);
	NativeSendMessage(Form.GetHandle(), WM_COMMAND, MAKEWPARAM(Filter.GetControlId(), CBN_SELCHANGE), reinterpret_cast<LPARAM>(Filter.GetHandle()));
	CHECK(Files.Updates == 1 && Files.GetItemCount() == 5 && Files.FileType == Types);
	CHECK(Files.Mask == L"*.TXT;*.bin;first.*" && Edit.GetText() == Files.Mask);
	Files.FileType = Types;
	Filter.SetFilterIndex(2);
	CHECK(Files.Updates == 1);
	Files.FileType = TFileType::Archive;
	CHECK(Files.GetItemCount() == 1 && Files.GetItem(0) == L"other.bin");
	Files.FileType = TFileType::ReadOnly;
	CHECK(Files.GetItemCount() == 1 && Files.GetItem(0) == L"Fixed.bin");
	Files.FileType = TFileType::VolumeID;
	CHECK(!Files.GetItemCount());
	Files.FileType = TFileType::None;
	CHECK(!Files.GetItemCount());
	CHECK(Throws<std::out_of_range>(
		[&]
		{
			Files.FileType = static_cast<TFileType>(128);
		}));
	CHECK(SetFileAttributesW((Dir / L"Fixed.bin").c_str(), FILE_ATTRIBUTE_NORMAL));
	const auto Bulk = Root / L"many";
	fs::create_directories(Bulk);
	for (int I = 0; I < 4097; ++I)
		std::ofstream(Bulk / (std::to_wstring(I) + L".row"));
	Files.Directory = Bulk;
	Files.Mask = L"*.row";
	Files.FileType = TFileType::Normal;
	CHECK(Files.GetItemCount() == 4097 && NativeSendMessage(Files.GetHandle(), LB_GETCOUNT, 0, 0) == 4097);
	CHECK(fs::current_path() == Original);
}
