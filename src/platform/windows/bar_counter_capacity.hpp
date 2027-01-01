#pragma once
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace Dcl::Detail
{
	struct TBarCounterCapacity
	{
		std::uint64_t Generation, Meaning;
		bool Toolbar, Native, Track;
		std::uint64_t CommandMeaning = 0;

		static void Require(std::uint64_t Value, unsigned Work, unsigned Terminal)
		{
			if (Value > std::numeric_limits<std::uint64_t>::max() - Work - Terminal)
				throw std::overflow_error("Bar counter capacity exhausted.");
		}

		void Ordinary(unsigned Content, unsigned Semantic) const
		{
			Require(Generation, Content, Native ? 1u : 0u);
			Require(Meaning, Semantic, (Native ? 1u : 0u) + (Track ? 1u : 0u));
			Require(CommandMeaning, Semantic, Native ? 1u : 0u);
		}

		void Ordinary(unsigned Count) const
		{
			Ordinary(Count, Count);
		}

		void Content(unsigned Count) const
		{
			Ordinary(Count, 0);
		}

		void Creation(unsigned Count) const
		{
			Require(Generation, Count, 1);
			Require(Meaning, Count, 1 + (Track ? 1u : 0u));
			Require(CommandMeaning, Count, 1);
		}

		void Release() const
		{
			Require(Generation, 1, 0);
			Require(Meaning, 1, Track ? 1u : 0u);
			Require(CommandMeaning, 1, 0);
		}

		void EnterTrack() const
		{
			Require(Generation, 0, Native ? 1u : 0u);
			Require(Meaning, 1, (Native ? 1u : 0u) + 1);
			Require(CommandMeaning, 0, Native ? 1u : 0u);
		}

		void ExitTrack() const
		{
			Require(Generation, 0, Native ? 1u : 0u);
			Require(Meaning, 1, Native ? 1u : 0u);
			Require(CommandMeaning, 0, Native ? 1u : 0u);
		}
	};
}
