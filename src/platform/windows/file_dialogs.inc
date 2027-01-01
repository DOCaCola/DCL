namespace Detail
{
	constexpr HRESULT FileDialogCancelled = HRESULT_FROM_WIN32(ERROR_CANCELLED);

	void DialogResult(HRESULT Result, const char* Operation)
	{
		if (FAILED(Result))
			throw std::system_error(Result, std::system_category(), Operation);
	}

	template<class T>
	struct TDialogCom
	{
		T* Value = nullptr;

		~TDialogCom()
		{
			if (Value)
				Value->Release();
		}

		T* operator->() const
		{
			return Value;
		}
	};

	std::vector<COMDLG_FILTERSPEC> FileDialogNativeFilters(const TFileDialogConfiguration& C)
	{
		std::vector<COMDLG_FILTERSPEC> Result;
		Result.reserve(C.Filters.GetCount());
		for (const auto& F : C.Filters.GetValues())
			Result.push_back({ F.Caption.c_str(), F.Pattern.c_str() });
		return Result;
	}

	void ConfigureNativeFileDialog(
		IFileDialog& Native, const TFileDialogConfiguration& C, TFileDialogMode Mode, std::span<const COMDLG_FILTERSPEC> NativeFilters)
	{
		if (Mode.Save && (Mode.AllowMultiSelect || Mode.PickFolders))
			throw std::invalid_argument("Save dialogs cannot select multiple paths or folders.");
		if (C.ClientGuid)
			Detail::DialogResult(Native.SetClientGuid(*C.ClientGuid), "IFileDialog::SetClientGuid");
		DWORD Options = 0;
		Detail::DialogResult(Native.GetOptions(&Options), "IFileDialog::GetOptions");
		Options &= ~(FOS_ALLOWMULTISELECT | FOS_PICKFOLDERS | FOS_ALLNONSTORAGEITEMS | FOS_PATHMUSTEXIST | FOS_FILEMUSTEXIST | FOS_OVERWRITEPROMPT |
			FOS_DONTADDTORECENT);
		Options |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR;
		if (C.PathMustExist)
			Options |= FOS_PATHMUSTEXIST;
		if (Mode.FileOption)
			Options |= Mode.Save ? FOS_OVERWRITEPROMPT : FOS_FILEMUSTEXIST;
		if (Mode.AllowMultiSelect)
			Options |= FOS_ALLOWMULTISELECT;
		if (Mode.PickFolders)
			Options |= FOS_PICKFOLDERS;
		if (!C.AddToRecent)
			Options |= FOS_DONTADDTORECENT;
		Detail::DialogResult(Native.SetOptions(Options), "IFileDialog::SetOptions");
		if (!Mode.PickFolders && !NativeFilters.empty())
		{
			DialogResult(Native.SetFileTypes(static_cast<UINT>(NativeFilters.size()), NativeFilters.data()), "IFileDialog::SetFileTypes");
			DialogResult(Native.SetFileTypeIndex(static_cast<UINT>(C.FilterIndex + 1)), "IFileDialog::SetFileTypeIndex");
		}
		if (!C.Title.empty())
			Detail::DialogResult(Native.SetTitle(C.Title.c_str()), "IFileDialog::SetTitle");
		if (!C.FileName.empty())
			Detail::DialogResult(Native.SetFileName(C.FileName.c_str()), "IFileDialog::SetFileName");
		if (!Mode.PickFolders)
			Detail::DialogResult(Native.SetDefaultExtension(C.DefaultExtension.c_str()), "IFileDialog::SetDefaultExtension");
		if (!C.InitialFolder.empty())
		{
			Detail::TDialogCom<IShellItem> Item;
			Detail::DialogResult(SHCreateItemFromParsingName(C.InitialFolder.c_str(), nullptr, IID_PPV_ARGS(&Item.Value)),
				"SHCreateItemFromParsingName initial folder");
			Detail::DialogResult(Native.SetFolder(Item.Value), "IFileDialog::SetFolder");
		}
	}

	struct TFileDialogState
	{
		bool AllowMultiSelect = false, PickFolders = false;
		std::vector<std::filesystem::path> Files;
		IFileDialog* Native = nullptr;
		std::shared_ptr<TNativeSession> Session;
		bool Executing = false, Showing = false, Cancelled = false, Hooked = false;
		HRESULT CloseError = S_OK;

		void Cancel() noexcept
		{
			if (Cancelled)
				return;
			Cancelled = true;
			if (Showing)
				CloseError = Native->Close(FileDialogCancelled);
		}

		static LRESULT CALLBACK Owner(HWND Window, UINT Message, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
		{
			auto& State = *reinterpret_cast<TFileDialogState*>(Data);
			if (State.Showing && DarkModeEnabled() && Message == WM_ACTIVATE && LOWORD(W) == WA_INACTIVE)
			{
				const auto Dialog = reinterpret_cast<HWND>(L);
				if (Dialog && GetWindow(Dialog, GW_OWNER) == Window && GetWindowThreadProcessId(Dialog, nullptr) == GetCurrentThreadId())
					ApplyWindowColorMode(Dialog);
			}
			if (Message == WM_NCDESTROY)
			{
				State.Hooked = false;
				if (!RemoveWindowSubclass(Window, Owner, Id))
					FatalNativeCleanup();
				State.Cancel();
			}
			return DefSubclassProc(Window, Message, W, L);
		}
	};

	TFileDialogMode TFileDialogAccess::Mode(const TFileDialog& Dialog)
	{
		return { Dialog.Save_, Dialog.FileOption_, Dialog.State_->AllowMultiSelect, Dialog.State_->PickFolders };
	}

	namespace
	{
		std::filesystem::path FileDialogPath(IShellItem& Item)
		{
			PWSTR Raw = nullptr;
			const auto Result = Item.GetDisplayName(SIGDN_FILESYSPATH, &Raw);
			const std::unique_ptr<wchar_t, decltype([](wchar_t* P){CoTaskMemFree(P);})> Text(Raw);
			DialogResult(Result, "IShellItem::GetDisplayName");
			return std::filesystem::path(Text.get());
		}
	}

	std::optional<std::filesystem::path> TFileDialogAccess::Complete(
		TComponentRef<TFileDialog> Self, TComponentRef<TForm> Owner, HWND Window, IFileDialog& Native, HRESULT Result, bool Multiple)
	{
		if (Result == FileDialogCancelled)
			return std::nullopt;
		DialogResult(Result, "IFileDialog::Show");
		const auto Current = [&]
		{
			return Self && !Self.Get()->State_->Cancelled && Owner && Owner.Get()->HandleAllocated() && Owner.Get()->GetHandle() == Window;
		};
		if (!Current())
			return std::nullopt;
		std::vector<std::filesystem::path> Files;
		if (Multiple)
		{
			TDialogCom<IFileOpenDialog> Open;
			DialogResult(Native.QueryInterface(IID_PPV_ARGS(&Open.Value)), "QueryInterface IFileOpenDialog");
			TDialogCom<IShellItemArray> Items;
			DialogResult(Open->GetResults(&Items.Value), "IFileOpenDialog::GetResults");
			DWORD Count = 0;
			DialogResult(Items->GetCount(&Count), "IShellItemArray::GetCount");
			if (!Count)
				throw std::system_error(E_UNEXPECTED, std::system_category(), "Empty IFileOpenDialog::GetResults");
			Files.reserve(Count);
			for (DWORD Index = 0; Index < Count; ++Index)
			{
				if (!Current())
					return std::nullopt;
				TDialogCom<IShellItem> Item;
				DialogResult(Items->GetItemAt(Index, &Item.Value), "IShellItemArray::GetItemAt");
				Files.push_back(FileDialogPath(*Item.Value));
			}
		}
		else
		{
			TDialogCom<IShellItem> Item;
			DialogResult(Native.GetResult(&Item.Value), "IFileDialog::GetResult");
			Files.push_back(FileDialogPath(*Item.Value));
		}
		if (!Current())
			return std::nullopt;
		auto First = Files.front();
		Self.Get()->State_->Files.swap(Files);
		return First;
	}

}

TFileDialog::TFileDialog(TConstructionKey Key, bool Save)
	: TComponent(Key)
	, Save_(Save)
	, FileOption_(true)
	, Configuration_(std::make_shared<const Detail::TFileDialogConfiguration>())
	, State_(std::make_shared<Detail::TFileDialogState>())
{
}

TFileDialog::~TFileDialog() noexcept = default;

void TFileDialog::PrepareDisposal() noexcept
{
	State_->Cancel();
}

TFileDialogFilterCollection TFileDialog::GetFilters() const
{
	GetContext().CheckThread();
	return Configuration_->Filters;
}

void TFileDialog::SetFilters(const TFileDialogFilterCollection& Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto P = *Configuration_;
	P.Filters = Value;
	P.FilterIndex = 0;
	ApplyConfiguration(std::move(P));
}

std::size_t TFileDialog::GetFilterIndex() const
{
	GetContext().CheckThread();
	return Configuration_->FilterIndex;
}

void TFileDialog::SetFilterIndex(std::size_t Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto P = *Configuration_;
	P.FilterIndex = Value;
	ApplyConfiguration(std::move(P));
}

std::wstring_view TFileDialog::GetTitle() const
{
	GetContext().CheckThread();
	return Configuration_->Title;
}

void TFileDialog::SetTitle(std::wstring_view Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto P = *Configuration_;
	P.Title = Value;
	ApplyConfiguration(std::move(P));
}

std::wstring_view TFileDialog::GetFileName() const
{
	GetContext().CheckThread();
	return Configuration_->FileName;
}

void TFileDialog::SetFileName(std::wstring_view Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto P = *Configuration_;
	P.FileName = Value;
	ApplyConfiguration(std::move(P));
}

std::wstring_view TFileDialog::GetDefaultExtension() const
{
	GetContext().CheckThread();
	return Configuration_->DefaultExtension;
}

void TFileDialog::SetDefaultExtension(std::wstring_view Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto P = *Configuration_;
	P.DefaultExtension = Value;
	ApplyConfiguration(std::move(P));
}

std::filesystem::path TFileDialog::GetInitialFolder() const
{
	GetContext().CheckThread();
	return Configuration_->InitialFolder;
}

void TFileDialog::SetInitialFolder(const std::filesystem::path& Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto P = *Configuration_;
	P.InitialFolder = Value;
	ApplyConfiguration(std::move(P));
}

bool TFileDialog::GetPathMustExist() const
{
	GetContext().CheckThread();
	return Configuration_->PathMustExist;
}

void TFileDialog::SetPathMustExist(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto P = *Configuration_;
	P.PathMustExist = Value;
	ApplyConfiguration(std::move(P));
}

bool TFileDialog::GetAddToRecent() const
{
	GetContext().CheckThread();
	return Configuration_->AddToRecent;
}

void TFileDialog::SetAddToRecent(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto P = *Configuration_;
	P.AddToRecent = Value;
	ApplyConfiguration(std::move(P));
}

std::optional<GUID> TFileDialog::GetClientGuid() const
{
	GetContext().CheckThread();
	return Configuration_->ClientGuid;
}

void TFileDialog::SetClientGuid(std::optional<GUID> Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	auto P = *Configuration_;
	P.ClientGuid = Value;
	ApplyConfiguration(std::move(P));
}

bool TFileDialog::GetFileOption() const
{
	GetContext().CheckThread();
	return FileOption_;
}

void TFileDialog::SetFileOption(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	FileOption_ = Value;
}

const std::vector<std::filesystem::path>& TFileDialog::GetFiles() const
{
	GetContext().CheckThread();
	return State_->Files;
}

std::optional<std::filesystem::path> TFileDialog::Execute(TForm& Owner)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	if (GetMode() != TCreationMode::Runtime || Owner.GetMode() != TCreationMode::Runtime)
		throw std::invalid_argument("File dialog execution requires Runtime participants.");
	CheckRelationship(Owner);
	if (!IsApplicationReady() || !Owner.IsApplicationReady() || Owner.GetMode() != TCreationMode::Runtime || !Owner.HandleAllocated())
		throw std::logic_error("File dialog requires a ready realized Runtime owner.");
	const auto State = State_;
	if (State->Executing)
		throw std::logic_error("File dialog is already executing.");
	const TComponentRef<TFileDialog> Self(*this);
	const TComponentRef<TForm> OwnerRef(Owner);
	const auto Window = Owner.GetHandle();
	const auto Id = reinterpret_cast<UINT_PTR>(State.get());
	auto Configuration = *Configuration_;
	Configuration.InitialFolder.make_preferred();
	const auto Mode = Detail::TFileDialogAccess::Mode(*this);
	const auto NativeFilters = Mode.PickFolders ? std::vector<COMDLG_FILTERSPEC>{} : Detail::FileDialogNativeFilters(Configuration);
	const auto Modal = Detail::TFormAccess::BeginNativeDialog(Owner);
	State->Executing = true;
	State->Cancelled = false;
	State->CloseError = S_OK;
	State->Session = Owner.Session_;

	struct TExecution
	{
		std::shared_ptr<Detail::TFileDialogState> State;
		HWND Window;
		UINT_PTR Id;
		std::shared_ptr<Detail::TModalFrame> Modal;

		~TExecution()
		{
			if (State->Hooked && !RemoveWindowSubclass(Window, Detail::TFileDialogState::Owner, Id))
				FatalNativeCleanup();
			State->Hooked = false;
			State->Showing = false;
			if (State->Native)
			{
				State->Native->Release();
				State->Native = nullptr;
			}
			--State->Session->FileDialogDepth;
			try
			{
				Detail::TFormAccess::EndNativeDialog(Modal);
			}
			catch (...)
			{
				FatalNativeCleanup();
			}
			State->Session.reset();
			State->Executing = false;
		}
	} Execution{ State, Window, Id, Modal };

	++State->Session->FileDialogDepth;
	Detail::DialogResult(
		CoCreateInstance(Mode.Save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&State->Native)),
		"CoCreateInstance file dialog");
	Detail::ConfigureNativeFileDialog(*State->Native, Configuration, Mode, NativeFilters);
	if (State->Cancelled || !Self || !OwnerRef)
		return std::nullopt;
	if (!SetWindowSubclass(Window, Detail::TFileDialogState::Owner, Id, reinterpret_cast<DWORD_PTR>(State.get())))
		NativeError("File dialog owner subclass");
	State->Hooked = true;
	State->Showing = true;
	const auto Result = [&]
	{
		Detail::TCallbackLoopBarrier Barrier;
		Detail::TNativeCommandDrain::TNativeLoop Drain(Detail::NativeCommandDrain);
		return State->Native->Show(Window);
	}();
	State->Showing = false;
	Detail::DialogResult(State->CloseError, "IFileDialog::Close");
	return Detail::TFileDialogAccess::Complete(Self, OwnerRef, Window, *State->Native, Result, Mode.AllowMultiSelect);
}

TFileOpenDialog::TFileOpenDialog(TConstructionKey Key)
	: TFileDialog(Key, false)
{
}

TFileOpenDialog::~TFileOpenDialog() noexcept = default;

bool TFileOpenDialog::GetFileMustExist() const
{
	return GetFileOption();
}

void TFileOpenDialog::SetFileMustExist(bool Value)
{
	SetFileOption(Value);
}

bool TFileOpenDialog::GetAllowMultiSelect() const
{
	GetContext().CheckThread();
	return State_->AllowMultiSelect;
}

void TFileOpenDialog::SetAllowMultiSelect(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	State_->AllowMultiSelect = Value;
}

bool TFileOpenDialog::GetPickFolders() const
{
	GetContext().CheckThread();
	return State_->PickFolders;
}

void TFileOpenDialog::SetPickFolders(bool Value)
{
	TDispatchScope Scope(GetContext());
	CheckMutable();
	State_->PickFolders = Value;
}

TFileSaveDialog::TFileSaveDialog(TConstructionKey Key)
	: TFileDialog(Key, true)
{
}

TFileSaveDialog::~TFileSaveDialog() noexcept = default;

bool TFileSaveDialog::GetOverwritePrompt() const
{
	return GetFileOption();
}

void TFileSaveDialog::SetOverwritePrompt(bool Value)
{
	SetFileOption(Value);
}

#include "file_dialog_metadata.inc"
