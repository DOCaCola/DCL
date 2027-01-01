#pragma once
#include <dcl/windows_widgets.hpp>
#include <algorithm>
#include <cwctype>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace Dcl
{
	class TWinControl;
}

namespace Dcl::Detail
{
	class TMaskPattern;
	void InstallInplaceMask(TWinControl&, HWND, const TMaskPattern&);

	class TMaskPattern
	{
		enum class TCase
		{
			Unchanged,
			Upper,
			Lower
		};

		struct TSlot
		{
			wchar_t Symbol;
			TCase LetterCase;
			bool Literal, Required;
		};

		std::vector<TSlot> Slots_;
		wchar_t Prompt_ = L'_';
		bool SaveLiterals_ = true;
		bool TrimLeading_ = false;

	public:
		explicit TMaskPattern(std::wstring_view Pattern)
		{
			std::size_t Suffix = 0;
			for (; Suffix < Pattern.size(); ++Suffix)
			{
				if (Pattern[Suffix] == L'\\' && Suffix + 1 < Pattern.size())
				{
					++Suffix;
					continue;
				}
				if (Pattern[Suffix] == L';')
					break;
			}
			if (Suffix < Pattern.size())
			{
				auto Options = Pattern.substr(Suffix + 1);
				Pattern = Pattern.substr(0, Suffix);
				const auto Sep = Options.find(L';');
				auto Store = Options.substr(0, Sep);
				if (!Store.empty() && Store != L"0" && Store != L"1")
					throw std::invalid_argument("Mask literal option must be zero or one.");
				SaveLiterals_ = Store != L"0";
				if (Sep != Options.npos)
				{
					const auto Prompt = Options.substr(Sep + 1);
					if (Prompt.size() > 1)
						throw std::invalid_argument("Mask prompt must be one character.");
					if (!Prompt.empty())
						Prompt_ = Prompt[0];
				}
			}
			TCase LetterCase = TCase::Unchanged;
			for (std::size_t I = 0; I < Pattern.size(); ++I)
			{
				const auto C = Pattern[I];
				if (C == L'<' && I + 1 < Pattern.size() && Pattern[I + 1] == L'>')
				{
					LetterCase = TCase::Unchanged;
					++I;
					continue;
				}
				if (C == L'<')
				{
					LetterCase = TCase::Lower;
					continue;
				}
				if (C == L'>')
				{
					LetterCase = TCase::Upper;
					continue;
				}
				if (C == L'!')
				{
					TrimLeading_ = true;
					continue;
				}
				if (C == L'\\')
				{
					if (++I == Pattern.size())
						throw std::invalid_argument("Missing literal after mask escape.");
					Slots_.push_back({ Pattern[I], LetterCase, true, false });
					continue;
				}
				if (C == L'/' || C == L':')
				{
					wchar_t Separator[16]{};
					if (!GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, C == L'/' ? LOCALE_SDATE : LOCALE_STIME, Separator, 16))
						throw std::runtime_error("Cannot read locale mask separator.");
					for (const auto S : std::wstring_view(Separator))
						Slots_.push_back({ S, LetterCase, true, false });
					continue;
				}
				constexpr std::wstring_view Required = L"0LAC", Optional = L"9#lac";
				const bool Needed = Required.find(C) != Required.npos;
				Slots_.push_back({ C, LetterCase, !Needed && Optional.find(C) == Optional.npos, Needed });
			}
		}

		wchar_t Prompt() const noexcept
		{
			return Prompt_;
		}

		std::wstring Format(std::wstring_view Source) const
		{
			if (Empty())
				return std::wstring(Source);
			auto Text = Display(Prompt_);
			std::size_t Offset = 0;
			if (TrimLeading_ && !SaveLiterals_)
			{
				const auto Capacity = static_cast<std::size_t>(std::ranges::count_if(Slots_,
					[](const TSlot& S)
					{
						return !S.Literal;
					}));
				for (auto Filled = Source.size(); Filled < Capacity; ++Filled)
					Offset = Position(Offset) + 1;
			}
			if (!Insert(Text, Offset, Source, Prompt_, SaveLiterals_))
				throw std::invalid_argument("Text does not match the edit mask.");
			return Text;
		}

		bool AcceptDisplay(std::wstring_view Text) const
		{
			if (Text.size() != Slots_.size())
				return false;
			auto Check = Display(Prompt_);
			std::size_t Offset = 0;
			return Insert(Check, Offset, Text, Prompt_) && Check == Text;
		}

		std::wstring Value(std::wstring_view Text) const
		{
			std::wstring Result;
			for (std::size_t I = 0; I < Text.size(); ++I)
				if (SaveLiterals_ || !Slots_[I].Literal)
					Result += Text[I];
			if (!SaveLiterals_ && TrimLeading_)
			{
				auto First = Result.find_first_not_of(Prompt_);
				Result.erase(0, First);
			}
			else if (!SaveLiterals_)
			{
				auto Last = Result.find_last_not_of(Prompt_);
				Result.resize(Last == Result.npos ? 0 : Last + 1);
			}
			return Result;
		}

		std::size_t Length() const noexcept
		{
			return Slots_.size();
		}

		bool Empty() const noexcept
		{
			return Slots_.empty();
		}

		std::wstring Display(wchar_t Prompt) const
		{
			std::wstring Text;
			Text.reserve(Slots_.size());
			for (const auto& Slot : Slots_)
				Text += Slot.Literal ? Slot.Symbol : Prompt;
			return Text;
		}

		bool Complete(std::wstring_view Text, wchar_t Prompt) const
		{
			for (std::size_t I = 0; I < Slots_.size(); ++I)
				if (Slots_[I].Required && (I >= Text.size() || Text[I] == Prompt))
					return false;
			return true;
		}

		void Clear(std::wstring& Text, std::size_t First, std::size_t Last, wchar_t Prompt) const
		{
			for (std::size_t I = First; I < (std::min)(Last, Slots_.size()); ++I)
				if (!Slots_[I].Literal)
					Text[I] = Prompt;
		}

		std::size_t Position(std::size_t Offset, bool Backward = false) const
		{
			if (Backward)
			{
				while (Offset && Slots_[Offset - 1].Literal)
					--Offset;
				return Offset ? Offset - 1 : 0;
			}
			while (Offset < Slots_.size() && Slots_[Offset].Literal)
				++Offset;
			return Offset;
		}

		bool Insert(std::wstring& Text, std::size_t& Index, std::wstring_view Input, wchar_t Prompt, bool WithLiterals = true,
			TEditCharCase InputCase = TEditCharCase::Normal) const
		{
			for (const auto C : Input)
			{
				if (WithLiterals && Index < Slots_.size() && Slots_[Index].Literal && Slots_[Index].Symbol == C)
				{
					++Index;
					continue;
				}
				Index = Position(Index);
				if (Index == Slots_.size())
					return false;
				const auto& Slot = Slots_[Index];
				WORD Type = 0;
				GetStringTypeW(CT_CTYPE1, &C, 1, &Type);
				bool Valid;
				switch (Slot.Symbol)
				{
					case L'0':
					case L'9':
						Valid = (Type & C1_DIGIT) != 0;
						break;
					case L'#':
						Valid = (Type & C1_DIGIT) || C == L'+' || C == L'-';
						break;
					case L'L':
					case L'l':
						Valid = (Type & C1_ALPHA) != 0;
						break;
					case L'A':
					case L'a':
						Valid = (Type & (C1_ALPHA | C1_DIGIT)) != 0;
						break;
					default:
						Valid = C >= L' ';
						break;
				}
				if (C == Prompt || (!Slot.Required && C == L' '))
					Text[Index++] = Prompt;
				else if (!Valid)
				{
					auto Next = Index;
					while (Next < Slots_.size() && !Slots_[Next].Literal)
						++Next;
					if (!WithLiterals || Next == Slots_.size() || Slots_[Next].Symbol != C)
						return false;
					Index = Next + 1;
				}
				else
				{
					auto Letter = C;
					if (Slot.LetterCase == TCase::Upper || (Slot.LetterCase == TCase::Unchanged && InputCase == TEditCharCase::UpperCase))
						CharUpperBuffW(&Letter, 1);
					if (Slot.LetterCase == TCase::Lower || (Slot.LetterCase == TCase::Unchanged && InputCase == TEditCharCase::LowerCase))
						CharLowerBuffW(&Letter, 1);
					Text[Index++] = Letter;
				}
			}
			return true;
		}
	};
} // namespace Dcl::Detail
