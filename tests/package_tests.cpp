#include "test_support.hpp"
#include "desktop_policy.hpp"
#include "native_callback.hpp"
#include "window_image_diagnostics.hpp"
#include "callback_scope_fixture.hpp"
#include "../src/platform/windows/owned_forms_access.hpp"
#include "../src/platform/windows/owned_forms_test_access.hpp"
#include "package_fixture_paths.hpp"
#include <dcl/component_packages.hpp>
#include <dcl/form_files.hpp>
#include <dcl/designer_editing.hpp>
#include <optional>
#include <dcl/windows_design.hpp>
#include <dcl/windows_layout.hpp>
#include "../src/platform/windows/component_modules.hpp"
#include "../src/platform/windows/startup_test_access.hpp"
#include "../src/platform/windows/design_test_access.hpp"
#include <dcl/windows_menus.hpp>
#include "../designer/app/component_catalog.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <latch>
#include <objbase.h>
#include "typed_event_document.hpp"
#include <dcl/windows_graphics.hpp>
#include "native_fixture.hpp"
#include "painted_memory_dc.hpp"
#include <thread>

namespace DclTests::Packages
{
	namespace
	{
		using namespace Dcl;
		using namespace PackageFixturePaths;
		using Stage = TComponentPackageStage;
		using Paths = std::initializer_list<std::filesystem::path>;

		TComponentPackages Load(Paths P)
		{
			return LoadComponentPackages(std::span(P.begin(), P.size()));
		}

		struct TFixtureCounts
		{
			unsigned Queries = 0, Providers = 0;
		};

		TFixtureCounts Counts(HMODULE Module)
		{
			TFixtureCounts Value;
			if (Module)
			{
				using TRead = void(__cdecl*)(unsigned*, unsigned*) noexcept;
				const auto Address = GetProcAddress(Module, "DclPackageFixtureCounts");
				if (!Address)
					throw std::runtime_error("Fixture count entry missing.");
				std::bit_cast<TRead>(Address)(&Value.Queries, &Value.Providers);
			}
			return Value;
		}

		void Refuse(const std::filesystem::path& Path, Stage Expected, bool Executed, bool Queried, bool Provided, Paths Dependencies = {})
		{
			const auto Name = Path.filename().wstring();
			const auto Prior = Counts(GetModuleHandleW(Name.c_str()));
			std::vector<std::filesystem::path> Selection(Dependencies);
			Selection.push_back(Path);
			bool Refused = false;
			try
			{
				(void)LoadComponentPackages(Selection);
			}
			catch (const TComponentPackageError& E)
			{
				std::printf("PACKAGE_REFUSAL file=%s expected=%u observed=%u message=%s\n", Path.filename().string().c_str(),
					static_cast<unsigned>(Expected), static_cast<unsigned>(E.GetStage()), E.what());
				CHECK(E.GetStage() == Expected);
				CHECK(!E.GetPath().empty());
				Refused = true;
			}
			CHECK(Refused);
			const auto Module = GetModuleHandleW(Name.c_str());
			CHECK((Module != nullptr) == Executed);
			const auto After = Counts(Module);
			CHECK(After.Queries - Prior.Queries == (Queried ? 1u : 0u));
			CHECK(After.Providers - Prior.Providers == (Provided ? 1u : 0u));
			const auto Native = Detail::TStartupTestAccess::Observe();
			CHECK((Native.ClassLeases == std::array<unsigned, 3>{}));
		}

		void Positive()
		{
			auto Profile = Load({ dcl_package_derived, dcl_meter_package_test });
			CHECK(Profile.GetPackages().size() == 2);
			CHECK(Profile.GetPackages()[0].Id == "dcl.example.meter");
			CHECK(Profile.GetPackages()[1].Id == "dcl.test.derived");
			CHECK(Profile.GetComponents()->GetRegistry().GetClassCount() == GetBuiltinFormComponents()->GetRegistry().GetClassCount() + 2);
			const auto* Base = Profile.GetComponents()->GetRegistry().Find("TExampleMeter");
			const auto* Derived = Profile.GetComponents()->GetRegistry().Find("TDerivedPackageMeter");
			CHECK(Base && Derived);
			if (!Base || !Derived)
				throw std::logic_error("Package class receipts absent.");
			CHECK(Base->GetBase() == &TCustomControl::StaticClass());
			CHECK(Derived->GetBase() == Base);
			CHECK(Base->GetIdentity().GetBase() == &TCustomControl::StaticIdentity());
			CHECK(Derived->GetIdentity().GetBase() == &Base->GetIdentity());
			CHECK(Derived->IsA(Base->GetIdentity()) && Derived->IsA(TCustomControl::StaticIdentity()));
			CHECK(Profile.GetComponents()->GetRegistry().GetFactory(*Base) && Profile.GetComponents()->GetRegistry().GetFactory(*Derived));
			TUiContext Ui;
			for (const auto Mode : { TConstructionMode::Runtime(), TConstructionMode::Design() })
			{
				auto Object = Profile.GetComponents()->GetRegistry().Create("TDerivedPackageMeter", TConstructionContext(Ui, Mode));
				CHECK(Object->GetMode() == Mode.GetCreationMode());
				CHECK(&Profile.GetComponents()->Describe(*Object) == Derived);
				CHECK(Profile.GetComponents()->FindObject(*Object) != nullptr);
				CHECK(dynamic_cast<TCustomControl*>(Object.get()) != nullptr);
				CHECK(!dynamic_cast<TWinControl*>(Object.get())->HandleAllocated());
				auto* Level = Derived->FindProperty("Level");
				CHECK(Level);
				const std::array Values{ TPropertyAssignment{ "Level", std::int64_t{ 63 } } };
				Derived->PreparePersistentValues(Values).Apply(*Object);
				CHECK(std::get<std::int64_t>(Level->Get(*Object)) == 63);
			}
			std::vector<DclDesigner::TComponentPresentation> Presentation(
				DclDesigner::TDesignerComponentCatalog::Builtins().begin(), DclDesigner::TDesignerComponentCatalog::Builtins().end());
			for (const auto& P : Profile.GetPresentation())
				Presentation.push_back(P);
			DclDesigner::TDesignerComponentCatalog Catalog(Profile.GetComponents()->GetRegistry(), GetModuleHandleW(nullptr), Presentation);
			CHECK(Catalog.Find("TExampleMeter").ResourceModule == Profile.GetPackages()[0].Module);
			CHECK(Catalog.Find("TDerivedPackageMeter").ResourceModule == Profile.GetPackages()[1].Module);
			const auto& Meter = Catalog.Find("TExampleMeter");
			CHECK(Meter.IconResource == 1001);
			CHECK(std::ranges::find(Meter.Tags, L"Instrumentation") != Meter.Tags.end());
			CHECK(std::ranges::find(Meter.Keywords, L"gauge") != Meter.Keywords.end());
			CHECK(Catalog.Find("TDerivedPackageMeter").IconResource == 1001);
			CHECK(!Detail::TComponentPackageAccess::Lifetime(Catalog.GetFormCatalog()).expired());
		}

		void UnavailablePackageGraph()
		{
			const auto Profile = Load({ dcl_package_derived, dcl_meter_package_test });
			const auto Module = Profile.GetPackages()[1].Module;
			using TRead = unsigned(__cdecl*)() noexcept;
			const auto Address = GetProcAddress(Module, "DclPackageGraphChecks");
			CHECK(Address != nullptr);
			if (!Address)
				throw std::logic_error("Package graph counter export missing.");
			const auto Read = std::bit_cast<TRead>(Address);
			const auto Before = Read();
			constexpr std::string_view Text = R"({
      "version":10,
      "root":{"class":"TForm","name":"Form1",
       "parent":null,"properties":{},"events":{},"components":[
        {"class":"TDerivedPackageMeter","name":"Meter1",
         "parent":"Form1","properties":{},"events":{},"components":[]},
        {"class":"UnavailablePackageClass","name":"Missing1",
         "parent":"Form1","properties":{},"events":{},"components":[]}]},
      "zOrder":{"Form1":[
       "Meter1","Missing1"]}})";
			const auto& Catalog = Profile.GetComponents()->GetCatalog();
			const auto Document = ReadForm(Text, Catalog, {}, TFormDocumentPolicy::DesignerPreserveUnknown);
			CHECK(Read() > Before);
			CHECK(std::any_of(Document.GetData().Unresolved.begin(), Document.GetData().Unresolved.end(),
				[](const auto& Rule)
				{
					return Rule.Id == "00000000000000000000000000000003" && Rule.Class == "UnavailablePackageClass" &&
						Rule.Rule == "PackageFixture.Availability";
				}));
			CHECK(Throws<TFormError>(
				[&]
				{
					(void)ReadForm(Text, Catalog);
				}));
			const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
			const auto& Stock = GetBuiltinFormComponents()->GetCatalog();
			const auto Missing = ReadForm(Text, Stock, {}, Policy);
			CHECK(Missing.GetData().Nodes[1].Opaque.has_value());
			const auto Saved = WriteForm(Missing, Stock, {}, Policy);
			const auto Restored = ReadForm(Saved, Catalog, {}, Policy);
			CHECK(NormalizeForm(Missing, Catalog, {}, Policy) == Restored);
			CHECK(!Restored.GetData().Nodes[1].Opaque);
			CHECK(Restored.GetData().Nodes[1].Class == "TDerivedPackageMeter");
			auto Bad = std::string(Text);
			const auto Class = Bad.find("\"class\":\"TDerivedPackageMeter\"");
			const auto Properties = Bad.find("\"properties\":{}", Class);
			CHECK(Class != Bad.npos && Properties != Bad.npos);
			Bad.replace(Properties, std::string_view("\"properties\":{}").size(), "\"properties\":{\"Level\":101}");
			const auto Preserved = ReadForm(Bad, Stock, {}, Policy);
			const auto InvalidSaved = WriteForm(Preserved, Stock, {}, Policy);
			try
			{
				ReadForm(InvalidSaved, Catalog, {}, Policy);
				CHECK(false);
			}
			catch (const TFormError& Error)
			{
				const auto& D = Error.GetDiagnostic();
				CHECK(D.Code == TFormErrorCode::InvalidValue);
				CHECK(D.ComponentId == "00000000000000000000000000000002");
				CHECK(D.ComponentClass == "TDerivedPackageMeter");
				CHECK(D.Path == "/root/components/0/properties/Level");
				CHECK(D.Cause != nullptr);
				try
				{
					std::rethrow_exception(D.Cause);
				}
				catch (const std::out_of_range& Cause)
				{
					CHECK(std::string_view(Cause.what()) == "Meter Level must be between 0 and 100.");
				}
			}
			CHECK(WriteForm(Document, Catalog, {}, Policy) == WriteForm(Restored, Catalog, {}, Policy));

			std::printf(
				"7V_PACKAGE_GRAPH entered=%u unavailable_id=00000000000000000000000000000003 rule=PackageFixture.Availability\n", Read() - Before);
		}
	}

#include "typed_event_package_tests.inc"
#include "painted_package_tests.inc"
#include "control_input_package_tests.inc"
#include "callback_scope_tests.inc"

	int Admission()
	{
		CHECK(GetComponentRuntimeAbi().Revision == DCL_PACKAGE_ABI_REVISION);
		Run("Typed package signature identity and toolset admission", TypedPackageIdentity);
		Run("package preflight query dependencies and registration",
			[]
			{
				const auto ErrorMode = GetThreadErrorMode();
				const auto Stable = Load({ dcl_meter_package_test });
				const auto* StableSet = Stable.GetComponents().get();
				const auto* StableType = Stable.GetComponents()->GetRegistry().Find("TExampleMeter");
				Refuse(dcl_pkg_manifest_truncated, Stage::Preflight, false, false, false);
				Refuse(dcl_pkg_manifest_duplicate, Stage::Preflight, false, false, false);
				Refuse(dcl_pkg_manifest_unknown, Stage::Preflight, false, false, false);
				Refuse(dcl_pkg_manifest_wrong_type, Stage::Preflight, false, false, false);
				Refuse(dcl_pkg_manifest_depth, Stage::Preflight, false, false, false);
				Refuse(dcl_pkg_manifest_size, Stage::Preflight, false, false, false);
				Refuse(dcl_pkg_manifest_missing, Stage::Preflight, false, false, false);
				Refuse(dcl_pkg_manifest_negative, Stage::Preflight, false, false, false);
				Refuse(dcl_pkg_manifest_overflow, Stage::Preflight, false, false, false);
				Refuse(dcl_pkg_manifest_abi_short, Stage::Preflight, false, false, false);
				Refuse(dcl_pkg_manifest_abi_long, Stage::Preflight, false, false, false);
				Refuse(dcl_pkg_manifest_dependencies, Stage::Dependency, false, false, false);
				Refuse(dcl_pkg_manifest_duplicate_dependency, Stage::Preflight, false, false, false);
				const auto Reordered = Load({ dcl_pkg_manifest_reordered });
				CHECK(Reordered.GetPackages().size() == 1);
				const auto ReorderedCounts = Counts(Reordered.GetPackages()[0].Module);
				CHECK(ReorderedCounts.Queries == 1 && ReorderedCounts.Providers == 1);
				Refuse(dcl_pkg_wrong_abi, Stage::Compatibility, false, false, false);
				Refuse(dcl_pkg_old_abi, Stage::Compatibility, false, false, false);
				std::printf(
					"PACKAGE_ABI current=%u old_fixture=%u rejected_by=compatibility\n", DCL_PACKAGE_ABI_REVISION, DCL_PACKAGE_ABI_REVISION - 1u);
				Refuse(dcl_pkg_wrong_sdk, Stage::Compatibility, false, false, false);
				Refuse(dcl_pkg_missing_package, Stage::Dependency, false, false, false);
				Refuse(dcl_pkg_wrong_version, Stage::Dependency, false, false, false, { dcl_meter_package_test });
				Refuse(dcl_pkg_cycle_a, Stage::Dependency, false, false, false, { dcl_pkg_cycle_b });
				Refuse(dcl_pkg_missing_entry, Stage::Query, true, false, false);
				Refuse(dcl_pkg_query_refusal, Stage::Query, true, true, false);
				Refuse(dcl_pkg_wrong_runtime, Stage::Compatibility, true, true, false);
				Refuse(dcl_pkg_wrong_size, Stage::Query, true, true, false);
				Refuse(dcl_pkg_query_abi, Stage::Compatibility, true, true, false);
				Refuse(dcl_pkg_throwing, Stage::Registration, true, true, true);
				Refuse(dcl_pkg_builtin_duplicate, Stage::Registration, true, true, true);
				Refuse(dcl_pkg_malformed, Stage::Registration, true, true, true);
				Refuse(dcl_pkg_wrong_base, Stage::Registration, true, true, true);
				Refuse(dcl_pkg_missing_icon, Stage::Catalog, true, true, true);
				Refuse(dcl_pkg_missing_native, Stage::Load, false, false, false);
				Refuse(dcl_pkg_duplicate, Stage::Registration, true, true, true, { dcl_meter_package_test });
				auto Native = Load({ dcl_pkg_native_positive });
				CHECK(Native.GetPackages().size() == 1);
				bool WrongFlavor = false;
				try
				{
					(void)Load({ dcl_meter_package });
				}
				catch (const TComponentPackageError& E)
				{
					WrongFlavor = E.GetStage() == Stage::Compatibility;
				}
				CHECK(WrongFlavor);
				CHECK(GetModuleHandleW(L"dcl_runtime.dll") == nullptr);
				CHECK(GetModuleHandleW(dcl_meter_package.filename().c_str()) == nullptr);
				CHECK(Throws<TComponentPackageError>(
					[]
					{
						(void)Load({ dcl_meter_package_test, dcl_meter_package_test });
					}));
				CHECK(Stable.GetComponents().get() == StableSet);
				CHECK(Stable.GetComponents()->GetRegistry().Find("TExampleMeter") == StableType);
				CHECK(GetBuiltinFormComponents()->GetRegistry().Find("TExampleMeter") == nullptr);
				Positive();
				UnavailablePackageGraph();
				CHECK(GetThreadErrorMode() == ErrorMode);
			});
		Run("Public input package signature identity", InputPackageIdentity);
		Run("Painted package signature and virtual painting", PaintedPackageIdentity);
		return Failures ? 1 : 0;
	}

	int Lifetime()
	{
		Run("package registry catalog session graph and capture lifetime",
			[]
			{
				std::weak_ptr<const void> Weak;
				std::optional<TFormClassCatalog> Saved;
				std::optional<TClassRegistry> Registry;
				DclDesigner::TComponentPresentation View;
				TDocumentSnapshot Snapshot;
				{
					const auto Profile = Load({ dcl_meter_package_test });
					Weak = Detail::TComponentPackageAccess::Lifetime(Profile.GetComponents()->GetCatalog());
					View = Profile.GetPresentation().front();
					Registry = Profile.GetComponents()->GetRegistry();
					const auto* Type = Registry->Find("TExampleMeter");
					const std::array Types{ Type };
					Saved.emplace(*Registry, Types);
				}
				CHECK(!Weak.expired());
				Saved.reset();
				CHECK(!Weak.expired());
				{
					const std::array Types{ Registry->Find("TExampleMeter") };
					TFormClassCatalog Subset(*Registry, Types);
					Registry.reset();
					CHECK(!Weak.expired());
					if (!Weak.expired())
						CHECK(View.DisplayName == L"Application Meter");
				}
				CHECK(Weak.expired());
				{
					std::unique_ptr<TEditingSession> Session;
					{
						auto Profile = Load({ dcl_meter_package_test });
						Weak = Detail::TComponentPackageAccess::Lifetime(Profile.GetComponents()->GetCatalog());
						const auto Document = ReadFormFile(MeterForm, Profile.GetComponents()->GetCatalog());
						Session = std::make_unique<TEditingSession>(Document, Profile.GetComponents()->GetCatalog());
						Snapshot = Session->GetSnapshot();
					}
					CHECK(!Weak.expired());
					CHECK(Snapshot.GetDocument().GetData().Nodes.size() == 2);
					Session.reset();
					CHECK(Weak.expired());
					CHECK(Snapshot.GetDocument().GetData().Nodes[1].Class == "TExampleMeter");
				}
				TUiContext Ui;
				TLoadedForm Loaded;
				TCapturedForm Captured;
				{
					auto Profile = Load({ dcl_meter_package_test });
					Weak = Detail::TComponentPackageAccess::Lifetime(Profile.GetComponents()->GetCatalog());
					auto Document = ReadFormFile(MeterForm, Profile.GetComponents()->GetCatalog());
					for (auto& Node : Document.GetData().Nodes)
						Node.Events.clear();
					TFormLoadOptions Options;
					Options.Components = Profile.GetComponents();
					Loaded = LoadForm(Ui, Document, Options);
					Captured = CaptureForm(Loaded);
					CHECK(!Loaded.GetRoot().HandleAllocated());
				}
				CHECK(!Weak.expired());
				Loaded = {};
				CHECK(!Weak.expired());
				CHECK(Captured.GetDocument().GetData().Nodes.size() == 2);
				Captured = {};
				CHECK(Weak.expired());
				CHECK(GetModuleHandleW(dcl_meter_package_test.filename().c_str()) != nullptr);
				CHECK((Detail::TStartupTestAccess::Observe().ClassLeases == std::array<unsigned, 3>{}));
			});
		return Failures ? 1 : 0;
	}

	int NativeLifetime()
	{
		const auto HasSta = []
		{
			APTTYPE Apartment{};
			APTTYPEQUALIFIER Qualifier{};
			return SUCCEEDED(CoGetApartmentType(&Apartment, &Qualifier)) && (Apartment == APTTYPE_STA || Apartment == APTTYPE_MAINSTA);
		};
		// Check the private desktop thread before any window can bring in other COM clients.
		Run("UI context balances OLE and preserves the caller's initialization",
			[&]
			{
				CHECK(!HasSta());
				{
					TUiContext Ui;
					for (int Cycle = 0; Cycle < 2; ++Cycle)
					{
						TApplication Application(Ui);
						CHECK(HasSta());
					}
					CHECK(HasSta());
				}
				CHECK(!HasSta());

				const auto Ole = OleInitialize(nullptr);
				CHECK(Ole == S_OK);
				if (SUCCEEDED(Ole))
				{
					{
						TUiContext Ui;
						TApplication Application(Ui);
					}
					CHECK(HasSta());
					OleUninitialize();
					CHECK(!HasSta());
				}
			});
		Run("shared runtime native class leases and owning-thread cleanup",
			[&]
			{
				const auto Before = Detail::TStartupTestAccess::Observe();
				CHECK((Before.ClassLeases == std::array<unsigned, 3>{}));
				const auto Module = GetModuleHandleW(L"dcl_runtime_test.dll");
				for (int Cycle = 0; Cycle < 2; ++Cycle)
				{
					{
						TUiContext Ui;
						TApplication Application(Ui);
						CHECK(HasSta());
						auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
						Form->Visible = false;
						Form->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 500, 320 } });
						auto& Host = Form->Create<TPanel>();
						Host.Parent = Form.get();
						Host.Align = TAlign::Client;
						Host.BeginLayoutUpdate();
						auto& Edge = Form->Create<TPanel>();
						Edge.Parent = &Host;
						Edge.Align = TAlign::Left;
						{
							auto Geometry = std::get<Dcl::TChildGeometry>(Edge.GetGeometry());
							Geometry.Width = 150;
							Edge.SetGeometry(Geometry);
						}
						auto& Split = Form->Create<TSplitter>();
						Split.Parent = &Host;
						Split.Align = TAlign::Left;
						Split.LayoutOrder = 1;
						auto& Client = Form->Create<TPanel>();
						Client.Parent = &Host;
						Client.Align = TAlign::Client;
						Split.SetPanes(TComponentRef<TControl>(Edge), TComponentRef<TControl>(Client));
						Host.EndLayoutUpdate();
						auto& Surface = Form->Create<TDesignSurface>();
						Surface.Parent = &Client;
						Surface.SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 250, 180 });
						Form->Realize();
						ApplyDesktop(Form->GetHandle(), TDesktopPolicy::Hidden);
						CHECK(!IsWindowVisible(Form->GetHandle()));
						CHECK(reinterpret_cast<HMODULE>(GetClassLongPtrW(Form->GetHandle(), GCLP_HMODULE)) == Module);
						CHECK(Detail::TStartupTestAccess::Observe().ClassLeases[0] == 1);
						auto Design = MakeComponent<TForm>(TConstructionContext(Ui, TConstructionMode::Design()));
						Design->SetGeometry(Dcl::TFormGeometry{ { 0, 0 }, { 180, 120 } });
						auto& Popup = Design->Create<TContextMenu>();
						Popup.AddItem(TMenuItemKind::Command).SetCaption(L"Lease preview");
						Surface.Attach(*Design);
						Surface.RefreshView();
						Surface.OpenContextMenu(TComponentRef<TContextMenu>(Popup), { 10, 10 });
						const auto Plane = Detail::TDesignTestAccess::Plane(Surface);
						CHECK(Detail::TStartupTestAccess::Observe().ClassLeases[1] == 1);
						CHECK(Surface.IsViewActive());
						CHECK(Plane != nullptr);
						CHECK(!Popup.GetHandle());
						CHECK(reinterpret_cast<HMODULE>(GetClassLongPtrW(Plane, GCLP_HMODULE)) == Module);
						CHECK(!Design->GetMainMenu());
						std::array<Detail::TProjectedAdornmentCell, 32> Cells;
						const auto CellCount = Detail::TDesignTestAccess::AdornmentCells(Surface, Cells);
						CHECK(CellCount == 0);
						Surface.CloseContextMenu();
						const auto ClosedPlane = Detail::TDesignTestAccess::Plane(Surface);
						const auto ClosedLeases = Detail::TStartupTestAccess::Observe().ClassLeases[1];
						std::printf("NATIVE_PLANE_CLOSE cycle=%d cells=%zu main_menu=%d active=%d popup=%d before=%p after=%p leases=%u\n", Cycle,
							CellCount, static_cast<bool>(Design->GetMainMenu()), Surface.IsViewActive(),
							static_cast<bool>(Surface.GetOpenContextMenu()), Plane, ClosedPlane, ClosedLeases);
						CHECK(Surface.IsViewActive());
						CHECK(!Surface.GetOpenContextMenu());
						CHECK(ClosedPlane == nullptr);
						CHECK(ClosedLeases == 1);
						Surface.OpenContextMenu(TComponentRef<TContextMenu>(Popup), { 10, 10 });
						const auto ExternalPlane = Detail::TDesignTestAccess::Plane(Surface);
						CHECK(ExternalPlane != nullptr);
						Surface.BeginCapture();
						CHECK(GetCapture() == Surface.GetHandle());
						CHECK(DestroyWindow(ExternalPlane));
						CHECK(!IsWindow(ExternalPlane) && !Detail::TDesignTestAccess::Plane(Surface));
						CHECK(Surface.IsViewActive() && GetCapture() == nullptr);
						WNDCLASSEXW RetainedClass{ sizeof(RetainedClass) };
						CHECK(GetClassInfoExW(Module, L"Dcl.Native.DesignAdornment", &RetainedClass));
						CHECK(RetainedClass.hInstance == Module);
						CHECK(Detail::TStartupTestAccess::Observe().ClassLeases[1] == 1);
						CHECK(!Host.GetLayoutPending());
						CHECK(Host.GetLayoutStatus() == TLayoutStatus::Ready);
						SendMessageW(Split.GetHandle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(1, 8));
						std::printf("NATIVE_CLASS_LEASE cycle=%d resizing=%d capture=%p splitter=%p ghost_leases=%u\n", Cycle, Split.GetIsResizing(),
							GetCapture(), Split.GetHandle(), Detail::TStartupTestAccess::Observe().ClassLeases[2]);
						CHECK(Split.GetIsResizing());
						CHECK(GetCapture() == Split.GetHandle());
						CHECK(Detail::TStartupTestAccess::Observe().ClassLeases[2] == 1);
						Split.CancelResize();
						CHECK(!Split.GetIsResizing());
						CHECK(GetCapture() != Split.GetHandle());
						Surface.OpenContextMenu(TComponentRef<TContextMenu>(Popup), { 10, 10 });
						CHECK(Detail::TDesignTestAccess::Plane(Surface) != nullptr);
						CHECK(Detail::TStartupTestAccess::Observe().ClassLeases[1] == 1);
						Surface.Detach();
						Design.reset();
						CHECK(Detail::TStartupTestAccess::Observe().ClassLeases[1] == 1);
						CHECK(!Application.GetLastException());
					}
					const auto After = Detail::TStartupTestAccess::Observe();
					CHECK((After.ClassLeases == std::array<unsigned, 3>{}));
					for (const auto* Name : { L"Dcl.Native.Window", L"Dcl.Native.DesignAdornment", L"Dcl.Native.Splitter.Ghost" })
					{
						WNDCLASSEXW Info{ sizeof(Info) };
						CHECK(!GetClassInfoExW(Module, Name, &Info));
					}
				}
				std::latch Ready(1), Release(1);
				std::exception_ptr WorkerError;
				std::thread Worker;
				{
					TUiContext Ui;
					auto Application = std::make_unique<TApplication>(Ui);
					auto Form = MakeComponent<TForm>(TConstructionContext(Ui));
					Form->Visible = false;
					Form->Realize();
					Worker = std::thread(
						[&]
						{
							try
							{
								TUiContext Other;
								TApplication OtherApplication(Other);
								Ready.count_down();
								Release.wait();
							}
							catch (...)
							{
								WorkerError = std::current_exception();
								Ready.count_down();
							}
						});
					Ready.wait();
					CHECK(Detail::TStartupTestAccess::Observe().ClassLeases[0] == 2);
					Form.reset();
					Application.reset();
					CHECK(Detail::TStartupTestAccess::Observe().ClassLeases[0] == 1);
				}
				Release.count_down();
				Worker.join();
				if (WorkerError)
					std::rethrow_exception(WorkerError);
				const auto After = Detail::TStartupTestAccess::Observe();
				CHECK((After.ClassLeases == std::array<unsigned, 3>{}));
			});
		return Failures ? 1 : 0;
	}
}
