#include "native_range_document.hpp"
#include "control_input_document.hpp"
#include "painted_controls_document.hpp"
#include "test_support.hpp"
#include "binding_fixture_document.hpp"
#include "../tools/form-bindings/generator.hpp"
#include "typed_event_document.hpp"
#include <dcl/form_bindings.hpp>
#include "text_edit_document.hpp"
#include "status_bar_document.hpp"
#include <nlohmann_json/json.hpp>
#include <iostream>
#include <sstream>

namespace DclTests::Bindings
{
	using namespace DclTests;
	using namespace DclBindings;
	using namespace BindingFixtures;

	namespace
	{
#include "typed_event_binding_tests.inc"
#include "native_ranges_binding_tests.inc"
#include "month_calendar_binding_tests.inc"
#include "control_input_binding_tests.inc"
#include "painted_controls_binding_tests.inc"

		void Planning()
		{
			const auto Fixtures = std::filesystem::path(DCL_FIXTURES);
			const auto Sample = Dcl::ReadForm(Raw(Fixtures / "ownership-parent.dclForm"), Catalog());
			const auto Goldens = Fixtures / "bindings-goldens";
			CHECK(Render(Sample, "Sample") == Raw(Goldens / "Sample.hpp"));
			CHECK(
				Render(Sample, "Sample", *Dcl::GetBuiltinFormComponents(), OutputKind::HandlerDeclarations) == Raw(Goldens / "Sample.handlers.inc"));
			const auto DefaultComponents = Dcl::GetBuiltinFormComponents();
			const auto Recipe = Render(Sample, "Sample", *DefaultComponents);
			CHECK(Recipe.find("TCompiledFormBuilder") != Recipe.npos && Recipe.find("Document_0") == Recipe.npos);
			auto Source = nlohmann::json::parse(Raw(Fixtures / "ownership-parent.dclForm"));
			auto& Label = Source["root"]["components"][1]["properties"];
			Label["WordWrap"] = true;
			Label["AutoSize"] = true;
			Label["Alignment"] = "Right";
			Label["Layout"] = "Center";
			Label["EllipsisPosition"] = "Word";
			Label["ShowAccelChar"] = false;
			const auto Wrapped = Render(Dcl::ReadForm(Source.dump(), Catalog()), "Wrapped", *DefaultComponents);
			CHECK(Recipe.find(".SetWordWrap(") == Recipe.npos && Recipe.find(".SetAutoSize(") == Recipe.npos);
			CHECK(Wrapped.find(".SetWordWrap(") != Wrapped.npos && Wrapped.find(".SetAutoSize(") != Wrapped.npos);
			for (auto Setter : { ".SetAlignment(", ".SetLayout(", ".SetEllipsisPosition(", ".SetShowAccelChar(" })
				CHECK(Recipe.find(Setter) == Recipe.npos && Wrapped.find(Setter) != Wrapped.npos);
			auto Unnamed = Dcl::MakeFormComponentRegistration<Dcl::TPanel>(
				"Dcl::TPanel", "dcl/forms.hpp",
				+[](const Dcl::TConstructionContext& C) -> Dcl::TComponentPtr<Dcl::TComponent>
				{
					return Dcl::MakeComponent<Dcl::TPanel>(C);
				});
			const std::array Entries{ Dcl::MakeFormComponentRegistration<Dcl::TForm>("Dcl::TForm", "dcl/forms.hpp"), Unnamed,
				Dcl::MakeFormComponentRegistration<Dcl::TButton>("Dcl::TButton", "dcl/forms.hpp"),
				Dcl::MakeFormComponentRegistration<Dcl::TLabel>("Dcl::TLabel", "dcl/forms.hpp") };
			const Dcl::TFormComponentSet MissingFactory(Dcl::TExactFormComponents{}, Entries);
			CHECK(Throws<Error>(
				[&]
				{
					Render(Sample, "Sample", MissingFactory);
				}));
			auto D = Small();
			const auto Header = Render(D, "Sample");
			CHECK(Header.starts_with(Marker("Sample")) && Header.find("Field_ToolsPanel") != Header.npos);
			CHECK(Header.find("Field_ApplyButton") == Header.npos && Header.find("Handle_OnApply") != Header.npos);
			CHECK(Header.find("#error invalid source") == Header.npos && Render(D, "Sample") == Header);
			D.GetData().Nodes[2].Events[0].Symbol = "invalid-symbol";
			CHECK(Throws<Error>(
				[&]
				{
					Render(D, "Sample");
				}));
			D.GetData().Nodes[2].Events[0].Symbol = "OnApply";
			D.GetData().Nodes[1].Name = "class";
			CHECK(Throws<Error>(
				[&]
				{
					Render(D, "Sample");
				}));
		}

		class TFontBindingRoot final : public Dcl::TForm
		{
		public:
			explicit TFontBindingRoot(Dcl::TConstructionKey Key)
				: TForm(Key)
			{
			}

			unsigned Calls = 0;

			void Apply(Dcl::TComponent&)
			{
				++Calls;
			}
		};

		std::string EmbeddedPayload(std::string_view Output)
		{
			std::string Bytes;
			for (auto At = Output.find("inline constexpr char Chunk_"); At != Output.npos; At = Output.find("inline constexpr char Chunk_", At))
			{
				const auto End = Output.find(';', At);
				auto Chunk = Output.substr(At, End - At);
				for (auto Escape = Chunk.find("\\x"); Escape != Chunk.npos; Escape = Chunk.find("\\x", Escape + 4))
					Bytes += static_cast<char>(std::stoul(std::string(Chunk.substr(Escape + 2, 2)), nullptr, 16));
				At = End + 1;
			}
			return Bytes;
		}

		void FontPlanning()
		{
			auto Document = Small();
			Document.GetData().Nodes[2].Events[0].Symbol = "FontApplied";
			const Dcl::TFontValue RootFont = Dcl::TExplicitFont{ L"Segoe UI", 600, 537, true, false, true };
			const Dcl::TFontValue ButtonFont = Dcl::TExplicitFont{ L"字型 \"demo\"", 577, 713, false, true, false };
			for (auto& Node : Document.GetData().Nodes)
				for (auto& Property : Node.Properties)
					if (Property.Name == "Font")
					{
						if (Node.Id == Document.GetData().Root)
							Property.Value = RootFont;
						if (Node.Id == ButtonId)
							Property.Value = ButtonFont;
					}
			const auto Output = Render(Document, "FontContract");
			const auto Payload = EmbeddedPayload(Output);
			const auto Reconstructed = Dcl::ReadForm(Payload, FixtureCatalog());
			CHECK(Reconstructed == Dcl::NormalizeForm(Document, FixtureCatalog()));
			CHECK(Output.find("MakeFormComponentRegistration<Dcl::TForm>") != Output.npos &&
				Output.find("MakeFormComponentRegistration<Dcl::TButton>") != Output.npos &&
				Output.find("MakeFormComponentRegistration<Dcl::TPropertyGrid>") == Output.npos);
			const Dcl::TTypedFormRuntimeAdapter<TFontBindingRoot> Adapter(+[](TFontBindingRoot&, Dcl::THandlerTable<TFontBindingRoot>& Table)
				{
					Table.Register<&TFontBindingRoot::Apply>("FontApplied");
				});
			Dcl::TUiContext Ui;
			Dcl::TFormLoadOptions Options;
			Options.Components = Dcl::CreateFullFormComponentSet();
			Options.RuntimeAdapter = &Adapter;
			auto Loaded = Dcl::LoadForm(Ui, Reconstructed, Options);
			CHECK(Loaded.GetRoot().GetFont() == RootFont && Loaded.GetReference<Dcl::TButton>(ButtonId).Get()->GetFont() == ButtonFont);
			Loaded.GetReference<Dcl::TButton>(ButtonId).Get()->GetOnClick().Invoke();
			CHECK(dynamic_cast<TFontBindingRoot&>(Loaded.GetRoot()).Calls == 1);
			std::printf("FONT_BINDINGS embedded_exact=1 unicode_family=1 fractional_points=1 typed_runtime_load=1 exact_components=1\n");
		}

		void TextEditPlanning()
		{
			const auto D =
				TextEditFixture::Document({ { "Multiline", true }, { "Caption", std::string("one\r\ntwo") }, { "MaxLength", std::int64_t{ 50000 } },
											  { "BackgroundColor", Dcl::TColorValue{ Dcl::TSystemColor::ControlFace } } },
					{ { "OnEditChange", "DraftChanged" }, { "OnAccept", "DraftAccepted" }, { "OnCancel", "DraftCancelled" } });
			const auto Output = Render(D, "Sample");
			CHECK(Output.find("#include <dcl/windows_widgets.hpp>") != Output.npos);
			CHECK(Output.find("TTextEdit") != Output.npos && Output.find("Handle_DraftChanged") != Output.npos &&
				Output.find("Handle_DraftAccepted") != Output.npos && Output.find("Handle_DraftCancelled") != Output.npos);
			const auto Payload = EmbeddedPayload(Output);
			CHECK(Dcl::ReadForm(Payload, DclBindings::Catalog()) == Dcl::NormalizeForm(D, DclBindings::Catalog()));
		}

		void PublicationTests(const std::filesystem::path& Root)
		{
			namespace Fs = std::filesystem;
			Fs::remove_all(Root);
			Fs::create_directories(Root);
			Paths P{ Root / L"表单.dclForm", Root, Root / "sub" / "Sample.hpp" };
			P = ResolvePaths(P);
			const auto D = Small();
			const auto Candidate = Render(D, "Sample");
			Write(P.Form, Dcl::WriteForm(D, Catalog()));
			CHECK(Generate(P) == Outcome::Written);
			CHECK(Raw(P.Output) == Candidate);
			const auto Time = Fs::last_write_time(P.Output);
			CHECK(Generate(P) == Outcome::Unchanged);
			CHECK(Fs::last_write_time(P.Output) == Time);
			const auto AtLimit = std::string(65536 - Raw(P.Form).size(), ' ') + Raw(P.Form);
			const Fs::path Archive(P.Output.native() + L".lib");
			Write(P.Form, AtLimit);
			CHECK(Generate(P) == Outcome::Written && EmbeddedPayload(Raw(P.Output)) == AtLimit && !Fs::exists(Archive));
			Write(P.Form, AtLimit + " ");
			Write(Archive, "unrelated");
			CHECK(Throws<Error>(
				[&]
				{
					Generate(P);
				}));
			CHECK(Raw(Archive) == "unrelated" && EmbeddedPayload(Raw(P.Output)) == AtLimit);
			Fs::remove(Archive);
			CHECK(Generate(P) == Outcome::Written && OwnsLibrary("Sample", Raw(Archive)));
			const auto Header = Raw(P.Output);
			const auto Data = Raw(Archive);
			CHECK(Header.find("DocumentData + 0, 65537") != Header.npos && Data.find(AtLimit + " ") != Data.npos);
			CHECK(Generate(P) == Outcome::Unchanged);
			Fs::remove(Archive);
			CHECK(Generate(P) == Outcome::Written && Raw(Archive) == Data && Raw(P.Output) == Header);
			// A frame edit alone must replace both the data and the referring symbols.
			const Paths Host{ Root / "Host.dclForm", Root, Root / "Host.hpp" };
			const auto Frame = Root / "Inner.dclForm";
			Write(Host.Form,
				R"({"version":10,"root":{"class":"TForm","name":"Root","components":[)"
				R"({"class":"TFrame","name":"Page","frame":"Inner.dclForm","parent":"Root"}]}})");
			const auto Inner = std::string(65536, ' ') + R"({"version":10,"root":{"class":"TFrame","name":"Inner"}})";
			Write(Frame, Inner);
			CHECK(Generate(Host, {}, OutputKind::Header, true) == Outcome::Written);
			const auto First = Raw(Host.Output);
			CHECK(Raw(Root / "Host.hpp.d").find("Inner.dclForm") != std::string::npos);
			Write(Frame, Inner + " ");
			CHECK(Generate(Host, {}, OutputKind::Header, true) == Outcome::Written);
			CHECK(Raw(Host.Output) != First && Raw(Root / "Host.hpp.lib").find(Inner + " ") != std::string::npos);
			const auto Shared = Root / "Shared.dclForm";
			Write(Frame,
				R"({"version":10,"modules":{"Shared":"Shared.dclForm"},"root":{"class":"TFrame","name":"Inner","components":[)"
				R"({"class":"TTreeView","name":"Nodes","parent":"Inner","properties":{"Images":{"$ref":"Icons","module":"Shared"}}}]}})");
			Write(Shared,
				R"({"version":10,"root":{"class":"TDataModule","name":"Shared","components":[{"class":"TImageList","name":"Icons"},{"class":"TTimer","name":"PrivateClock"}]}})");
			CHECK(Generate(Host, {}, OutputKind::Header, true) == Outcome::Written);
			CHECK(Raw(Root / "Host.hpp.d").find("Shared.dclForm") != std::string::npos && Raw(Host.Output).find("PrivateClock") == std::string::npos);
			for (const auto* Class : { "TTimer", "TImageList" })
			{
				const auto Name = std::string_view(Class) == "TTimer" ? "Icons" : "Missing";
				Write(Shared,
					std::string(R"({"version":10,"root":{"class":"TDataModule","name":"Shared","components":[{"class":")") + Class + R"(","name":")" +
						Name + R"("}]}})");
				CHECK(Throws<Error>(
					[&]
					{
						Generate(Host);
					}));
			}
			Write(Shared, R"({"version":10,"modules":{"Shared":"Shared.dclForm"},"root":{"class":"TDataModule","name":"Shared"}})");
			CHECK(Throws<Error>(
				[&]
				{
					Generate(Host);
				}));
			const auto WithWhitespace = "\n\t" + Dcl::WriteForm(D, Catalog()) + "\r\n";
			Write(P.Form, WithWhitespace);
			CHECK(Generate(P) == Outcome::Written && EmbeddedPayload(Raw(P.Output)) == WithWhitespace);
			Write(P.Form, Dcl::WriteForm(D, Catalog()));
			CHECK(Generate(P) == Outcome::Written);
			Write(P.Form, "{}");
			CHECK(Throws<Dcl::TFormError>(
				[&]
				{
					Generate(P);
				}));
			CHECK(Raw(P.Output) == Candidate);
			Write(P.Form, Dcl::WriteForm(D, Catalog()));
			for (const auto& Unowned : { std::string{}, std::string("#pragma once\n"), Marker("Other"),
					 std::string("// dcl_form_bindings format=2 unit=Sample\n"), std::string(129, 'a') + "\n" })
			{
				Write(P.Output, Unowned);
				CHECK(Throws<Error>(
					[&]
					{
						Generate(P);
					}));
				CHECK(Raw(P.Output) == Unowned);
			}
			const auto Changed = Candidate + "// changed\n";
			Write(P.Output, Candidate);
			const auto Before = Fs::last_write_time(P.Output);
			CHECK(Publish(P, "Sample", Candidate) == Outcome::Unchanged && Fs::last_write_time(P.Output) == Before);
			CHECK(Publish(P, "Sample", Changed) == Outcome::Written && Raw(P.Output) == Changed);
			CHECK(Publish(P, "Sample", Candidate) == Outcome::Written && Raw(P.Output) == Candidate);
			CHECK(Throws<Error>(
				[&]
				{
					ReadBytes(P.Output, 1);
				}));
			CHECK(Throws<std::system_error>(
				[&]
				{
					ReadBytes(Root / "missing.json", SIZE_MAX);
				}));
		}

		void PathsTest(const std::filesystem::path& Root)
		{
			namespace Fs = std::filesystem;
			Fs::remove_all(Root);
			Fs::create_directories(Root);
			Paths P{ Root / "input.dclForm", Root, Root / "A.hpp" };
			Write(P.Form, "form");
			CHECK(ResolvePaths(P).Output == Fs::absolute(P.Output).lexically_normal());
			auto Bad = P;
			Bad.Output = Root.parent_path() / "escape.hpp";
			CHECK(Throws<Error>(
				[&]
				{
					ResolvePaths(Bad);
				}));
			Bad = P;
			Bad.Output = Root;
			CHECK(Throws<Error>(
				[&]
				{
					ResolvePaths(Bad);
				}));
			Bad = P;
			Bad.Output = Root / "wrong.cpp";
			CHECK(Throws<Error>(
				[&]
				{
					ResolvePaths(Bad);
				}));
			Bad = P;
			Bad.Output = Root / "x.hpp:stream";
			CHECK(Throws<Error>(
				[&]
				{
					ResolvePaths(Bad);
				}));
			Bad = P;
			Bad.Output = Root / "CON.hpp";
			CHECK(Throws<Error>(
				[&]
				{
					ResolvePaths(Bad);
				}));
			Bad = P;
			Bad.Output = Root / "CON.more.hpp";
			CHECK(Throws<Error>(
				[&]
				{
					ResolvePaths(Bad);
				}));
			Bad = P;
			Bad.Output = Root / L"COM¹.hpp";
			CHECK(Throws<Error>(
				[&]
				{
					ResolvePaths(Bad);
				}));
			Bad = P;
			Bad.Output = Root / "bad." / "a.hpp";
			CHECK(Throws<Error>(
				[&]
				{
					ResolvePaths(Bad);
				}));
			Bad = P;
			Bad.Output = "C:relative.hpp";
			CHECK(Throws<Error>(
				[&]
				{
					ResolvePaths(Bad);
				}));
			Fs::create_directory(P.Output);
			CHECK(Throws<Error>(
				[&]
				{
					ResolvePaths(P);
				}));
			Fs::remove(P.Output);
			CHECK(CreateHardLinkW(P.Output.c_str(), P.Form.c_str(), nullptr));
			CHECK(Throws<Error>(
				[&]
				{
					ResolvePaths(P);
				}));
			Fs::remove(P.Output);
			Bad = P;
			Bad.Form = P.Output;
			CHECK(Throws<Error>(
				[&]
				{
					ResolvePaths(Bad);
				}));
			const auto Link = Root / "link.hpp";
			if (CreateSymbolicLinkW(Link.c_str(), P.Form.c_str(), SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE))
			{
				Bad = P;
				Bad.Output = Link;
				CHECK(Throws<Error>(
					[&]
					{
						ResolvePaths(Bad);
					}));
				CHECK(Fs::remove(Link));
				std::puts("Actual final reparse output rejected.");
			}
			else
				std::printf("Final symlink fixture unavailable: native=%lu; no reparse assertion performed.\n", GetLastError());
			const auto Directory = Root / "linked";
			const auto Target = Root / "target";
			Fs::create_directory(Target);
			if (CreateSymbolicLinkW(Directory.c_str(), Target.c_str(), SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE | SYMBOLIC_LINK_FLAG_DIRECTORY))
			{
				Bad = P;
				Bad.Output = Directory / "new.hpp";
				CHECK(Throws<Error>(
					[&]
					{
						ResolvePaths(Bad);
					}));
				CHECK(Fs::remove(Directory));
				std::puts("Actual reparse output ancestor rejected.");
			}
			else
				std::printf("Directory symlink fixture unavailable: native=%lu.\n", GetLastError());
		}
	} // namespace

	int CheckedControlsGeneration()
	{
		Run("checked controls typed generator admission",
			[]
			{
				auto D = Small();
				for (auto& N : D.GetData().Nodes)
					if (N.Class == "TRadioGroup")
					{
						N.Events.push_back({ "OnClick", "GroupActivated" });
					}
				const auto Output = Render(D, "Sample");
				CHECK(Output.find("Handle_GroupActivated") != Output.npos);
				CHECK(Output.find("#include <dcl/windows_buttons.hpp>") != Output.npos);
				for (const auto Name : { "TCheckBox", "TGroupBox", "TRadioButton", "TRadioGroup" })
				{
					CHECK(Output.find(std::string("Dcl::TComponentRef<Dcl::") + Name + ">") != Output.npos);
					CHECK(Output.find(std::string("MakeFormComponentRegistration<Dcl::") + Name + ">") != Output.npos);
				}
				Dcl::TClassRegistry Registry;
				Dcl::RegisterWindowsClasses(Registry);
				CHECK(!Registry.CanCreate("TButtonControl") && Registry.CanCreate("TCheckBox") && Registry.CanCreate("TRadioButton") &&
					Registry.CanCreate("TGroupBox") && Registry.CanCreate("TRadioGroup"));
				CHECK(!Dcl::GetBuiltinFormComponents()->GetCatalog().Find("TButtonControl"));
			});
		return Failures ? 1 : 0;
	}

	int Entry(int Argc, wchar_t** Argv)
	{
		if (Argc != 3)
			return 2;
		const std::wstring_view Scenario(Argv[1]);
		const std::filesystem::path Root(Argv[2]);
		if (Scenario == L"identifiers")
			Run("form identifiers and ownership", Planning);
		else if (Scenario == L"plan")
		{
			Run("Open typed signatures and handler declarations", TypedPlanning);
			Run("Production range signatures and declarations", NativeRangePlanning);
			Run("Month calendar bold-day binding", CalendarBindingPlanning);
			Run("Production input signatures and declarations", ControlInputPlanning);
			Run("Painted signatures and style values", PaintedPlanning);
			Run("text edit binding admission", TextEditPlanning);
			Run("Font values in generated binding payload", FontPlanning);
			Run(
				"Status Bar field and named handler admission",
				+[]
				{
					const auto D = StatusFixture::Document(true);
					const auto Output = Render(D, "Sample");
					CHECK(Output.find("#include <dcl/windows_bars.hpp>") != Output.npos && Output.find("TStatusBar") != Output.npos &&
						Output.find("Handle_PanelActivated") != Output.npos);
					const auto Payload = EmbeddedPayload(Output);
					const auto Reconstructed = Dcl::ReadForm(Payload, StatusFixture::Catalog());
					CHECK(Reconstructed == Dcl::NormalizeForm(D, StatusFixture::Catalog()));
					const auto& Status = Reconstructed.GetData().Nodes[1];
					CHECK(std::none_of(Status.Properties.begin(), Status.Properties.end(),
						[](const auto& P)
						{
							return P.Name == "Caption";
						}));
				});
		}
		else if (Scenario == L"publication")
		{
			Run("Component factory failure diagnostic and exit code", FactoryFailure);
			Run("ordinary output writing and unchanged skipping",
				[&]
				{
					PublicationTests(Root);
				});
			Run("Typed declarations output and refusal atomicity",
				[&]
				{
					TypedPublication(Root);
				});
		}
		else if (Scenario == L"paths")
			Run("supported paths and alias rejection",
				[&]
				{
					PathsTest(Root);
				});
		else
			return 2;
		std::printf("%u checks, %u failures\n", Checks, Failures);
		return Failures ? 1 : 0;
	}

} // namespace DclTests::Bindings
