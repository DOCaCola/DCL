#pragma once
#include <dcl/file_dialog_data.hpp>
#include <limits>
#include <string_view>

namespace Dcl::Detail
{
	inline bool FileDialogControl(wchar_t C) noexcept
	{
		return C < 32 || C == 127;
	}

	inline void ValidateFileDialogText(std::wstring_view Text, bool Document)
	{
		if (Text.size() > (Document ? FileDialogDocumentBounds::TextUnits : static_cast<std::size_t>(std::numeric_limits<int>::max())))
			throw std::length_error("File dialog text exceeds its length bound.");
		for (std::size_t I = 0; I < Text.size(); ++I)
		{
			const auto C = Text[I];
			if (!C || C == L'\r' || C == L'\n')
				throw std::invalid_argument("File dialog text requires single-line UTF-16.");
			if (C >= 0xd800 && C <= 0xdbff)
			{
				if (++I == Text.size() || Text[I] < 0xdc00 || Text[I] > 0xdfff)
					throw std::invalid_argument("Invalid file dialog UTF-16.");
			}
			else if (C >= 0xdc00 && C <= 0xdfff)
				throw std::invalid_argument("Invalid file dialog UTF-16.");
		}
	}

	inline void ValidateFileDialogFilterCaption(std::wstring_view Value, bool Document)
	{
		ValidateFileDialogText(Value, Document);
		if (Value.empty())
			throw std::invalid_argument("File dialog filter caption must not be empty.");
	}

	inline void ValidateFileDialogPattern(std::wstring_view Value, bool Document)
	{
		ValidateFileDialogText(Value, Document);
		bool Segment = false;
		for (const auto C : Value)
		{
			if (C == L';')
			{
				if (!Segment)
					throw std::invalid_argument("File dialog pattern segments must not be empty.");
				Segment = false;
			}
			else
			{
				if (FileDialogControl(C) || std::wstring_view(L"\\/:\"<>|").find(C) != std::wstring_view::npos)
					throw std::invalid_argument("File dialog filters require filename wildcard patterns.");
				Segment = true;
			}
		}
		if (!Segment)
			throw std::invalid_argument("File dialog pattern segments must not be empty.");
	}

	inline void ValidateFileDialogFilters(const TFileDialogFilterCollection& Filters, bool Document)
	{
		if (Filters.GetCount() > (std::numeric_limits<unsigned>::max)())
			throw std::length_error("Too many file dialog filters.");
		for (const auto& F : Filters.GetValues())
		{
			ValidateFileDialogFilterCaption(F.Caption, Document);
			ValidateFileDialogPattern(F.Pattern, Document);
		}
	}

	inline void ValidateFileDialogExtension(std::wstring_view Value, bool Document)
	{
		ValidateFileDialogText(Value, Document);
		if (Value.empty())
			return;
		bool Segment = false;
		for (const auto C : Value)
		{
			if (C == L'.')
			{
				if (!Segment)
					throw std::invalid_argument("Default extension requires nonempty dotless segments.");
				Segment = false;
			}
			else
			{
				if (FileDialogControl(C) || C == L' ' || std::wstring_view(L"\\/:;*?\"<>|").find(C) != std::wstring_view::npos)
					throw std::invalid_argument("Default extension requires dotless extension text without spaces or reserved characters.");
				Segment = true;
			}
		}
		if (!Segment)
			throw std::invalid_argument("Default extension must not end in a dot.");
	}

	inline void ValidateFileDialogGuid(std::string_view Value)
	{
		if (Value.empty())
			return;
		const auto Bad = []
		{
			throw std::invalid_argument("ClientGuid requires empty or lowercase xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx (no braces).");
		};
		if (Value.size() != 36)
			Bad();
		for (std::size_t I = 0; I < Value.size(); ++I)
		{
			if (I == 8 || I == 13 || I == 18 || I == 23)
			{
				if (Value[I] != '-')
					Bad();
			}
			else if (!((Value[I] >= '0' && Value[I] <= '9') || (Value[I] >= 'a' && Value[I] <= 'f')))
				Bad();
		}
	}
}
