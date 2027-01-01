// Build-time generator of the Gallery page index. It reads a page form, its linked frames and data modules, and the forms of the
// samples it opens, and writes the page's search terms, tags and Example source as constant data. The Gallery itself carries no
// class metadata for search.
#include "../../designer/app/stock_toolbox.hpp"
#include "../../src/platform/windows/utf_conversion.hpp"
#include <dcl/form_components.hpp>
#include <nlohmann_json/json.hpp>
#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using Dcl::Detail::Wide;
	using Dcl::Detail::Utf8;
	using TJson = nlohmann::ordered_json;

	// Source pieces stay well below the compiler's limit for one concatenated string literal.
	constexpr std::size_t PieceSize = 8000;
	constexpr std::size_t LiteralSize = 1000;

	struct TIndex
	{
		std::vector<std::wstring> Terms, Tags;
		std::string FormSource;
		std::set<std::filesystem::path> LinkedFrames;
	};

	std::string ReadFile(const std::filesystem::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
			throw std::runtime_error("Cannot read " + path.string());
		std::ostringstream text;
		text << file.rdbuf();
		return text.str();
	}

	const TJson& Child(const TJson& owner, std::string_view name)
	{
		for (const auto& child : owner.at("components"))
			if (child.at("name").get_ref<const std::string&>() == name)
				return child;
		throw std::logic_error("Missing Gallery template component: " + std::string(name));
	}

	void IndexControl(TIndex& index, const TJson& node, const Dcl::TFormComponentSet& types, const std::filesystem::path& formDirectory,
		const std::filesystem::path& directory)
	{
		const auto& type = node.at("class").get_ref<const std::string&>();
		const auto stock = DclDesigner::Toolbox::StockComponents();
		const auto item = std::ranges::find(stock, type, &DclDesigner::TComponentPresentation::ClassName);
		if (item != stock.end())
		{
			index.Terms.emplace_back(Wide(type));
			index.Terms.emplace_back(item->DisplayName);
			index.Terms.insert(index.Terms.end(), item->Keywords.begin(), item->Keywords.end());
			index.Tags.insert(index.Tags.end(), item->Tags.begin(), item->Tags.end());
			const auto caps = types.FindClass(type)->Type->GetVisualCapabilities();
			if (item->TrayItem && !caps.Visual)
				index.Tags.emplace_back(L"Nonvisual");
			if (caps.AcceptsChildren)
				index.Tags.emplace_back(L"Container");
		}
		if (node.contains("frame"))
		{
			const auto path = (directory / node.at("frame").get<std::string>()).lexically_normal();
			if (index.LinkedFrames.insert(path).second)
			{
				const auto frame = TJson::parse(ReadFile(formDirectory / path));
				index.FormSource += "\n\n" + path.generic_string() + "\n" + frame.dump(2);
				IndexControl(index, frame.at("root"), types, formDirectory, path.parent_path());
			}
		}
		if (node.contains("components"))
			for (const auto& child : node.at("components"))
				IndexControl(index, child, types, formDirectory, directory);
	}

	// The Gallery compiles as UTF-8, so text stays readable and only quotes, backslashes and control characters are escaped.
	std::string Literal(std::string_view text)
	{
		std::string literal = "\"";
		for (const char byte : text)
		{
			if (byte == '\\' || byte == '"')
				literal += { '\\', byte };
			else if (byte == '\n')
				literal += "\\n";
			else if (static_cast<unsigned char>(byte) < 0x20 || byte == 0x7F)
				literal += std::format("\\{:03o}\"\"", static_cast<unsigned char>(byte)); // the literal break ends the escape
			else
				literal += byte;
		}
		return literal + "\"";
	}

	std::string WideLiteral(std::wstring_view text)
	{
		return "L" + Literal(Utf8(text));
	}

	// Moves a split point back to the start of a UTF-8 sequence.
	std::size_t CharacterBoundary(std::string_view text, std::size_t at)
	{
		while (at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80)
			--at;
		return at;
	}

	std::string WideArray(std::string_view name, const std::vector<std::wstring>& values)
	{
		std::string text = std::format("\t\tinline constexpr std::array<std::wstring_view, {}> {}{{\n", values.size(), name);
		for (const auto& value : values)
			text += "\t\t\t" + WideLiteral(value) + ",\n";
		return text + "\t\t};\n";
	}

	// Each piece is a run of adjacent literals, one per source line, with long lines split further.
	std::string SourceArray(std::string_view source)
	{
		std::vector<std::string_view> pieces;
		for (std::size_t at = 0; at < source.size();)
		{
			const auto end = CharacterBoundary(source, std::min(at + PieceSize, source.size()));
			pieces.push_back(source.substr(at, end - at));
			at = end;
		}
		std::string text = std::format("\t\tinline constexpr std::array<std::string_view, {}> FormSource{{\n", pieces.size());
		for (auto piece : pieces)
		{
			std::string separator = "\t\t\t";
			while (!piece.empty())
			{
				const auto lineSize = std::min(piece.find('\n'), piece.size() - 1) + 1;
				const auto size = CharacterBoundary(piece, std::min(lineSize, LiteralSize));
				text += separator + Literal(piece.substr(0, size));
				separator = "\n\t\t\t";
				piece.remove_prefix(size);
			}
			text += ",\n";
		}
		return text + "\t\t};\n";
	}

	std::string PageHeader(const std::filesystem::path& formPath, std::wstring_view category, std::span<const std::string_view> samples)
	{
		const auto form = TJson::parse(ReadFile(formPath));
		const auto& root = form.at("root");
		const auto name = root.at("name").get<std::string>();
		const auto title = Wide(Child(root, "Title").at("properties").at("Caption").get<std::string>());
		const auto description = Wide(Child(root, "Description").at("properties").at("Caption").get<std::string>());
		TIndex index;
		index.Terms = { title, description };
		if (!category.empty())
			index.Terms.emplace_back(category);
		const auto& example = Child(Child(root, "Views"), "Example");
		index.FormSource = example.dump(2);
		const auto types = Dcl::CreateFullFormComponentSet();
		for (const auto& control : Child(example, "Demo").at("components"))
			IndexControl(index, control, *types, formPath.parent_path(), {});
		if (form.contains("modules"))
		{
			index.FormSource = "\"modules\": " + form.at("modules").dump(2) + "\n\n" + index.FormSource;
			for (const auto& path : form.at("modules"))
			{
				const auto file = path.get<std::string>();
				const auto document = TJson::parse(ReadFile(formPath.parent_path() / file));
				index.FormSource += "\n\n" + file + "\n" + document.dump(2);
				IndexControl(index, document.at("root"), *types, formPath.parent_path(), {});
			}
		}
		for (const std::filesystem::path sample : samples)
			IndexControl(index, TJson::parse(ReadFile(sample)).at("root"), *types, sample.parent_path(), {});
		std::ranges::sort(index.Tags);
		index.Tags.erase(std::unique(index.Tags.begin(), index.Tags.end()), index.Tags.end());

		std::string text = "// Generated by dcl_gallery_page_index from " + formPath.filename().string() + ". Do not edit.\n";
		text += "#pragma once\n#include \"page_index.hpp\"\n\nnamespace Gallery::PageIndex\n{\n";
		text += "\tnamespace " + name + "Data\n\t{\n";
		text += WideArray("Terms", index.Terms) + WideArray("Tags", index.Tags) + SourceArray(index.FormSource);
		text += "\t}\n\n";
		text += std::format("\tinline constexpr TPageIndex {0}{{ {1}, {2}, {3}, \"{0}\", {0}Data::Terms, {0}Data::Tags, {0}Data::FormSource }};\n",
			name, WideLiteral(category), WideLiteral(title), WideLiteral(description));
		return text + "}\n";
	}
}

int main(int argc, char** argv)
{
	try
	{
		const std::vector<std::string_view> args(argv + 1, argv + argc);
		if (args.size() < 6 || args[0] != "--form" || args[2] != "--category" || args[4] != "--output" || (args.size() > 6 && args[6] != "--samples"))
		{
			std::cerr << "usage: dcl_gallery_page_index --form <page.dclForm> --category <utf-8 text> --output <header> [--samples <form>...]\n";
			return 2;
		}
		const auto header = PageHeader(std::filesystem::path(args[1]), Wide(args[3]), std::span(args).subspan(std::min<std::size_t>(args.size(), 7)));
		std::ofstream output(std::filesystem::path(args[5]), std::ios::binary);
		output << header;
		if (!output)
			throw std::runtime_error("Cannot write " + std::string(args[5]));
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "dcl_gallery_page_index: " << error.what() << '\n';
		return 1;
	}
}
