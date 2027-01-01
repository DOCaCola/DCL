#include "test_support.hpp"
#include "native_callback.hpp"
#include "private_desktop.hpp"
#include <dcl/windows_dialogs.hpp>
#include <dcl/forms.hpp>
#include <dcl/designer_fragments.hpp>
#include "../src/persistence/value_conversion.hpp"
#include "../src/platform/windows/file_dialog_configuration.hpp"
#include "../src/platform/windows/startup_test_access.hpp"
#include "FileDialogOracle.hpp"
#include "../src/platform/windows/common_dialog_native.hpp"
#include <nlohmann_json/json.hpp>
#include <array>
#include <limits>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <shlobj.h>
#include <wrl/client.h>
#include <wrl/implements.h>

namespace DclTests::FileDialogs
{
	namespace
	{
		using namespace Dcl;
		constexpr std::string_view OpenId = "00000000000000000000000000000002", SaveId = "00000000000000000000000000000003";

		TFormClassCatalog Catalog()
		{
			const std::array Types{ &TComponent::StaticClass(), &TForm::StaticClass(), &TFileOpenDialog::StaticClass(),
				&TFileSaveDialog::StaticClass() };
			return TFormClassCatalog(Types);
		}

		TFileDialogFilterCollection Filters()
		{
			return TFileDialogFilterCollection(
				std::array{ TFileDialogFilter{ L"Forms", L"*.dclForm;*.json" }, TFileDialogFilter{ L"All files", L"*.*" } });
		}

		std::vector<TFormProperty> Snapshot(const TFileDialog& C)
		{
			std::vector<TFormProperty> Result;
			for (const auto* P : GetBuiltinFormComponents()->Describe(C).GetEffectiveProperties())
				if (P->GetRole() == TPropertyRole::PersistentValue)
					Result.emplace_back(P->GetName(), Detail::ConvertPropertyValue(P->Get(C)));
			return Result;
		}

		const TFormValue& Property(const TFormNode& N, std::string_view Key)
		{
			for (const auto& P : N.Properties)
				if (P.Name == Key)
					return P.Value;
			throw std::logic_error("Missing file dialog property.");
		}

		const TFormNode& Node(const TFormDocument& D, std::string_view Id)
		{
			for (const auto& N : D.GetData().Nodes)
				if (N.Id == Id)
					return N;
			throw std::logic_error("Missing file dialog node.");
		}

		TPreparedPropertyValues Prepare(std::span<const TPropertyAssignment> Values)
		{
			return TFileOpenDialog::StaticClass().PreparePersistentValues(Values);
		}

		void RequireUnrealized(const TForm& Owner)
		{
			const bool Safe = !Owner.HandleAllocated();
			CHECK(Safe);
			if (!Safe)
				throw TScenarioFailure{};
		}

		void DefaultsAndRefusals()
		{
			static_assert(!std::derived_from<TFileDialog, TWinControl>);
			TClassRegistry Registry;
			RegisterWindowsClasses(Registry);
			CHECK(!TFileDialog::StaticClass().CanConstruct());
			CHECK(TFileOpenDialog::StaticClass().CanConstruct() && TFileSaveDialog::StaticClass().CanConstruct());
			CHECK(!Catalog().Find("TFileDialog"));
			for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
			{
				TUiContext Ui;
				TApplication App(Ui);
				TNativeCallbackScope Callbacks;
				Callbacks.Enter(App);
				auto Owner = MakeComponent<TForm>(TConstructionContext(Ui, Mode));
				Owner->Visible = false;
				CHECK(!Owner->HandleAllocated());
				CHECK(Throws<std::logic_error>(
					[&]
					{
						Registry.Create("TFileDialog", TConstructionContext(Ui, Mode));
					}));
				for (const auto Name : { "TFileOpenDialog", "TFileSaveDialog" })
				{
					auto Object = Registry.Create(Name, TConstructionContext(Ui, Mode));
					auto& C = dynamic_cast<TFileDialog&>(*Object);
					CHECK(C.GetMode() == Mode.GetCreationMode() && C.GetFilters().GetCount() == 0 && C.GetFilterIndex() == 0);
					CHECK(C.GetTitle().empty() && C.GetFileName().empty() && C.GetDefaultExtension().empty() && C.GetInitialFolder().empty());
					CHECK(C.GetPathMustExist() && C.GetAddToRecent() && !C.GetClientGuid());
					CHECK(!C.GetClassIdentity().GetTraits().Visual.Visual && !GetBuiltinFormComponents()->Describe(C).FindProperty("Parent"));
					if (auto* Open = dynamic_cast<TFileOpenDialog*>(&C))
						CHECK(Open->GetFileMustExist());
					else
						CHECK(dynamic_cast<TFileSaveDialog&>(C).GetOverwritePrompt());
					const auto Before = Snapshot(C);
					// Both refusal cases use an owner without an HWND; no real chooser is reachable.
					RequireUnrealized(*Owner);
					if (Mode.GetCreationMode() == TCreationMode::Design)
						CHECK(Throws<std::invalid_argument>(
							[&]
							{
								C.Execute(*Owner);
							}));
					else
						CHECK(Throws<std::logic_error>(
							[&]
							{
								C.Execute(*Owner);
							}));
					if (Mode.GetCreationMode() == TCreationMode::Design)
					{
						auto RuntimeOwner = MakeComponent<TForm>(TConstructionContext(Ui));
						RequireUnrealized(*RuntimeOwner);
						CHECK(Throws<std::invalid_argument>(
							[&]
							{
								C.Execute(*RuntimeOwner);
							}));
					}
					CHECK(Snapshot(C) == Before && !Owner->HandleAllocated());
					C.SetFilters(Filters());
					C.SetFilterIndex(1);
					CHECK(C.GetFilterIndex() == 1);
					C.SetFilters(Filters());
					CHECK(C.GetFilterIndex() == 0);
					C.SetFilterIndex(1);
					const auto Configured = Snapshot(C);
					CHECK(Throws<std::out_of_range>(
						[&]
						{
							C.SetFilterIndex(2);
						}));
					for (const auto Bad :
						{ L"", L";*.dclForm", L"*.dclForm;", L"*.dclForm;;*.json", L"C:\\*.dclForm", L"folder/*.dclForm", L"*.dclForm\n" })
					{
						CHECK(Throws<std::invalid_argument>(
							[&]
							{
								C.SetFilters(TFileDialogFilterCollection(std::array{ TFileDialogFilter{ L"Bad", Bad } }));
							}));
						CHECK(Snapshot(C) == Configured);
					}
					for (const auto Bad : { L".dclForm", L"dclForm.", L"tar..gz", L"tar gz", L"*.dclForm", L"dclForm:stream", L"dclForm\n" })
					{
						CHECK(Throws<std::invalid_argument>(
							[&]
							{
								C.SetDefaultExtension(Bad);
							}));
						CHECK(Snapshot(C) == Configured);
					}
					CHECK(Throws<std::invalid_argument>(
						[&]
						{
							C.SetInitialFolder(L"relative");
						}));
					CHECK(Throws<std::invalid_argument>(
						[&]
						{
							C.SetTitle(std::wstring_view(L"a\0b", 3));
						}));
					CHECK(Throws<std::invalid_argument>(
						[&]
						{
							C.SetFileName(std::wstring(1, 0xd800));
						}));
					CHECK(Throws<std::invalid_argument>(
						[&]
						{
							C.SetFilters(TFileDialogFilterCollection(std::array{ TFileDialogFilter{ L"", L"*" } }));
						}));
					CHECK(Snapshot(C) == Configured);
					C.SetFilters(TFileDialogFilterCollection(std::array{
						TFileDialogFilter{ L"Same", L"report??.txt;*.tar.gz" }, TFileDialogFilter{ L"Same", L"report draft*.dclForm" } }));
					CHECK(C.GetFilters().GetCount() == 2 && C.GetFilters().Get(1).Pattern == L"report draft*.dclForm");
					C.SetDefaultExtension(L"tar.gz");
					C.SetInitialFolder(L"\\\\server\\share\\forms");
					C.SetTitle(L"Choose");
					C.SetFileName(L"seed");
					C.SetPathMustExist(false);
					C.SetAddToRecent(false);
					CHECK(C.GetDefaultExtension() == L"tar.gz" && C.GetInitialFolder().is_absolute());
					CHECK(!C.GetPathMustExist() && !C.GetAddToRecent());
					const auto* Guid = GetBuiltinFormComponents()->Describe(C).FindProperty("ClientGuid");
					CHECK(Guid);
					Guid->Set(C, std::string("52d0fdab-7a85-4a38-b26f-cbe1bca7d210"));
					CHECK(std::get<std::string>(Guid->Get(C)) == "52d0fdab-7a85-4a38-b26f-cbe1bca7d210");
					for (const auto Bad : { "{52d0fdab-7a85-4a38-b26f-cbe1bca7d210}", "52D0FDAB-7a85-4a38-b26f-cbe1bca7d210", "bad" })
					{
						const auto Saved = Snapshot(C);
						try
						{
							Guid->Set(C, std::string(Bad));
							CHECK(false);
						}
						catch (const std::invalid_argument& E)
						{
							CHECK(std::string_view(E.what()).find("lowercase xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx") != std::string_view::npos);
						}
						CHECK(Snapshot(C) == Saved);
					}
					C.SetClientGuid(GUID{});
					CHECK(std::get<std::string>(Guid->Get(C)) == "00000000-0000-0000-0000-000000000000");
					C.SetClientGuid({});
					CHECK(!C.GetClientGuid());
					C.SetFilters({});
					CHECK(C.GetFilterIndex() == 0 &&
						Throws<std::out_of_range>(
							[&]
							{
								C.SetFilterIndex(1);
							}));
					CHECK(!App.GetLastException() && !App.GetLastDeferredFailure());
				}
				auto Runtime = MakeComponent<TFileOpenDialog>(TConstructionContext(Ui));
				auto DesignOwner = MakeComponent<TForm>(TConstructionContext(Ui, TConstructionMode::Design()));
				RequireUnrealized(*DesignOwner);
				CHECK(Throws<std::invalid_argument>(
					[&]
					{
						Runtime->Execute(*DesignOwner);
					}));
			}
		}

		void BoundsAndCodec()
		{
			const auto One = [&](std::string_view Key, TPropertyValue V)
			{
				return Prepare(std::array{ TPropertyAssignment{ Key, std::move(V) } });
			};
			std::vector<TFileDialogFilter> Rows(256, { L"Filter", L"*" });
			CHECK(std::get<TFileDialogFilterCollection>(One("Filters", TFileDialogFilterCollection(Rows)).Get("Filters")).GetCount() == 256);
			Rows.push_back({ L"Extra", L"*" });
			CHECK(std::get<TFileDialogFilterCollection>(One("Filters", TFileDialogFilterCollection(Rows)).Get("Filters")).GetCount() == 257);
			CHECK(std::get<std::wstring>(One("Title", std::wstring(32767, L'x')).Get("Title")).size() == 32767);
			CHECK(Throws<std::length_error>(
				[&]
				{
					One("Title", std::wstring(32768, L'x'));
				}));
			for (const auto Key : { "FileName", "DefaultExtension" })
			{
				CHECK(std::get<std::wstring>(One(Key, std::wstring(32767, L'x')).Get(Key)).size() == 32767);
				CHECK(Throws<std::length_error>(
					[&]
					{
						One(Key, std::wstring(32768, L'x'));
					}));
			}
			CHECK(
				std::get<std::wstring>(One("InitialFolder", std::wstring(L"C:\\") + std::wstring(32764, L'x')).Get("InitialFolder")).size() == 32767);
			CHECK(Throws<std::length_error>(
				[&]
				{
					One("InitialFolder", std::wstring(L"C:\\") + std::wstring(32765, L'x'));
				}));
			CHECK(std::get<TFileDialogFilterCollection>(
					  One("Filters", TFileDialogFilterCollection(std::array{ TFileDialogFilter{ std::wstring(32767, L'x'), L"*" } })).Get("Filters"))
					  .GetCount() == 1);
			CHECK(Throws<std::length_error>(
				[&]
				{
					One("Filters", TFileDialogFilterCollection(std::array{ TFileDialogFilter{ std::wstring(32768, L'x'), L"*" } }));
				}));
			CHECK(std::get<TFileDialogFilterCollection>(
					  One("Filters", TFileDialogFilterCollection(std::array{ TFileDialogFilter{ L"Pattern", std::wstring(32767, L'*') } }))
						  .Get("Filters"))
					  .GetCount() == 1);
			CHECK(Throws<std::length_error>(
				[&]
				{
					One("Filters", TFileDialogFilterCollection(std::array{ TFileDialogFilter{ L"Pattern", std::wstring(32768, L'*') } }));
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					One("FilterIndex", std::int64_t{ -1 });
				}));
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					One("FilterIndex", std::numeric_limits<std::int64_t>::max());
				}));
			const auto Coupled =
				Prepare(std::array{ TPropertyAssignment{ "Filters", Filters() }, TPropertyAssignment{ "FilterIndex", std::int64_t{ 1 } } });
			CHECK(std::get<std::int64_t>(Coupled.Get("FilterIndex")) == 1);
			const auto Patched = TFileOpenDialog::StaticClass().PreparePersistentPatch(Coupled.GetValues(),
				std::array{ TPropertyAssignment{ "Filters", TFileDialogFilterCollection(std::array{ TFileDialogFilter{ L"Only", L"*" } }) } });
			CHECK(std::get<std::int64_t>(Patched.Get("FilterIndex")) == 0);
			CHECK(Throws<std::out_of_range>(
				[&]
				{
					Prepare(std::array{ TPropertyAssignment{ "Filters", Filters() }, TPropertyAssignment{ "FilterIndex", std::int64_t{ 2 } } });
				}));
			Rows.assign(32, { std::wstring(32767, L'x'), L"*" });
			const TFileDialogFilterCollection Aggregate(Rows);
			CHECK(std::get<TFileDialogFilterCollection>(One("Filters", Aggregate).Get("Filters")).GetCount() == 32);
			CHECK(std::get<std::wstring>(
					  Prepare(std::array{ TPropertyAssignment{ "Filters", Aggregate }, TPropertyAssignment{ "Title", std::wstring(L"x") } })
						  .Get("Title")) == L"x");
			TUiContext Ui;
			auto Root = MakeComponent<TForm>(TConstructionContext(Ui));
			Root->Name = "BoundRoot";
			Root->Visible = false;
			auto& Open = Root->Create<TFileOpenDialog>();
			Open.Name = "OpenDialog";
			Rows.assign(257, { L"Filter", L"*" });
			Open.SetFilters(TFileDialogFilterCollection(Rows));
			CHECK(Open.GetFilters().GetCount() == 257);
			(void)CaptureForm(*Root);
			Open.SetFilters({});
			Open.SetTitle(std::wstring(32768, L'x'));
			CHECK(Open.GetTitle().size() == 32768 &&
				Throws<TFormCaptureError>(
					[&]
					{
						CaptureForm(*Root);
					}));
			Open.SetTitle(L"");
			Open.SetFilters(Aggregate);
			Open.SetTitle(L"x");
			const auto Large = CaptureForm(*Root);
			CHECK(ReadForm(WriteForm(Large.GetDocument(), Catalog()), Catalog()) == Large.GetDocument());
			const auto D = Dcl::ReadForm(DclForm_FileDialogOracle::GetSource(), DclForm_FileDialogOracle::MakeComponentSet()->GetCatalog());
			const auto Text = WriteForm(D, Catalog());
			CHECK(ReadForm(Text, Catalog()) == D);
			TFormLimits Lower;
			Lower.ContainerEntries = 1;
			CHECK(Throws<TFormError>(
				[&]
				{
					ReadForm(Text, Catalog(), Lower);
				}));
			Lower = {};
			Lower.StringBytes = 4;
			CHECK(Throws<TFormError>(
				[&]
				{
					ReadForm(Text, Catalog(), Lower);
				}));
			const auto BadField = [&](const char* Field, nlohmann::json Value)
			{
				auto J = nlohmann::json::parse(DclForm_FileDialogOracle::GetSource().Bytes);
				J["root"]["components"][0]["properties"]["Filters"][0][Field] = std::move(Value);
				CHECK(Throws<TFormError>(
					[&]
					{
						ReadForm(J.dump(), Catalog());
					}));
			};
			BadField("extra", "value");
			BadField("caption", false);
			BadField("pattern", "*.dclForm;");
			BadField("caption", std::string("bad\0text", 8));
			BadField("pattern", std::string(32768, '*'));
			auto J = nlohmann::json::parse(DclForm_FileDialogOracle::GetSource().Bytes);
			J["root"]["components"][0]["properties"]["Filters"][0].erase("pattern");
			try
			{
				ReadForm(J.dump(), Catalog());
				CHECK(false);
			}
			catch (const TFormError& E)
			{
				CHECK(E.GetDiagnostic().Path.find("pattern") != std::string::npos);
			}
			J = nlohmann::json::parse(DclForm_FileDialogOracle::GetSource().Bytes);
			std::string Duplicate = J.dump();
			const std::string Field = R"("caption":"Forms")";
			const auto At = Duplicate.find(Field);
			CHECK(At != std::string::npos);
			Duplicate.replace(At, Field.size(), R"("caption":"Forms","caption":"Again")");
			CHECK(Throws<TFormError>(
				[&]
				{
					ReadForm(Duplicate, Catalog());
				}));
			J["root"]["components"][0]["properties"]["ClientGuid"] = "52D0FDAB-7a85-4a38-b26f-cbe1bca7d210";
			CHECK(Throws<TFormError>(
				[&]
				{
					ReadForm(J.dump(), Catalog());
				}));
			auto Abstract = D;
			Abstract.GetData().Nodes[1].Class = "TFileDialog";
			CHECK(Throws<TFormError>(
				[&]
				{
					NormalizeForm(Abstract, Catalog());
				}));
			auto Parent = D;
			Parent.GetData().Nodes[1].HasParent = true;
			Parent.GetData().Nodes[1].Parent = TDocumentReference(D.GetData().Root);
			CHECK(Throws<TFormError>(
				[&]
				{
					NormalizeForm(Parent, Catalog());
				}));
			CHECK(!TFileOpenDialog::StaticClass().FindProperty("OverwritePrompt") && !TFileSaveDialog::StaticClass().FindProperty("FileMustExist"));
		}

		class TOracle final : public TForm
		{
		public:
			explicit TOracle(TConstructionKey Key)
				: TForm(Key)
			{
			}

			DclForm_FileDialogOracle::Fields FormFields;
		};

		void ThreeRootsAndClosure()
		{
			const auto D = Dcl::ReadForm(DclForm_FileDialogOracle::GetSource(), DclForm_FileDialogOracle::MakeComponentSet()->GetCatalog());
			const auto Adapter = DclForm_FileDialogOracle::MakeAdapter<TOracle>();
			for (unsigned Kind = 0; Kind < 3; ++Kind)
			{
				TUiContext Ui;
				TApplication App(Ui);
				TNativeCallbackScope Callbacks;
				Callbacks.Enter(App);
				TFormLoadOptions Options;
				Options.Components = Dcl::GetBuiltinFormComponents();
				Options.Mode = Kind == 2 ? TConstructionMode::Design() : TConstructionMode::Runtime();
				if (Kind == 1)
					Options.RuntimeAdapter = &Adapter;
				auto Loaded = LoadForm(Ui, D, Options);
				auto& Root = Loaded.GetRoot();
				auto& Open = *Loaded.GetReference<TFileOpenDialog>(OpenId).Get();
				auto& Save = *Loaded.GetReference<TFileSaveDialog>(SaveId).Get();
				CHECK(!Root.HandleAllocated() && Open.GetOwner() == &Root && Save.GetOwner() == &Root);
				CHECK(Open.GetFilters() == Filters() && Save.GetFilters() == Filters());
				CHECK(Open.GetFilterIndex() == 0 && Save.GetFilterIndex() == 1);
				CHECK(Open.GetTitle() == L"Open form" && Save.GetTitle() == L"Save form");
				CHECK(Open.GetFileName() == L"sample.dclForm" && Save.GetDefaultExtension() == L"dclForm");
				CHECK(Open.GetInitialFolder().native() == L"C:/DCL/Forms" && Open.GetPathMustExist() && !Save.GetPathMustExist());
				CHECK(Open.GetFileMustExist() && !Save.GetOverwritePrompt() && !Open.GetAddToRecent() && Save.GetAddToRecent());
				CHECK(Open.GetClientGuid() && Save.GetClientGuid() && Save.GetClientGuid()->Data1 == 0);
				if (Kind == 1)
				{
					const auto& Fields = dynamic_cast<TOracle&>(Root).FormFields;
					CHECK(Fields.Field_OpenDialog.Get() == &Open && Fields.Field_SaveDialog.Get() == &Save);
				}
				if (Kind != 2)
				{
					auto Captured = CaptureForm(Loaded);
					CHECK(Captured.GetDocument() == D);
					Open.SetFileName(L"explicit.dclForm");
					Open.AllowMultiSelect = true;
					Open.PickFolders = true;
					Open.SetFilterIndex(1);
					auto Latest = CaptureForm(Captured);
					CHECK(std::get<bool>(Property(Node(Latest.GetDocument(), OpenId), "AllowMultiSelect")) &&
						std::get<bool>(Property(Node(Latest.GetDocument(), OpenId), "PickFolders")));
					CHECK(std::get<std::string>(Property(Node(Latest.GetDocument(), OpenId), "FileName")) == "explicit.dclForm");
					CHECK(std::get<std::int64_t>(Property(Node(Latest.GetDocument(), OpenId), "FilterIndex")) == 1);
				}
				CHECK(!Root.HandleAllocated() && !App.GetLastException() && !App.GetLastDeferredFailure());
				std::printf("7P_THREE_ROOTS kind=%u both_dialogs=1 configuration_exact=1 no_hwnd=1 no_execute=1\n", Kind);
			}
			TEditingSession Session(D, Catalog());
			auto Edit = Session.BeginEdit("Owned child");
			Edit.Insert("TComponent", OpenId, {}, "OwnedToken");
			CHECK(Session.Commit(std::move(Edit)));
			const std::array Selection{ OpenId, SaveId };
			Session.Select(Selection);
			const auto Fragment = CopyComponents(Session);
			CHECK(Fragment.Nodes.size() == 3 && Fragment.OwnershipRoots.size() == 2);
			const auto RoundTrip = ReadFragment(WriteFragment(Fragment, Catalog()), Catalog());
			CHECK(RoundTrip == Fragment);
			const auto Before = Session.GetSnapshot();
			const auto Count = Session.GetUndoCount();
			CHECK(PasteComponents(Session, RoundTrip, D.GetData().Root));
			CHECK(Session.GetUndoCount() == Count + 1);
			unsigned Opens = 0, Saves = 0;
			for (const auto& N : Session.GetSnapshot().GetDocument().GetData().Nodes)
			{
				if (N.Class == "TFileOpenDialog")
				{
					++Opens;
					CHECK(std::get<std::string>(Property(N, "ClientGuid")) == "52d0fdab-7a85-4a38-b26f-cbe1bca7d210");
				}
				if (N.Class == "TFileSaveDialog")
				{
					++Saves;
					CHECK(std::get<std::string>(Property(N, "ClientGuid")) == "00000000-0000-0000-0000-000000000000");
				}
			}
			CHECK(Opens == 2 && Saves == 2);
			const auto After = Session.GetSnapshot();
			CHECK(Session.Undo() && Session.GetSnapshot().GetDocument() == Before.GetDocument());
			CHECK(Session.Redo() && Session.GetSnapshot().GetDocument() == After.GetDocument());
		}
	}

	template<class T>
	void PreparedWrites()
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		auto C = MakeComponent<T>(TConstructionContext(Ui));
		C->SetFilters(Filters());
		C->SetFilterIndex(1);
		const auto& Type = T::StaticClass();
		const auto Before = Snapshot(*C);
		const auto Rows = TFileDialogFilterCollection(std::array{ TFileDialogFilter{ L"Prepared", L"*.dclForm" } });
		auto Write = Type.PrepareEdit(
			*C, std::array{ TPropertyAssignment{ "Filters", Rows }, TPropertyAssignment{ "Title", std::wstring(L"Prepared configuration") } });
		CHECK(Snapshot(*C) == Before && Write.HasChanges() && Write.IsCurrent());
		Write.Apply();
		CHECK(Write.WasPublished() && C->GetFilters() == Rows && C->GetFilterIndex() == 0 && C->GetTitle() == L"Prepared configuration");
		auto Stale = Type.PrepareEdit(*C, std::array{ TPropertyAssignment{ "Title", std::wstring(L"stale") } });
		C->SetFileName(L"newer.dclForm");
		CHECK(!Stale.IsCurrent() &&
			Throws<std::logic_error>(
				[&]
				{
					Stale.Apply();
				}) &&
			!Stale.WasPublished() && C->GetTitle() == L"Prepared configuration" && C->GetFileName() == L"newer.dclForm");
		const auto Option = std::same_as<T, TFileOpenDialog> ? "FileMustExist" : "OverwritePrompt";
		auto OptionWrite = Type.PrepareEdit(*C, std::array{ TPropertyAssignment{ Option, false } });
		C->SetTitle(L"unrelated");
		CHECK(OptionWrite.IsCurrent());
		OptionWrite.Apply();
		CHECK(OptionWrite.WasPublished() && !std::get<bool>(Type.FindProperty(Option)->Get(*C)) && C->GetTitle() == L"unrelated");
		auto ConfigurationWrite = Type.PrepareEdit(*C, std::array{ TPropertyAssignment{ "Title", std::wstring(L"final") } });
		Type.FindProperty(Option)->Set(*C, true);
		CHECK(ConfigurationWrite.IsCurrent());
		ConfigurationWrite.Apply();
		CHECK(C->GetTitle() == L"final" && std::get<bool>(Type.FindProperty(Option)->Get(*C)) && !App.GetLastException() &&
			!App.GetLastDeferredFailure());

		const auto Baseline = Snapshot(*C);
		const std::array Patch{ TPropertyAssignment{ "Title", std::wstring(64, L'p') }, TPropertyAssignment{ "FileName", std::wstring(64, L'f') } };
		{
			auto Candidate = Type.PrepareEdit(*C, Patch);
			Candidate.Apply();

			CHECK(C->GetTitle() == std::wstring(64, L'p') && C->GetFileName() == std::wstring(64, L'f'));
		}
	}

	// Only the common item dialog configuration and result interfaces are exercised. No chooser is created.
	class TFileSelection final
		: public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IFileOpenDialog, IShellItemArray>
	{
	public:
		DWORD Options = FOS_ALLOWMULTISELECT | FOS_PICKFOLDERS;
		UINT Filter = 0, FilterCount = 0;
		unsigned ExtensionCalls = 0, SingleReads = 0, MultiReads = 0;
		std::vector<std::filesystem::path> Paths;
		Microsoft::WRL::ComPtr<IShellItem> Last;

		HRESULT STDMETHODCALLTYPE SetOptions(DWORD Value) override
		{
			Options = Value;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE GetOptions(DWORD* Value) override
		{
			*Value = Options;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE SetFileTypes(UINT Count, const COMDLG_FILTERSPEC*) override
		{
			FilterCount = Count;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE SetFileTypeIndex(UINT Value) override
		{
			Filter = Value;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE GetFileTypeIndex(UINT* Value) override
		{
			*Value = Filter;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE SetDefaultExtension(LPCWSTR) override
		{
			++ExtensionCalls;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE SetTitle(LPCWSTR) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE SetFileName(LPCWSTR) override
		{
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE GetResult(IShellItem** Item) override
		{
			++SingleReads;
			return GetItemAt(0, Item);
		}

		HRESULT STDMETHODCALLTYPE GetResults(IShellItemArray** Items) override
		{
			++MultiReads;
			return QueryInterface(IID_PPV_ARGS(Items));
		}

		HRESULT STDMETHODCALLTYPE GetCount(DWORD* Count) override
		{
			*Count = static_cast<DWORD>(Paths.size());
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE GetItemAt(DWORD Index, IShellItem** Item) override
		{
			if (Index >= Paths.size() || Paths[Index].empty())
				return E_ACCESSDENIED;
			const auto Result = SHCreateItemFromParsingName(Paths[Index].c_str(), nullptr, IID_PPV_ARGS(&Last));
			if (FAILED(Result))
				return Result;
			return Last.CopyTo(Item);
		}

		HRESULT STDMETHODCALLTYPE Show(HWND) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE Advise(IFileDialogEvents*, DWORD*) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE Unadvise(DWORD) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE SetDefaultFolder(IShellItem*) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE SetFolder(IShellItem*) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetFolder(IShellItem**) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetCurrentSelection(IShellItem**) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetFileName(LPWSTR*) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE SetOkButtonLabel(LPCWSTR) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE SetFileNameLabel(LPCWSTR) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE AddPlace(IShellItem*, FDAP) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE Close(HRESULT) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE SetClientGuid(REFGUID) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE ClearClientData() override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE SetFilter(IShellItemFilter*) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetSelectedItems(IShellItemArray**) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE BindToHandler(IBindCtx*, REFGUID, REFIID, void**) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetPropertyStore(GETPROPERTYSTOREFLAGS, REFIID, void**) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetPropertyDescriptionList(REFPROPERTYKEY, REFIID, void**) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE GetAttributes(SIATTRIBFLAGS, SFGAOF, SFGAOF*) override
		{
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE EnumItems(IEnumShellItems**) override
		{
			return E_NOTIMPL;
		}
	};

	void ModernSelections()
	{
		TUiContext Ui;
		TApplication App(Ui);
		auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
		Owner->Visible = false;
		Owner->Realize();
		auto& Open = Owner->Create<TFileOpenDialog>();
		auto& Save = Owner->Create<TFileSaveDialog>();
		using Access = Detail::TFileDialogAccess;
		Detail::TFileDialogConfiguration C;
		C.Filters = Filters();
		C.FilterIndex = 1;
		C.DefaultExtension = L"dclForm";
		const auto FiltersNative = Detail::FileDialogNativeFilters(C);
		const auto Configure = [&](Detail::TFileDialogMode Mode)
		{
			auto Native = Microsoft::WRL::Make<TFileSelection>();
			Detail::ConfigureNativeFileDialog(*Native.Get(), C, Mode, FiltersNative);
			return Native;
		};
		const auto Read = [&](TFileDialog& Dialog, TFileSelection& Native, HRESULT Result = S_OK)
		{
			return Access::Complete(TComponentRef<TFileDialog>(Dialog), TComponentRef<TForm>(*Owner), Owner->GetHandle(), Native, Result,
				(Native.Options & FOS_ALLOWMULTISELECT) != 0);
		};
		std::filesystem::path Folder(DCL_FIXTURES);
		Folder.make_preferred();
		const auto Parent = Folder.parent_path();
		const std::filesystem::path First = Folder / L"tree-layout.dclForm", Second = Folder / L"file-dialog-layout.dclForm";
		CHECK(!Open.AllowMultiSelect && !Open.PickFolders && Open.GetFiles().empty());
		const auto& Type = TFileOpenDialog::StaticClass();
		auto Multiple = Type.PrepareEdit(Open, std::array{ TPropertyAssignment{ "AllowMultiSelect", true } });
		auto Pick = Type.PrepareEdit(Open, std::array{ TPropertyAssignment{ "PickFolders", true } });
		CHECK(Multiple.IsCurrent() && Pick.IsCurrent() && !Open.AllowMultiSelect && !Open.PickFolders);
		Multiple.Apply();
		Pick.Apply();
		CHECK(Multiple.WasPublished() && Pick.WasPublished() && Open.AllowMultiSelect && Open.PickFolders);
		Open.AllowMultiSelect = false;
		Open.PickFolders = false;
		Open.FileName = L"initial.txt";
		auto Single = Configure(Access::Mode(Open));
		CHECK(!(Single->Options & (FOS_ALLOWMULTISELECT | FOS_PICKFOLDERS)) && Single->Filter == 2 && Single->FilterCount == 2);
		Single->Paths = { First };
		CHECK(Read(Open, *Single.Get()) == First && Single->SingleReads == 1 && !Single->MultiReads && Open.Files == Single->Paths);
		Open.AllowMultiSelect = true;
		auto Multi = Configure(Access::Mode(Open));
		CHECK((Multi->Options & (FOS_ALLOWMULTISELECT | FOS_PICKFOLDERS)) == FOS_ALLOWMULTISELECT);
		Multi->Paths = { First, Second };
		const auto Before = Snapshot(Open);
		CHECK(Read(Open, *Multi.Get()) == First && !Multi->SingleReads && Multi->MultiReads == 1);
		CHECK(Open.GetFiles() == Multi->Paths && Open.FileName == L"initial.txt" && Snapshot(Open) == Before);
		const auto Previous = Open.GetFiles();
		CHECK(!Read(Open, *Multi.Get(), HRESULT_FROM_WIN32(ERROR_CANCELLED)) && Multi->MultiReads == 1 && Open.GetFiles() == Previous);
		Multi->Paths = { Second, {} };
		try
		{
			Read(Open, *Multi.Get());
			CHECK(false);
		}
		catch (const std::system_error& Error)
		{
			CHECK(Error.code().value() == E_ACCESSDENIED);
		}
		CHECK(Open.GetFiles() == Previous && Multi->Last.Reset() == 0);
		CHECK(Multi.Reset() == 0);
		CHECK(!Access::Complete(TComponentRef<TFileDialog>(Open), TComponentRef<TForm>(*Owner), nullptr, *Single.Get(), S_OK, false));
		CHECK(Single->SingleReads == 1 && Open.GetFiles() == Previous);

		Open.PickFolders = true;
		auto Folders = Configure(Access::Mode(Open));
		CHECK((Folders->Options & (FOS_ALLOWMULTISELECT | FOS_PICKFOLDERS)) == (FOS_ALLOWMULTISELECT | FOS_PICKFOLDERS));
		CHECK(!Folders->Filter && !Folders->FilterCount && !Folders->ExtensionCalls);
		Folders->Paths = { Folder, Parent };
		CHECK(Read(Open, *Folders.Get()) == Folder && Open.GetFiles() == Folders->Paths);
		Open.AllowMultiSelect = false;
		auto OneFolder = Configure(Access::Mode(Open));
		OneFolder->Paths = { Parent };
		CHECK(Read(Open, *OneFolder.Get()) == Parent && Open.GetFiles() == OneFolder->Paths && OneFolder->SingleReads == 1);
		auto Saving = Configure(Access::Mode(Save));
		CHECK((Saving->Options & (FOS_OVERWRITEPROMPT | FOS_ALLOWMULTISELECT | FOS_PICKFOLDERS)) == FOS_OVERWRITEPROMPT);
		Saving->Paths = { Second };
		CHECK(Read(Save, *Saving.Get()) == Second && Saving->SingleReads == 1 && Save.GetFiles() == Saving->Paths);
		CHECK(!TFileSaveDialog::StaticClass().FindProperty("AllowMultiSelect") && !TFileSaveDialog::StaticClass().FindProperty("PickFolders"));
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Configure({ true, true, true, false });
			}));
		CHECK(Throws<std::invalid_argument>(
			[&]
			{
				Configure({ true, true, false, true });
			}));
	}

	template<class T>
	class TFileListSimulation final : public T
	{
	public:
		using T::T;

	private:
		bool RunDialog(Detail::TDialogAccess& State) override
		{
			OPENFILENAMEW Options{ sizeof(Options) };
			Options.Flags = Detail::TDialogAccess::FileFlags(*this);
			Options.lCustData = reinterpret_cast<LPARAM>(&State);
			Options.lpfnHook = Detail::TDialogAccess::FileHook;
			CHECK(Options.Flags & OFN_ENABLEINCLUDENOTIFY);
			const auto Host = CreateWindowW(L"STATIC", nullptr, WS_CHILD, 0, 0, 0, 0, State.Owner.Get()->GetHandle(), nullptr, nullptr, nullptr);
			const auto Hook = CreateWindowW(L"STATIC", nullptr, WS_CHILD, 0, 0, 0, 0, Host, nullptr, nullptr, nullptr);
			CHECK(Host && Hook);
			Options.lpfnHook(Hook, WM_INITDIALOG, 0, reinterpret_cast<LPARAM>(&Options));
			OFNOTIFYW Init{ { Host, 0, CDN_INITDONE }, &Options };
			Options.lpfnHook(Hook, WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&Init));
			const auto Include = [&](const std::filesystem::path& Path)
			{
				struct TItem
				{
					PIDLIST_ABSOLUTE Id{};

					~TItem()
					{
						ILFree(Id);
					}
				} Item;
				if (FAILED(SHParseDisplayName(Path.c_str(), nullptr, &Item.Id, 0, nullptr)))
					throw std::runtime_error("File dialog test item unavailable.");
				Microsoft::WRL::ComPtr<IShellFolder> Folder;
				PCUITEMID_CHILD Id{};
				if (FAILED(SHBindToParent(Item.Id, IID_PPV_ARGS(&Folder), &Id)))
					throw std::runtime_error("File dialog test folder unavailable.");
				OFNOTIFYEXW Notify{ { Host, 0, CDN_INCLUDEITEM }, &Options, Folder.Get(), const_cast<PITEMID_CHILD>(Id) };
				return Options.lpfnHook(Hook, WM_NOTIFY, 0, reinterpret_cast<LPARAM>(&Notify)) != 0;
			};
			std::wstring Module(32768, L'\0');
			Module.resize(GetModuleFileNameW(nullptr, Module.data(), static_cast<DWORD>(Module.size())));
			CHECK(!Include(Module));
			CHECK(Include(std::filesystem::path(Module).parent_path()));
			CHECK(DestroyWindow(Host));
			return false; // Cancel without CDN_FILEOK.
		}
	};

	void FileItemInclusion()
	{
		TUiContext Ui;
		TApplication App(Ui);
		auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
		Owner->Visible = false;
		Owner->Realize();
		const auto Check = [&](TOpenDialog& Dialog)
		{
			Dialog.Filter = L"Programs|*.exe|All|*.*";
			Dialog.FilterIndex = 2;
			Dialog.FileName = L"unsaved.txt";
			const auto Flags = Detail::TDialogAccess::FileFlags(Dialog);
			CHECK(!(Flags & OFN_ENABLEINCLUDENOTIFY));
			unsigned Calls = 0, Closed = 0;
			Dialog.GetOnIncludeItem().BindRuntime(*Owner,
				[&](TComponent& Sender, IShellItem& Item, bool& Include)
				{
					CHECK(&Sender == &Dialog && Include && Dialog.GetHandle());
					SFGAOF Attributes{};
					CHECK(SUCCEEDED(Item.GetAttributes(SFGAO_FOLDER, &Attributes)));
					Include = (Attributes & SFGAO_FOLDER) != 0;
					++Calls;
				});
			Dialog.GetOnClose().BindRuntime(*Owner,
				[&](TComponent&)
				{
					++Closed;
				});
			CHECK(Detail::TDialogAccess::FileFlags(Dialog) == (Flags | OFN_ENABLEINCLUDENOTIFY));
			CHECK(!Dialog.Execute(*Owner));
			CHECK(Calls == 2 && Closed == 1 && !Dialog.GetHandle() && !Dialog.GetFiles().GetCount());
			CHECK(Dialog.GetFileName() == L"unsaved.txt" && Dialog.GetFilterIndex() == 2 && Dialog.GetFilter() == L"Programs|*.exe|All|*.*");
			Dialog.GetOnIncludeItem().Clear();
			Dialog.GetOnClose().Clear();
			CHECK(Detail::TDialogAccess::FileFlags(Dialog) == Flags);
		};
		Check(Owner->Create<TFileListSimulation<TOpenDialog>>());
		Check(Owner->Create<TFileListSimulation<TSaveDialog>>());
	}

	void CommonDialogs()
	{
		TUiContext Ui;
		TApplication App(Ui);
		TNativeCallbackScope Callbacks;
		Callbacks.Enter(App);
		auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
		Owner->Visible = false;
		auto& Open = Owner->Create<TOpenDialog>();
		Open.Options = OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT;
		const auto Flags = Detail::TDialogAccess::FileFlags(Open);
		CHECK((Flags & (OFN_EXPLORER | OFN_ENABLEHOOK | OFN_ALLOWMULTISELECT)) == (OFN_EXPLORER | OFN_ENABLEHOOK | OFN_ALLOWMULTISELECT));
		constexpr wchar_t Files[] = LR"(C:\Docs)"
									L"\0one.txt\0two.txt\0";
		const auto Names = Detail::TDialogAccess::FileNames(Files, true);
		CHECK(Names.GetCount() == 2 && Names.GetItem(1) == LR"(C:\Docs\two.txt)");
		auto& Replace = Owner->Create<TReplaceDialog>();
		Owner->Realize();
		const auto W = Owner->GetHandle();
		CHECK(!IsWindowVisible(W));
		bool Replaced = false;
		Replace.GetOnReplace().BindRuntime(*Owner,
			[&](TComponent&)
			{
				Replaced = true;
			});
		auto Find = std::make_shared<Detail::TFindWindow>(Replace, *Owner);
		Find->Attach();
		wchar_t Search[] = L"first", Replacement[] = L"second";
		Find->Native.Flags = FR_REPLACEALL | FR_MATCHCASE;
		Find->Native.lpstrFindWhat = Search;
		Find->Native.lpstrReplaceWith = Replacement;
		SendMessageW(W, RegisterWindowMessageW(FINDMSGSTRINGW), 0, reinterpret_cast<LPARAM>(&Find->Native));
		CHECK(Replaced && Replace.FindText == Search && Replace.ReplaceText == Replacement && (Replace.Options & FR_MATCHCASE));
	}

	void TaskDialogMarquee()
	{
		OnPrivateDesktop(
			[]
			{
				TUiContext Ui;
				TApplication App(Ui);
				auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
				Owner->Realize();
				auto& Task = Owner->Create<TTaskDialog>();
				Task.Options = TDF_SHOW_MARQUEE_PROGRESS_BAR;
				static thread_local HWND Started;
				Started = nullptr;
				const auto Hook = SetWindowsHookExW(
					WH_CALLWNDPROC,
					[](int Code, WPARAM W, LPARAM L) -> LRESULT
					{
						if (Code == HC_ACTION)
						{
							const auto& Message = *reinterpret_cast<const CWPSTRUCT*>(L);
							if (Message.message == PBM_SETMARQUEE && Message.wParam)
								Started = Message.hwnd;
						}
						return CallNextHookEx(nullptr, Code, W, L);
					},
					nullptr, GetCurrentThreadId());
				CHECK(Hook);
				bool RunningOnShow = false;
				Task.GetOnShow().BindRuntime(*Owner,
					[&](TComponent&)
					{
						wchar_t Name[64]{};
						RunningOnShow = Started && IsChild(Task.GetHandle(), Started) && GetClassNameW(Started, Name, 64) &&
							std::wstring_view(Name) == PROGRESS_CLASSW && (GetWindowLongPtrW(Started, GWL_STYLE) & PBS_MARQUEE);
						PostMessageW(Task.GetHandle(), TDM_CLICK_BUTTON, IDOK, 0);
					});
				const auto Accepted = Task.Execute(*Owner);
				CHECK(UnhookWindowsHookEx(Hook));
				CHECK(Accepted && RunningOnShow && !App.GetLastException());
				return 0;
			});
	}

	void LiveTaskDialog()
	{
		OnPrivateDesktop(
			[]
			{
				TUiContext Ui;
				TApplication App(Ui);
				auto Owner = MakeComponent<TForm>(TConstructionContext(Ui));
				Owner->SetName("Wizard");
				auto& Start = Owner->Create<TTaskDialog>();
				Start.SetName("Start");
				Start.Options = TDF_ALLOW_DIALOG_CANCELLATION | TDF_SHOW_PROGRESS_BAR;
				Start.Title = L"Preparing";
				Start.Text = L"Work";
				Start.ExpandedText = L"Details";
				Start.FooterText = L"Status";
				Start.RadioButtons = TStringList(std::array<std::wstring_view, 2>{ L"One", L"Two" });
				Start.SetButtonEnabled(IDOK, false);
				CHECK(Start.FooterIcon == TTaskDialogIcon::None);
				CHECK(Throws<std::out_of_range>(
					[&]
					{
						Start.FooterIcon = static_cast<TTaskDialogIcon>(5);
					}));
				auto& Review = Owner->Create<TTaskDialog>();
				Review.SetName("Review");
				Review.FooterText = L"Check the results";
				Review.FooterIcon = TTaskDialogIcon::Warning;
				auto& Finish = Owner->Create<TTaskDialog>();
				Finish.SetName("Finish");
				Finish.Caption = L"Review";
				Finish.FooterText = L"Finished";
				Finish.FooterIcon = TTaskDialogIcon::Information;
				Finish.SetButtonElevationRequired(IDOK, true);
				Finish.MarqueeSpeed = 30;
				Finish.ProgressState = TProgressBarState::Paused;
				std::array<std::uint32_t, 16 * 16> Pixels;
				Pixels.fill(0xff2880f0);
				TImageEntry Entry(TBitmapImageView{ 16, 16, TBitmapAlphaMode::Straight, std::as_bytes(std::span(Pixels)), {} });
				Finish.CustomMainIcon = TImageCollection(std::array{ TImageAsset(Entry) });
				Finish.CustomFooterIcon = Finish.CustomMainIcon;
				const TFormClassCatalog Types(std::array{ &TForm::StaticClass(), &TTaskDialog::StaticClass() });
				auto Loaded = LoadForm(Ui, WriteForm(CaptureForm(*Owner).GetDocument(), Types));
				auto& Copy = RequireComponent<TTaskDialog>(Loaded.GetRoot(), "Finish");
				CHECK(RequireComponent<TTaskDialog>(Loaded.GetRoot(), "Start").FooterIcon == TTaskDialogIcon::None);
				CHECK(RequireComponent<TTaskDialog>(Loaded.GetRoot(), "Review").FooterIcon == TTaskDialogIcon::Warning);
				CHECK(Copy.FooterIcon == TTaskDialogIcon::Information);
				CHECK(Copy.CustomMainIcon == Finish.CustomMainIcon && Copy.CustomFooterIcon == Finish.CustomFooterIcon);
				CHECK(Copy.ProgressState == TProgressBarState::Paused && Copy.MarqueeSpeed == 30 && Copy.ElevationRequiredButtons.Contains(IDOK));
				CHECK(RequireComponent<TTaskDialog>(Loaded.GetRoot(), "Start").DisabledButtons.Contains(IDOK));
				Owner->Realize();
				struct TMessages
				{
					HWND Window, Progress;
					unsigned Texts, ElementWrites, IconWrites;
					bool Disabled, Enabled, Elevated, Marquee, Stock, Empty, Icons;
				};
				static thread_local TMessages Seen;
				Seen = {};
				const auto Hook = SetWindowsHookExW(
					WH_CALLWNDPROC,
					[](int Code, WPARAM W, LPARAM L) -> LRESULT
					{
						if (Code == HC_ACTION)
						{
							const auto& M = *reinterpret_cast<const CWPSTRUCT*>(L);
							if (M.hwnd == Seen.Window)
							{
								if (M.message == TDM_SET_ELEMENT_TEXT && std::wstring_view(reinterpret_cast<PCWSTR>(M.lParam)).starts_with(L"New "))
								{
									Seen.Texts |= 1u << M.wParam;
									++Seen.ElementWrites;
								}
								if (M.message == TDM_ENABLE_BUTTON && M.wParam == IDOK && M.lParam)
									Seen.Enabled = true;
								if (M.message == TDM_SET_BUTTON_ELEVATION_REQUIRED_STATE && M.wParam == IDOK && M.lParam)
									Seen.Elevated = true;
								if (M.message == TDM_UPDATE_ICON && M.wParam == TDIE_ICON_FOOTER &&
									M.lParam == reinterpret_cast<LPARAM>(TD_SHIELD_ICON))
									++Seen.IconWrites;
								if (M.message == TDM_NAVIGATE_PAGE)
								{
									auto& Page = *reinterpret_cast<const TASKDIALOGCONFIG*>(M.lParam);
									if (Page.dwFlags & TDF_USE_HICON_FOOTER)
										Seen.Icons = (Page.dwFlags & TDF_USE_HICON_MAIN) && Page.hMainIcon && Page.hFooterIcon &&
											!IS_INTRESOURCE(Page.hFooterIcon);
									else if (Page.pszFooterIcon == TD_WARNING_ICON)
										Seen.Stock = true;
									else if (!Page.pszFooterIcon)
										Seen.Empty = true;
								}
							}
							if (M.message == TDM_ENABLE_BUTTON && M.wParam == IDOK && !M.lParam)
								Seen.Disabled = true;
							if (M.message == PBM_SETPOS && M.wParam == 42)
								Seen.Progress = M.hwnd;
							if (M.message == PBM_SETMARQUEE && M.wParam && M.lParam == 45)
								Seen.Marquee = true;
						}
						return CallNextHookEx(nullptr, Code, W, L);
					},
					nullptr, GetCurrentThreadId());
				CHECK(Hook);
				int Clicks = 0, Radio = 0, Started = 0, Shown = 0, Closed = 0;
				Start.GetOnShow().BindRuntime(*Owner,
					[&](TComponent&)
					{
						if (++Started == 2)
						{
							CHECK(Seen.Empty && Start.GetHandle() == Seen.Window);
							return;
						}
						Seen.Window = Start.GetHandle();
						Start.Caption = L"Running";
						wchar_t Caption[32]{};
						GetWindowTextW(Seen.Window, Caption, 32);
						CHECK(std::wstring_view(Caption) == L"Running");
						Start.Text = L"New content";
						Start.Title = L"New instruction";
						Start.ExpandedText = L"New detail";
						Start.FooterText = L"New footer";
						const auto Writes = Seen.ElementWrites;
						Start.Text = L"New content";
						Start.Title = L"New instruction";
						Start.FooterText = L"New footer";
						CHECK(Writes == 4 && Seen.ElementWrites == Writes);
						Start.ProgressMax = 80;
						Start.ProgressPosition = 42;
						Start.ProgressState = TProgressBarState::Error;
						CHECK(Seen.Progress && SendMessageW(Seen.Progress, PBM_GETPOS, 0, 0) == 42 &&
							SendMessageW(Seen.Progress, PBM_GETSTATE, 0, 0) == PBST_ERROR);
						Start.Options = TDF_SHOW_MARQUEE_PROGRESS_BAR | TDF_ALLOW_DIALOG_CANCELLATION;
						Start.MarqueeSpeed = 45;
						Start.SetButtonEnabled(IDOK, true);
					});
				Start.GetOnRadioButtonClicked().BindRuntime(*Owner,
					[&](TComponent&, int Id)
					{
						Radio = Id;
					});
				Start.GetOnTimer().BindRuntime(*Owner,
					[&](TComponent&, unsigned, bool&)
					{
						if (Started == 2)
						{
							Start.Navigate(Finish);
							return;
						}
						if (!Clicks)
							SendMessageW(Seen.Window, TDM_CLICK_RADIO_BUTTON, 103, 0);
						Start.Close(IDOK);
					});
				Start.GetOnButtonClicked().BindRuntime(*Owner,
					[&](TComponent&, int Id, bool& AllowClose)
					{
						CHECK(Id == IDOK);
						if (++Clicks == 1)
							AllowClose = false;
						else
							Start.Navigate(Review);
					});
				Review.GetOnShow().BindRuntime(*Owner,
					[&](TComponent&)
					{
						CHECK(Seen.Stock && Review.GetHandle() == Seen.Window);
						Review.FooterIcon = TTaskDialogIcon::Shield;
						Review.FooterIcon = TTaskDialogIcon::Shield;
						CHECK(Seen.IconWrites == 1);
					});
				Review.GetOnTimer().BindRuntime(*Owner,
					[&](TComponent&, unsigned, bool&)
					{
						Review.Navigate(Start);
					});
				Finish.GetOnShow().BindRuntime(*Owner,
					[&](TComponent&)
					{
						++Shown;
						CHECK(Seen.Icons && Finish.GetHandle() == Seen.Window);
						Finish.FooterIcon = TTaskDialogIcon::Shield;
						CHECK(Seen.IconWrites == 1);
					});
				Finish.GetOnTimer().BindRuntime(*Owner,
					[&](TComponent&, unsigned, bool&)
					{
						Finish.Close(IDCANCEL);
					});
				Finish.GetOnClose().BindRuntime(*Owner,
					[&](TComponent&)
					{
						++Closed;
					});
				CHECK(Start.Execute(*Owner));
				CHECK(UnhookWindowsHookEx(Hook));
				CHECK(Seen.Texts == 15 && Seen.Disabled && Seen.Enabled && Seen.Elevated && Seen.Marquee && Seen.Icons);
				CHECK(Clicks == 2 && Radio == 103 && Started == 2 && Shown == 1 && Closed == 1 && !Review.GetHandle());
				CHECK(!Start.GetHandle() && !Finish.GetHandle() && Start.ModalResult == IDCANCEL && Finish.ModalResult == IDCANCEL &&
					!App.GetLastException());
				return 0;
			});
	}

	void PicturePreview()
	{
		const auto Folder = std::filesystem::temp_directory_path();
		const auto File = Folder / (L"DclPreview" + std::to_wstring(GetCurrentProcessId()) + L".bmp");
		const auto Other = File.wstring() + L".new";

		struct TCleanup
		{
			const std::filesystem::path& Path;

			~TCleanup()
			{
				DeleteFileW(Path.c_str());
			}
		} Cleanup{ File };

		std::ofstream(File, std::ios::binary).put('A');
		Detail::TPicturePreview Preview;
		unsigned Requests = 0;
		bool Decodes = true;
		const auto Read = [&](const wchar_t* Name, SIZE Size) -> HBITMAP
		{
			++Requests;
			CHECK(File == Name);
			return Decodes ? CreateBitmap(Size.cx, Size.cy, 1, 1, nullptr) : nullptr;
		};
		const auto Select = [&](LONG Width = 100, UINT Dpi = 96)
		{
			return Preview.Select(File.c_str(), { Width, 80 }, Dpi, Read);
		};
		CHECK(Select() && Preview.Get() && Requests == 1);
		CHECK(!Select() && Requests == 1);
		CHECK(Select(110) && Requests == 2);
		CHECK(Select(110, 144) && Requests == 3);
		std::ofstream(File, std::ios::app).put('B');
		CHECK(Select(110, 144) && Requests == 4);
		const auto Written = std::filesystem::last_write_time(File);
		std::ofstream(File, std::ios::binary).write("CD", 2);
		std::filesystem::last_write_time(File, Written + std::chrono::seconds(3));
		CHECK(Select(110, 144) && Requests == 5);
		Detail::TPicturePreview Second;
		CHECK(Second.Select(File.c_str(), { 110, 80 }, 144, Read) && Requests == 6);
		CHECK(Preview.Select(Other.c_str(), { 110, 80 }, 144, Read) && !Preview.Get() && Requests == 6);
		CHECK(Select() && Preview.Get());
		Decodes = false;
		CHECK(Select(110) && !Preview.Get());
		Decodes = true;
		CHECK(Select(110) && Preview.Get());
		CHECK(Preview.Select(L"", { 110, 80 }, 96, Read) && !Preview.Get());
		CHECK(Select(110) && Preview.Get());
		CHECK(Preview.Select(Folder.c_str(), { 110, 80 }, 96, Read) && !Preview.Get());
		CHECK(Select(110) && Preview.Get());
		CHECK(DeleteFileW(File.c_str()));
		CHECK(Select(110) && !Preview.Get());
	}

	int Configuration()
	{
		Run("picture selection preview and freshness", PicturePreview);
		Run("common dialog options, native results and notifications", CommonDialogs);
		Run("file list item inclusion and cancellation", FileItemInclusion);
		Run("live task dialog properties, timer, button veto and page navigation", LiveTaskDialog);
		Run("task dialog starts its native marquee on creation", TaskDialogMarquee);
		Run("file dialog defaults and inert refusal", DefaultsAndRefusals);
		Run("modern file and folder selection results", ModernSelections);
		Run("file dialog document bounds and codec", BoundsAndCodec);
		Run("file dialog three roots and ownership closure", ThreeRootsAndClosure);
		Run("file dialog prepared live configuration",
			[]
			{
				PreparedWrites<TFileOpenDialog>();
				PreparedWrites<TFileSaveDialog>();
			});
		return Failures ? 1 : 0;
	}

	int NativeConfigurationProof()
	{
		Run("One-time native Open/Save configuration without Show",
			[]
			{
				unsigned Created = 0, Released = 0;
				const auto RequireResult = [](HRESULT Result, const char* Operation)
				{
					std::printf("7P_NATIVE_CONFIGURATION operation=%s hresult=%08lx\n", Operation, static_cast<unsigned long>(Result));
					CHECK(SUCCEEDED(Result));
					if (FAILED(Result))
						throw TScenarioFailure{};
				};
				{
					TUiContext Ui;
					TApplication App(Ui);
					TNativeCallbackScope Callbacks;
					Callbacks.Enter(App);
					for (const bool Save : { false, true })
					{
						Detail::TFileDialogConfiguration C;
						C.Filters = TFileDialogFilterCollection(
							std::array{ TFileDialogFilter{ L"Forms", L"*.dclForm" }, TFileDialogFilter{ L"All files", L"*.*" } });
						C.FilterIndex = Save ? 0 : 1;
						C.Title = Save ? L"Save configuration proof" : L"Open configuration proof";
						C.FileName = L"sample";
						C.DefaultExtension = L"dclForm";
						C.PathMustExist = !Save;
						C.AddToRecent = Save;
						CHECK(C.InitialFolder.empty() && !C.ClientGuid && C.Filters.GetCount() == 2 && !C.Title.empty());
						std::vector<COMDLG_FILTERSPEC> Filters;
						for (const auto& F : C.Filters.GetValues())
							Filters.push_back({ F.Caption.c_str(), F.Pattern.c_str() });
						IFileDialog* Raw = nullptr;
						RequireResult(
							CoCreateInstance(Save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Raw)),
							"CoCreateInstance");
						++Created;
						const auto Release = [&](IFileDialog* Value)
						{
							Value->Release();
							++Released;
						};
						const std::unique_ptr<IFileDialog, decltype(Release)> Native(Raw, Release);
						Detail::ConfigureNativeFileDialog(*Native, C, { Save, !Save }, Filters);
						DWORD Options = 0;
						UINT Index = 0;
						RequireResult(Native->GetOptions(&Options), "GetOptions");
						RequireResult(Native->GetFileTypeIndex(&Index), "GetFileTypeIndex");
						constexpr DWORD Mask = FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | FOS_ALLOWMULTISELECT | FOS_PICKFOLDERS |
							FOS_ALLNONSTORAGEITEMS | FOS_PATHMUSTEXIST | FOS_FILEMUSTEXIST | FOS_OVERWRITEPROMPT | FOS_DONTADDTORECENT;
						const DWORD Expected =
							FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | (Save ? 0 : FOS_PATHMUSTEXIST | FOS_FILEMUSTEXIST | FOS_DONTADDTORECENT);
						CHECK((Options & Mask) == Expected);
						CHECK(Index == (Save ? 1u : 2u));
						if ((Options & Mask) != Expected || Index != (Save ? 1u : 2u))
							throw TScenarioFailure{};
						std::printf("7P_NATIVE_CONFIGURATION class=%s options=%08lx index=%u configured_once=1 show=0\n", Save ? "Save" : "Open",
							Options, Index);
					}
					CHECK(Created == 2 && Released == 2 && !App.GetLastException());
				}
			});
		return Failures ? 1 : 0;
	}
}
