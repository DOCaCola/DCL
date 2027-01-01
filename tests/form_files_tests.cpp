#include "test_support.hpp"
#include "form_file_document.hpp"
#include <dcl/form_files.hpp>
#include "../src/form_files/file_bytes.hpp"
#include <filesystem>
#include <fstream>
#include <chrono>
#include <system_error>
#include <sstream>

#ifdef _WINDOWS_
#error Headless library tests must not acquire Windows headers.
#endif

namespace DclTests::Files
{
	int Entry(int Argc, char** Argv)
	{
		using namespace Dcl;
		namespace Fs = std::filesystem;
		if (Argc != 3 || std::string_view(Argv[1]) != "io")
			return 2;
		const auto Directory = Fs::absolute(Argv[2]) / ("io-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		Fs::create_directories(Directory);
		Run("ordinary form file I/O",
			[&]
			{
				const auto Catalog = FileFixture::Catalog();
				const auto Document = FileFixture::Document();
				const auto Target = Directory / Fs::path(L"Document space \u2713 \U0001f600.dclForm");
				SaveFormFile(Target, Document, Catalog);
				CHECK(ReadFormFile(Target, Catalog) == Document);
				const auto Canonical = WriteForm(Document, Catalog);
				{
					std::ifstream Input(Target, std::ios::binary);
					std::ostringstream Actual;
					Actual << Input.rdbuf();
					CHECK(Actual.str() == Canonical);
				}
				CHECK(Canonical.ends_with('\n') && Canonical.find('\r') == std::string::npos);
				CHECK(Document.GetData().Nodes[0].Events[0].Symbol == "UncompiledDesignSymbol");
				CHECK(FileFixture::Factories == 0 && FileFixture::Accessors == 0);
				auto Changed = Document;
				Changed.GetData().Nodes[0].Name = "X";
				SaveFormFile(Target, Changed, Catalog);
				CHECK(ReadFormFile(Target, Catalog) == Changed);
				const auto Missing = Directory / "missing" / "form.dclForm";
				try
				{
					SaveFormFile(Missing, Document, Catalog);
					CHECK(false);
				}
				catch (const Detail::TFileOperationError& Error)
				{
					CHECK(Error.GetOperation() == "CreateFileW (write)" && Error.GetPath() == Missing);
					CHECK(std::string_view(Error.what()).find("CreateFileW") != std::string_view::npos);
					const auto Text = Missing.u8string();
					CHECK(std::string_view(Error.what()).find(std::string_view(reinterpret_cast<const char*>(Text.data()), Text.size())) !=
						std::string_view::npos);
				}
				TFormLimits Limit;
				Limit.InputBytes = WriteForm(Changed, Catalog).size();
				CHECK(ReadFormFile(Target, Catalog, Limit) == Changed);
				--Limit.InputBytes;
				try
				{
					ReadFormFile(Target, Catalog, Limit);
					CHECK(false);
				}
				catch (const std::length_error& Error)
				{
					const auto Utf8 = Target.u8string();
					CHECK(std::string(Error.what()) ==
						"File exceeds byte limit " + std::to_string(Limit.InputBytes) + ": " +
							std::string(reinterpret_cast<const char*>(Utf8.data()), Utf8.size()));
				}
				{
					std::ofstream Malformed(Target, std::ios::binary | std::ios::trunc);
					Malformed << "{broken";
				}
				CHECK(Throws<TFormError>(
					[&]
					{
						ReadFormFile(Target, Catalog);
					}));
				CHECK(Throws<std::system_error>(
					[&]
					{
						ReadFormFile(Missing, Catalog);
					}));
			});
		Run("opaque form files keep the explicit designer policy",
			[&]
			{
				const auto Catalog = FileFixture::Catalog();
				const auto Policy = TFormDocumentPolicy::DesignerPreserveUnknown;
				constexpr std::string_view Source = R"({"version":10,
          "root":{"class":"MissingFileRoot","name":"Missing",
          "parent":null,"properties":{ "List" : [ "a", "\u0062" ], "Empty":[ ] },
          "events":{"MissingEvent":"KeepMe"},"components":[]},
          "zOrder":{"Missing":[]}})";
				const auto Path = Directory / L"Opaque \u2713.dclForm";
				{
					std::ofstream Output(Path, std::ios::binary);
					Output << Source;
				}
				auto Document = ReadFormFile(Path, Catalog, {}, Policy);
				CHECK(Document.GetData().Nodes.front().Opaque.has_value());
				Document.GetData().Nodes.front().Name = "Renamed";
				SaveFormFile(Path, Document, Catalog, {}, Policy);
				const auto Bytes = [&]
				{
					std::ifstream Input(Path, std::ios::binary);
					std::ostringstream Out;
					Out << Input.rdbuf();
					return Out.str();
				};
				const auto Saved = Bytes();
				CHECK(Saved.find(R"("List" : [ "a", "\u0062" ])") != Saved.npos);
				CHECK(ReadFormFile(Path, Catalog, {}, Policy) == Document);
				CHECK(Throws<TFormError>(
					[&]
					{
						ReadFormFile(Path, Catalog);
					}));
				CHECK(Throws<TFormError>(
					[&]
					{
						SaveFormFile(Path, Document, Catalog);
					}));
				CHECK(Bytes() == Saved);
				CHECK(FileFixture::Factories == 0 && FileFixture::Accessors == 0);
			});
		Fs::remove_all(Directory);
		return Failures ? 1 : 0;
	}
}
