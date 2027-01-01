#pragma once

#include "test_support.hpp"
#include <windows.h>
#include <array>
#include <optional>
#include <system_error>

namespace DclTests
{

	using TKeyboardTable = std::array<BYTE, 256>;
	inline constexpr std::array ModifierKeys{ VK_CONTROL, VK_LCONTROL, VK_RCONTROL, VK_SHIFT, VK_LSHIFT, VK_RSHIFT, VK_MENU, VK_LMENU, VK_RMENU };
	using TModifierBits = std::array<BYTE, ModifierKeys.size()>;

	inline TKeyboardTable ReadKeyboardTable()
	{
		TKeyboardTable Table{};
		if (!GetKeyboardState(Table.data()))
			throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "GetKeyboardState");
		return Table;
	}

	inline TModifierBits ModifierBits(const TKeyboardTable& Table) noexcept
	{
		TModifierBits Bits{};
		for (std::size_t I = 0; I < Bits.size(); ++I)
			Bits[I] = Table[ModifierKeys[I]] & 0x80;
		return Bits;
	}

	class TScopedKeyboardState
	{
	public:
		TScopedKeyboardState() = default;
		TScopedKeyboardState(const TScopedKeyboardState&) = delete;
		TScopedKeyboardState& operator=(const TScopedKeyboardState&) = delete;

		~TScopedKeyboardState()
		{
			Restore();
		}

		bool Active() const noexcept
		{
			return Saved.has_value();
		}

		void Set(TKeyboardTable Table)
		{
			const auto Before = ReadKeyboardTable();
			if (!Saved)
				Saved = Before;
			for (std::size_t I = 0; I < Table.size(); ++I)
				Table[I] = static_cast<BYTE>((Table[I] & 0xfe) | (Before[I] & 1));
			if (!SetKeyboardState(Table.data()))
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "SetKeyboardState");
		}

		void Restore() noexcept
		{
			if (!Saved)
				return;
			const bool Restored = SetKeyboardState(Saved->data()) != FALSE;
			CHECK(Restored);
			Saved.reset();
		}

	private:
		std::optional<TKeyboardTable> Saved;
	};

} // namespace DclTests
