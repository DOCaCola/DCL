#pragma once
#include <algorithm>
#include <stdexcept>
#include <string_view>

namespace Dcl::Detail
{
	inline void ValidateCppTypeName(std::string_view Name)
	{
		const auto Identifier = [](std::string_view Value)
		{
			const auto Letter = [](char C)
			{
				return (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || C == '_';
			};
			return !Value.empty() && Letter(Value.front()) &&
				std::all_of(Value.begin() + 1, Value.end(),
					[&](char C)
					{
						return Letter(C) || (C >= '0' && C <= '9');
					});
		};
		if (Name.starts_with("::"))
			Name.remove_prefix(2);
		for (;;)
		{
			const auto Split = Name.find("::");
			if (!Identifier(Name.substr(0, Split)))
				throw std::invalid_argument("C++ type requires qualified identifiers.");
			if (Split == Name.npos)
				break;
			Name.remove_prefix(Split + 2);
		}
	}

	inline void ValidateCppHeader(std::string_view Header)
	{
		if (Header.empty() || Header.front() == '/' ||
			!std::all_of(Header.begin(), Header.end(),
				[](char C)
				{
					return (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9') || C == '_' || C == '-' || C == '.' || C == '/';
				}))
			throw std::invalid_argument("C++ header requires a relative include path.");
		for (;;)
		{
			const auto Split = Header.find('/');
			const auto Part = Header.substr(0, Split);
			if (Part.empty() || Part == "." || Part == "..")
				throw std::invalid_argument("C++ header contains an invalid path segment.");
			if (Split == Header.npos)
				break;
			Header.remove_prefix(Split + 1);
		}
	}
}
