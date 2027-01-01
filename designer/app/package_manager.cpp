#include "package_manager.hpp"
#include "text_conversion.hpp"
#include "../../src/platform/windows/package_validation.hpp"
#include "../../src/platform/windows/callback_failure.hpp"
#include "../../src/platform/windows/owned_forms_access.hpp"
#include "../../src/platform/windows/command_glyphs.hpp"
#include <dcl/component_packages.hpp>
#include <commctrl.h>
#include <algorithm>
#include <cstdio>
#include <utility>
#include <system_error>

namespace DclDesigner
{
	using namespace Dcl;

	namespace
	{
		constexpr UINT PackageManagerOpened = WM_APP + 0x780;
		constexpr UINT_PTR PackageManagerObserver = 0xDCC7;
	}

	TPackageManager::TPackageManager(TConstructionKey Key, const std::filesystem::path& Path)
		: TForm(Key)
		, Path_(Path)
	{
		Name = "PackageManager";
		Caption = L"Component Packages — changes apply next launch";
		SetGeometry(TFormGeometry{ { 0, 0 }, { 980, 480 } });
		SetMinWidth(700);
		SetMinHeight(360);
		auto& Commands = Create<TActionList>();
		SetActionList(TComponentRef<TActionList>(Commands));
		Tools_ = &Create<TToolBar>();
		Tools_->SetTabStop(true);
		Tools_->Name = "PackageTools";
		Tools_->Parent = this;
		Tools_->SetShowCaptions(true);
		const std::array Captions{ L"Browse...", L"Enabled", L"Remove" };
		for (unsigned I = 0; I < Actions_.size(); ++I)
		{
			auto& A = Commands.Add();
			Actions_[I] = &A;
			A.Caption = Captions[I];
			A.ImageIndex = static_cast<int>(I);
			A.GetOnExecute().BindRuntime(*this,
				[this, I](TComponent&)
				{
					if (I == 0)
						Browse();
					else if (I == 1)
						Toggle();
					else
						Remove();
				});
			Tools_->AddItem(I == 1 ? TToolBarButtonStyle::Check : TToolBarButtonStyle::Push).SetAction(TComponentRef<TAction>(A));
		}
		Rows_ = &Create<TListView>();
		Rows_->Name = "PackageList";
		Rows_->Parent = this;
		Rows_->SetColumns(TListColumnCollection(std::array{ TListViewColumn{ L"Package ID", 180 }, TListViewColumn{ L"Enabled", 70 },
			TListViewColumn{ L"Version", 90 }, TListViewColumn{ L"DLL path", 310 }, TListViewColumn{ L"Manifest preflight", -1 } }));
		Rows_->GetOnSelectionChange().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Projecting_)
					UpdateActions();
			});
		Rows_->GetOnActivate().BindRuntime(*this,
			[this](TComponent&)
			{
				if (!Projecting_)
					Toggle();
			});
		Summary_ = &Create<TLabel>();
		Summary_->Name = "PackageSummary";
		Summary_->Parent = this;
		Summary_->Caption =
			L"Save changes the next launch only. The open document and loaded components keep their current profile.\nManifest preflight does not execute a DLL or certify its provider.";
		Save_ = &Create<TButton>();
		Save_->Name = "SavePackages";
		Save_->Parent = this;
		Save_->Caption = L"Save";
		Save_->GetOnClick().BindRuntime(*this,
			[this](TComponent&)
			{
				Save();
			});
		Cancel_ = &Create<TButton>();
		Cancel_->Name = "CancelPackages";
		Cancel_->Parent = this;
		Cancel_->Caption = L"Cancel";
		Cancel_->GetOnClick().BindRuntime(*this,
			[this](TComponent&)
			{
				FinishModal(TModalResult::Cancelled);
			});
		Browse_ = &Create<TFileOpenDialog>();
		Browse_->Title = L"Select a component package";
		Browse_->SetFilters(TFileDialogFilterCollection(std::array{ TFileDialogFilter{ L"Component packages", L"*.dll" } }));
		Browse_->FileMustExist = true;
		Browse_->PathMustExist = true;
		Browse_->AddToRecent = false;
		Message_ = &Create<TTaskDialog>();
		Message_->Caption = L"Component Packages";
		Message_->Title = L"Cannot change component packages";
		Message_->MainIcon = TTaskDialogIcon::Error;
		Message_->CommonButtons = TDCBF_OK_BUTTON;
		TComponentPackageConfiguration Configuration;
		try
		{
			if (std::filesystem::exists(Path_))
				Configuration = ReadComponentPackageConfiguration(Path_);
		}
		catch (const std::bad_alloc&)
		{
			throw;
		}
		catch (const std::exception&)
		{
			ReadError_ = std::current_exception();
		}
		Publish(std::move(Configuration), {}, Detail::TProjectionContext::Throwing);
	}

	void TPackageManager::Resize(TPixelSize ClientPixels)
	{
		const auto Client = PixelsToLogical(ClientPixels, *GetWindowDpi());
		Detail::FrameworkCallback(
			[&]
			{
				const int Width = static_cast<int>(Client.Width), Height = static_cast<int>(Client.Height);
				Tools_->SetGeometry(TChildGeometry{ { 0, 0 }, Width, 32 });
				Tools_->AutoSize();
				const int Top = PixelsToLogical(TPixelSize{ 0, Tools_->GetNativeBounds()->Height }, *GetWindowDpi()).Height + 8;
				Rows_->SetGeometry(TChildGeometry{ { 12, Top }, (std::max)(1, Width - 24), (std::max)(1, Height - Top - 112) });
				Summary_->SetGeometry(TChildGeometry{ { 12, Height - 104 }, (std::max)(1, Width - 24), 58 });
				Save_->SetGeometry(TChildGeometry{ { Width - 208, Height - 38 }, 90, 28 });
				Cancel_->SetGeometry(TChildGeometry{ { Width - 106, Height - 38 }, 90, 28 });
			});
	}

	std::optional<std::size_t> TPackageManager::Selected() const
	{
		const auto Key = Rows_->GetSelectedKey();
		for (std::size_t I = 0; I < Draft_.Packages.size(); ++I)
			if (Draft_.Packages[I].Id == Key)
				return I;
		return {};
	}

	void TPackageManager::UpdateActions()
	{
		UpdateActions(Detail::TProjectionContext::Reporting);
	}

	void TPackageManager::UpdateActions(Detail::TProjectionContext Context)
	{
		const auto Index = Selected();
		Actions_[1]->Enabled = Index.has_value();
		Actions_[2]->Enabled = Index.has_value();
		Actions_[1]->Checked = Index && Draft_.Packages[*Index].Enabled;
		Detail::TFormAccess::UpdateCommands(*this, Context);
	}

	void TPackageManager::Publish(TComponentPackageConfiguration Candidate, std::string Selection, Detail::TProjectionContext Context)
	{
		Candidate = Detail::NormalizePackageConfiguration(std::move(Candidate));
		std::vector<TListViewItem> Items;
		Items.reserve(Candidate.Packages.size());
		std::vector<std::exception_ptr> Errors;
		Errors.reserve(Candidate.Packages.size());
		for (const auto& P : Candidate.Packages)
		{
			std::wstring Version, Status;
			std::exception_ptr Error;
			try
			{
				const auto Manifest = InspectComponentPackage(P.Path);
				Version = Wide(Manifest.Version);
				Status = Manifest.Id != P.Id ? L"Configured ID differs from manifest"
					: P.Enabled              ? L"Resource checked; enabled next launch"
											 : L"Resource checked; disabled next launch";
			}
			catch (const std::bad_alloc&)
			{
				throw;
			}
			catch (const std::exception&)
			{
				Error = std::current_exception();
				Version = L"Unavailable";
				Status = ErrorText(Error);
			}
			Items.push_back(
				{ P.Id, Wide(P.Id), {}, std::nullopt, { P.Enabled ? L"Yes" : L"No", std::move(Version), P.Path.native(), std::move(Status) } });
			Errors.push_back(std::move(Error));
		}
		const TListItemCollection Prepared(Items);
		Projecting_ = true;

		struct TEnd
		{
			bool& Flag;

			~TEnd()
			{
				Flag = false;
			}
		} End{ Projecting_ };

		Rows_->SetItems(Prepared);
		Draft_ = std::move(Candidate);
		PreflightErrors_ = std::move(Errors);
		Rows_->SetSelectedKey(Selection);
		UpdateActions(Context);
	}

	void TPackageManager::Refuse(std::exception_ptr Error)
	{
		OperationError_ = std::move(Error);
		const auto Message = ErrorText(OperationError_);
		Summary_->Caption = Message;
		if (ShowCommand_ == SW_HIDE)
		{
			const auto Encoded = Utf8(Message);
			std::fprintf(stderr, "DCL Package Manager: %s\n", Encoded.c_str());
			return;
		}
		Message_->Text = Message;
		Message_->Execute(*this);
	}

	void TPackageManager::Browse()
	{
		const TComponentRef<TPackageManager> Self(*this);
		try
		{
			const auto Path = Browse_->Execute(*this);
			if (Path && Self)
				Add(*Path);
		}
		catch (const std::bad_alloc&)
		{
			throw;
		}
		catch (const std::exception&)
		{
			if (Self)
				Self.Get()->Refuse(std::current_exception());
		}
	}

	void TPackageManager::Add(const std::filesystem::path& Path)
	{
		try
		{
			const auto Manifest = InspectComponentPackage(Path);
			auto Candidate = Draft_;
			Candidate.Packages.push_back({ Manifest.Id, Manifest.Path, true });
			Publish(std::move(Candidate), Manifest.Id, Detail::TProjectionContext::Reporting);
		}
		catch (const std::bad_alloc&)
		{
			throw;
		}
		catch (const std::exception&)
		{
			Refuse(std::current_exception());
		}
	}

	void TPackageManager::Toggle()
	{
		if (const auto Index = Selected())
		{
			auto Candidate = Draft_;
			auto& P = Candidate.Packages[*Index];
			P.Enabled = !P.Enabled;
			const auto Id = P.Id;
			Publish(std::move(Candidate), Id, Detail::TProjectionContext::Reporting);
		}
	}

	void TPackageManager::Remove()
	{
		if (const auto Index = Selected())
		{
			auto Candidate = Draft_;
			Candidate.Packages.erase(Candidate.Packages.begin() + *Index);
			Publish(std::move(Candidate), {}, Detail::TProjectionContext::Reporting);
		}
	}

	void TPackageManager::Save()
	{
		try
		{
			std::vector<std::filesystem::path> Paths;
			std::vector<std::string> Ids;
			for (const auto& P : Draft_.Packages)
				if (P.Enabled)
				{
					Paths.push_back(P.Path);
					Ids.push_back(P.Id);
				}
			(void)PreflightComponentPackages(Paths, Ids);
			WriteComponentPackageConfiguration(Path_, Draft_);
			FinishModal(TModalResult::Accepted);
		}
		catch (const std::bad_alloc&)
		{
			throw;
		}
		catch (const std::exception&)
		{
			Refuse(std::current_exception());
		}
	}

	LRESULT CALLBACK TPackageManager::Message(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data) noexcept
	{
		auto& Manager = *reinterpret_cast<TPackageManager*>(Data);
		if (M == PackageManagerOpened)
		{
			try
			{
				TDispatchScope Dispatch(Manager.GetContext());
				if (Manager.ReadError_)
					Manager.Refuse(Manager.ReadError_);
				if (const auto Actor = std::exchange(Manager.Opened_, nullptr))
					Actor(Manager);
			}
			catch (...)
			{
				Manager.ActorError_ = std::current_exception();
				Manager.FinishModal(TModalResult::Aborted);
			}
			return 0;
		}
		if (M == WM_NCDESTROY)
			RemoveWindowSubclass(Window, Message, Id);
		return DefSubclassProc(Window, M, W, L);
	}

	TModalResult TPackageManager::Execute(TForm& Owner, int ShowCommand)
	{
		if (Executing_)
			throw std::logic_error("Package Manager is already executing.");
		ShowCommand_ = ShowCommand;
		SetWindowOwner(TComponentRef<TForm>(Owner));
		SetBorderStyle(TFormBorderStyle::Dialog);
		SetPlacement(TFormPlacement::CenterOwner);
		SetDefaultButton(TComponentRef<TButton>(*Save_));
		SetCancelButton(TComponentRef<TButton>(*Cancel_));
		using G = Detail::TCommandGlyph;
		if (!CommandImages_)
			CommandImages_ = &Detail::CreateCommandImages(*this, "PackageCommandImages", std::array{ G::Browse, G::Check, G::Delete });
		Tools_->SetImages(TComponentRef<TImageList>(*CommandImages_));
		UpdateActions(Detail::TProjectionContext::Throwing);
		Visible = false;
		Realize();
		if (!SetWindowSubclass(GetHandle(), Message, PackageManagerObserver, reinterpret_cast<DWORD_PTR>(this)))
			throw std::system_error(GetLastError(), std::system_category(), "Package Manager observer");
		if (!PostMessageW(GetHandle(), PackageManagerOpened, 0, 0))
			throw std::system_error(GetLastError(), std::system_category(), "Package Manager opened delivery");
		Executing_ = true;

		struct TEnd
		{
			bool& Flag;

			~TEnd()
			{
				Flag = false;
			}
		} End{ Executing_ };

		const auto Result = ShowModal(Owner, ShowCommand);
		if (ActorError_)
			std::rethrow_exception(ActorError_);
		return Result;
	}
}
