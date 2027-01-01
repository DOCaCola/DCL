#pragma once
#include <array>
#include <string_view>

namespace Dcl::Detail
{
	template<class F>
	void WriteJsonString(std::string_view Text, F&& Append)
	{
		Append("\"");
		std::size_t Start = 0;
		for (std::size_t I = 0; I < Text.size(); ++I)
		{
			const auto C = static_cast<unsigned char>(Text[I]);
			if (C >= 32 && C != '"' && C != '\\')
				continue;
			Append(Text.substr(Start, I - Start));
			Start = I + 1;
			switch (C)
			{
				case '"':
					Append("\\\"");
					break;
				case '\\':
					Append("\\\\");
					break;
				case '\b':
					Append("\\b");
					break;
				case '\f':
					Append("\\f");
					break;
				case '\n':
					Append("\\n");
					break;
				case '\r':
					Append("\\r");
					break;
				case '\t':
					Append("\\t");
					break;
				default:
				{
					constexpr char Hex[] = "0123456789abcdef";
					const std::array Escape{ '\\', 'u', '0', '0', Hex[C >> 4], Hex[C & 15] };
					Append(std::string_view(Escape.data(), Escape.size()));
					break;
				}
			}
		}
		Append(Text.substr(Start));
		Append("\"");
	}
}
