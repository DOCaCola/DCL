#include <dcl/windows_checked_items.hpp>
#include <dcl/windows_edits.hpp>
#include "native_range_document.hpp"
#include "test_support.hpp"
#include "writer_carrier.hpp"
#include <dcl/windows_date_time_picker.hpp>
#include <dcl/windows_month_calendar.hpp>
#include "presentation_value_document.hpp"
#include "paint_value_document.hpp"
#include "accessibility_value_document.hpp"
#include "editing_graph_document.hpp"
#include "form_file_document.hpp"
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_buttons.hpp>
#include <dcl/windows_menus.hpp>
#include <dcl/windows_bars.hpp>
#include <dcl/windows_images.hpp>
#include <dcl/windows_pages.hpp>
#include <dcl/windows_layout.hpp>
#include <dcl/windows_tree.hpp>
#include <dcl/windows_list_view.hpp>
#include <dcl/windows_dialogs.hpp>
#include <dcl/form_fragments.hpp>
#include <fstream>
#include <sstream>
#include <filesystem>

namespace DclTests::Writer
{
	namespace
	{
		using namespace Dcl;

		void RequireLfFixture(std::string_view Bytes, const std::filesystem::path& Path)
		{
			const auto Position = Bytes.find('\r');
			if (Position == std::string_view::npos)
				return;
			const auto Prefix = Bytes.substr(0, Position);
			const auto Line = std::count(Prefix.begin(), Prefix.end(), '\n') + 1;
			throw std::runtime_error("LF-only writer fixture " + Path.generic_string() + " contains a CR byte at line " + std::to_string(Line) + ".");
		}

		std::string Raw(const std::filesystem::path& Path)
		{
			std::ifstream File(Path, std::ios::binary);
			if (!File)
				throw std::runtime_error("Missing writer golden");
			std::string Bytes{ std::istreambuf_iterator<char>(File), {} };
			RequireLfFixture(Bytes, Path);
			return Bytes;
		}

		void FixtureLineEndings()
		{
			const std::filesystem::path Path = "sample-inventory.tsv";
			RequireLfFixture("first\nsecond\n", Path);
			const auto Refuses = [&](std::string_view Bytes, unsigned Line)
			{
				bool Refused = false;
				try
				{
					RequireLfFixture(Bytes, Path);
				}
				catch (const std::runtime_error& Error)
				{
					Refused = true;
					const std::string Message = Error.what();
					CHECK(Message.find("sample-inventory.tsv") != std::string::npos &&
						Message.find("line " + std::to_string(Line) + ".") != std::string::npos);
				}
				CHECK(Refused);
			};
			Refuses("first\nsecond\r\n", 2);
			Refuses("first\ronly", 1);
		}

		TFormClassCatalog Builtins()
		{
			const std::array Types{ &TComponent::StaticClass(), &TForm::StaticClass(), &TPanel::StaticClass(), &TButton::StaticClass(),
				&TLabel::StaticClass(), &TTextEdit::StaticClass(), &TCheckListBox::StaticClass(), &TCheckGroup::StaticClass(),
				&TBitBtn::StaticClass(), &TSpeedButton::StaticClass(), &TToggleBox::StaticClass(), &TMonthCalendar::StaticClass(),
				&TDateTimePicker::StaticClass(), &TComboBox::StaticClass(), &TListBox::StaticClass(), &TCheckBox::StaticClass(),
				&TGroupBox::StaticClass(), &TRadioButton::StaticClass(), &TRadioGroup::StaticClass(), &TActionList::StaticClass(),
				&TAction::StaticClass(), &TMainMenu::StaticClass(), &TContextMenu::StaticClass(), &TMenuItem::StaticClass(),
				&TImageList::StaticClass(), &TToolBar::StaticClass(), &TToolBarButton::StaticClass(), &TStatusBar::StaticClass(),
				&TPageControl::StaticClass(), &TTabSheet::StaticClass(), &TSplitter::StaticClass(), &TTreeView::StaticClass(),
				&TTreeNode::StaticClass(), &TListView::StaticClass(), &TFileOpenDialog::StaticClass(), &TFileSaveDialog::StaticClass(),
				&WriterGolden::TCarrier::StaticClass(), &DclTests::PresentationValues::TStyleData::StaticClass(),
				&DclTests::PaintValues::TPaintData::StaticClass(), &DclTests::AccessibilityValues::TAccessibleData::StaticClass() };
			return TFormClassCatalog(Types);
		}

		void Goldens()
		{
			const auto Folder = std::filesystem::path(DCL_FIXTURES) / "writer-goldens";
			std::istringstream Inventory(Raw(Folder / "inventory.tsv"));
			std::string Line;
			while (std::getline(Inventory, Line))
			{
				std::istringstream Row(Line);
				std::string Name, Kind, Tag;
				std::getline(Row, Name, '\t');
				std::getline(Row, Kind, '\t');
				std::getline(Row, Tag, '\t');
				if (Kind == "refused")
					continue;
				const auto Catalog = Tag == "editing" ? EditingFixture::Catalog()
					: Tag == "graph"                  ? GraphFixture::Classes()
					: Tag == "file"                   ? FileFixture::Catalog()
													  : Builtins();
				const auto Expected = Raw(Folder / Name);
				TFormLimits Limits;
				Limits.InputBytes = Expected.size();
				std::string Output = "unchanged";
				if (Kind == "form")
				{
					const auto D = ReadForm(Expected, Catalog);
					const auto Before = D;
					if (Name == "check-list-box.dclForm" || Name == "check-group.dclForm")
					{
						const auto Refuse = [&](std::string_view Property, std::string_view Old, std::string_view Invalid)
						{
							auto Bytes = Expected;
							const auto Member = Bytes.find(std::string("\"") + std::string(Property) + "\":");
							CHECK(Member != Bytes.npos);
							const auto At = Bytes.find(Old, Member);
							CHECK(At != Bytes.npos);
							Bytes.replace(At, Old.size(), Invalid);
							CHECK(Throws<TFormError>(
								[&]
								{
									(void)ReadForm(Bytes, Catalog);
								}));
						};
						Refuse("CheckedIndices", "1", "3");
						if (Name == "check-list-box.dclForm")
							Refuse("GrayedIndices", "2", "1");
						else
							Refuse("Columns", "2", "17");
					}
					CHECK(WriteForm(D, Catalog) == Expected);
					CHECK(WriteForm(D, Catalog, Limits) == Expected);
					--Limits.InputBytes;
					CHECK(Throws<TFormError>(
						[&]
						{
							Output = WriteForm(D, Catalog, Limits);
						}));
					CHECK(Output == "unchanged");
					CHECK(D == Before);
				}
				else
				{
					CHECK(Kind == "fragment");
					const auto F = ReadFragment(Expected, Catalog);
					const auto Before = F;
					CHECK(WriteFragment(F, Catalog) == Expected);
					CHECK(WriteFragment(F, Catalog, Limits) == Expected);
					--Limits.InputBytes;
					CHECK(Throws<TFormError>(
						[&]
						{
							Output = WriteFragment(F, Catalog, Limits);
						}));
					CHECK(Output == "unchanged");
					CHECK(F == Before);
				}
				if (Failures)
					throw TScenarioFailure{};
			}
		}

		void NamedSets()
		{
			const auto Catalog = Builtins();
			const auto Empty = Raw(std::filesystem::path(DCL_FIXTURES) / "writer-goldens/empty-form.dclForm");
			const auto Load = [&](std::string_view Value)
			{
				auto Bytes = Empty;
				const auto At = Bytes.find("{", Bytes.find(R"("root")"));
				Bytes.insert(At + 1, R"("properties":{"Anchors":)" + std::string(Value) + "},");
				return ReadForm(Bytes, Catalog);
			};
			CHECK(WriteForm(Load(R"(["Top","Left"])"), Catalog) == Empty);
			const auto Changed = Load(R"(["Bottom","Right"])");
			const auto Bytes = WriteForm(Changed, Catalog);
			CHECK(Bytes.find("\"Right\"") < Bytes.find("\"Bottom\""));
			CHECK(ReadForm(Bytes, Catalog) == Changed);
			CHECK(WriteForm(Load("[]"), Catalog).find("\"Anchors\": []") != std::string::npos);
			for (const auto Invalid : { R"(["Diagonal"])", R"(["Right","Right"])", "3" })
				CHECK(Throws<TFormError>(
					[&]
					{
						(void)Load(Invalid);
					}));
		}

		void NamedWireValues()
		{
			const auto Components = GetBuiltinFormComponents();
			const auto& Catalog = Components->GetCatalog();
			const auto Input =
				R"({"version":10,"root":{"class":"TForm","name":"Main","properties":{"Placement":"DefaultPosition","Font":{"family":"Segoe UI","pointSize":8.015625}},"components":[{"class":"TNumericUpDown","name":"Amount","parent":"Main","properties":{"DecimalPlaces":2,"Maximum":9007199254740991.23,"Value":900719925474099122e-2}}]}})";
			const auto Bytes = WriteForm(ReadForm(Input, Catalog), Catalog);
			TUiContext Ui;
			const auto Loaded = LoadForm(Ui, Bytes);
			const auto Value = GetFormComponent<TNumericUpDown>(Loaded.GetRoot(), "Amount").Get()->GetValue();
			CHECK(Value.GetCoefficient() == 900719925474099122LL && Value.GetScale() == 2);
			CHECK(Bytes.find("8.015625") != Bytes.npos);
			CHECK(Bytes.find("zOrder") == Bytes.npos);
			CHECK(WriteForm(ReadForm(Bytes, Catalog), Catalog) == Bytes);
			auto BadFont = std::string(Input);
			BadFont.replace(BadFont.find("8.015625"), 8, "8.01562501");
			CHECK(Throws<TFormError>(
				[&]
				{
					(void)ReadForm(BadFont, Catalog);
				}));
			auto BadPlacement = std::string(Input);
			BadPlacement.replace(BadPlacement.find("DefaultPosition"), 15, "MissingPosition");
			CHECK(Throws<TFormError>(
				[&]
				{
					(void)ReadForm(BadPlacement, Catalog);
				}));
		}

		void Unicode()
		{
			const auto Catalog = Builtins();
			const auto Good = ReadForm(Raw(std::filesystem::path(DCL_FIXTURES) / "writer-goldens/scalars.dclForm"), Catalog);
			const std::array<std::string, 6> Invalid{ "\xFF", "\xC0\xAF", "\xED\xA0\x80", "\xF4\x90\x80\x80", "\xE2\x82", "\xE2\x28\xA1" };
			const std::array<std::string_view, 6> Expected{ "Valid UTF-8", "Valid UTF-8", "Unicode scalar value", "Unicode scalar value",
				"Complete UTF-8 sequence", "UTF-8 continuation" };
			for (std::size_t I = 0; I < Invalid.size(); ++I)
			{
				auto D = Good;
				for (auto& P : D.GetData().Nodes[1].Properties)
					if (P.Name == "Text")
						P.Value = Invalid[I];
				const auto Before = D;
				std::string Output = "unchanged";
				try
				{
					Output = WriteForm(D, Catalog);
					CHECK(false);
				}
				catch (const TFormError& E)
				{
					CHECK(E.GetDiagnostic().Code == TFormErrorCode::InvalidUnicode);
					CHECK(E.GetDiagnostic().Path == "/root/components/0/properties/Text");
					CHECK(E.GetDiagnostic().Expected == Expected[I]);
				}
				CHECK(D == Before);
				CHECK(Output == "unchanged");
				auto F = ReadFragment(Raw(std::filesystem::path(DCL_FIXTURES) / "writer-goldens/fragment-2.json"), Catalog);
				for (auto& P : F.Nodes.front().Properties)
					if (P.Name == "Text")
						P.Value = Invalid[I];
				const auto FragmentBefore = F;
				try
				{
					Output = WriteFragment(F, Catalog);
					CHECK(false);
				}
				catch (const TFormError& E)
				{
					CHECK(E.GetDiagnostic().Code == TFormErrorCode::InvalidUnicode);
					CHECK(E.GetDiagnostic().Expected == Expected[I]);
				}
				CHECK(F == FragmentBefore);
				CHECK(Output == "unchanged");
			}
		}

	}

	int CheckedControlsGolden()
	{
		Run("checked family canonical writer bytes",
			[]
			{
				const auto Catalog = Builtins();
				const auto Fixtures = std::filesystem::path(DCL_FIXTURES);
				const auto Expected = Raw(Fixtures / "writer-goldens/disk-examples_generated-form_MainForm.dclForm");
				const auto Input = Raw(Fixtures.parent_path().parent_path() / "examples/generated-form/MainForm.dclForm");
				const auto Document = ReadForm(Input, Catalog);
				const auto Before = Document;
				const auto Actual = WriteForm(Document, Catalog);
				const auto ParsedExpected = ReadForm(Expected, Catalog);
				const auto Common = std::min(Actual.size(), Expected.size());
				std::size_t Offset = 0;
				while (Offset < Common && Actual[Offset] == Expected[Offset])
					++Offset;
				std::printf(
					"CHECKED_WRITER_OPERANDS bytes_equal=%d normalized_equal=%d document_unchanged=%d actual_bytes=%zu expected_bytes=%zu first_difference=%zu",
					Actual == Expected, ParsedExpected == Document, Document == Before, Actual.size(), Expected.size(), Offset);
				std::fputc(10, stdout);
				if (Actual != Expected)
					for (const auto* Bytes : { &Actual, &Expected })
					{
						const auto Begin = Offset > 24 ? Offset - 24 : 0, End = std::min(Bytes->size(), Begin + 80);
						std::printf("CHECKED_WRITER_BYTES kind=%s begin=%zu end=%zu hex=", Bytes == &Actual ? "actual" : "expected", Begin, End);
						for (auto I = Begin; I < End; ++I)
							std::printf("%02x", static_cast<unsigned>(static_cast<unsigned char>((*Bytes)[I])));
						std::fputc(10, stdout);
						std::printf("CHECKED_WRITER_TEXT kind=%s begin=%zu end=%zu text=", Bytes == &Actual ? "actual" : "expected", Begin, End);
						std::fputc(34, stdout);
						for (auto I = Begin; I < End; ++I)
						{
							const auto Byte = static_cast<unsigned char>((*Bytes)[I]);
							if (Byte >= 32 && Byte < 127 && Byte != 34 && Byte != 92)
								std::fputc(Byte, stdout);
							else
							{
								std::fputc(92, stdout);
								std::printf("x%02x", static_cast<unsigned>(Byte));
							}
						}
						std::fputc(34, stdout);
						std::fputc(10, stdout);
					}
				CHECK(Actual == Expected && ParsedExpected == Document && Document == Before);
			});
		return Failures ? 1 : 0;
	}

	int Functional()
	{
		Run("named wire values and exact numbers", NamedWireValues);
		Run("writer production range canonical bytes",
			[]
			{
				const auto C = GetBuiltinFormComponents();
				const auto D = DclRangeTests::Document();
				const auto B = WriteForm(D, C->GetCatalog());
				CHECK(WriteForm(ReadForm(B, C->GetCatalog()), C->GetCatalog()) == B);
			});
		Run("writer LF diagnostics", FixtureLineEndings);
		Run("writer canonical byte goldens", Goldens);
		Run("writer Unicode validation", Unicode);
		return Failures ? 1 : 0;
	}

	int Entry()
	{
		Run("named set defaults, ordering and validation", NamedSets);
		Run("named wire values and exact numbers", NamedWireValues);
		Run("writer fixture LF-only diagnostic", FixtureLineEndings);
		Run("historical and independently authored canonical byte goldens", Goldens);
		Run("writer UTF-8 refusal", Unicode);

		return Failures ? 1 : 0;
	}
}
