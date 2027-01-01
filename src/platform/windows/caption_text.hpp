#pragma once
#include <string>
#include <string_view>

namespace Dcl::Detail
{
	struct TParsedCaption
	{
		std::wstring Text;
		wchar_t Mnemonic = 0;
	};

	inline TParsedCaption ParseCaption(std::wstring_view Caption, bool MenuCaption = false)
	{
		if (MenuCaption)
			Caption = Caption.substr(0, Caption.find(L'\t'));
		TParsedCaption Result;
		Result.Text.reserve(Caption.size());
		for (std::size_t I = 0; I < Caption.size(); ++I)
		{
			if (Caption[I] != L'&')
				Result.Text.push_back(Caption[I]);
			else if (I + 1 < Caption.size())
			{
				if (Caption[I + 1] == L'&')
				{
					Result.Text.push_back(L'&');
					++I;
				}
				else if (!Result.Mnemonic)
					Result.Mnemonic = Caption[I + 1];
			}
		}
		return Result;
	}
}
