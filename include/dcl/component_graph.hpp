#pragma once
#include <dcl/metadata.hpp>
#include <algorithm>
#include <stdexcept>

namespace Dcl
{
	struct TComponentGraphReference
	{
		std::string_view Name;
		std::optional<std::string_view> Target;
	};

	struct TComponentGraphEvent
	{
		std::string_view Name, Symbol;
	};

	struct TComponentGraphNode : public TComponentClassAvailability
	{
		std::optional<std::string_view> Owner;
		std::span<const std::string_view> Children;
		std::span<const TPropertyAssignment> Values;
		std::span<const TComponentGraphReference> References;
		std::span<const TComponentGraphEvent> Events;
		bool HasParent = false;
		std::optional<std::string_view> Parent;
		std::span<const std::string_view> VisualChildren;

		const TPropertyValue& GetValue(std::string_view Name, std::string_view Rule) const
		{
			(void)RequireClass(Rule);
			for (const auto& V : Values)
				if (V.Name == Name)
					return V.Value;
			throw std::invalid_argument("Graph property is unavailable.");
		}

		std::optional<std::string_view> GetReference(std::string_view Name, std::string_view Rule) const
		{
			(void)RequireClass(Rule);
			for (const auto& R : References)
				if (R.Name == Name)
					return R.Target;
			throw std::invalid_argument("Graph reference is unavailable.");
		}
	};

	struct TComponentGraphIndex
	{
		std::string_view Id;
		std::size_t Node;
	};

	struct TComponentGraphView
	{
		std::optional<std::string_view> Root;
		std::span<const TComponentGraphNode> Nodes;
		std::span<const TComponentGraphIndex> Index;
		void* UnresolvedReceiver = nullptr;
		void (*Unresolved)(void*, std::string_view, std::string_view, std::string_view) = nullptr;

		void Defer(const TComponentClassAvailability& Node, std::string_view Rule) const
		{
			if (!Unresolved)
				throw TComponentGraphUnavailable(Node.Id, Node.GetClassNameUtf8(), Rule);
			Unresolved(UnresolvedReceiver, Node.Id, Node.GetClassNameUtf8(), Rule);
		}

		template<class F>
		void CheckRule(F&& Check) const
		{
			try
			{
				Check();
			}
			catch (const TComponentGraphUnavailable& Missing)
			{
				if (!Unresolved)
					throw;
				Unresolved(UnresolvedReceiver, Missing.GetId(), Missing.GetClassNameUtf8(), Missing.GetRule());
			}
		}

		const TComponentGraphNode& Find(std::string_view Id) const
		{
			const auto At = std::lower_bound(Index.begin(), Index.end(), Id,
				[](const auto& E, std::string_view V)
				{
					return E.Id < V;
				});
			if (At == Index.end() || At->Id != Id)
				throw std::invalid_argument("Graph component is unavailable.");
			return Nodes[At->Node];
		}
	};
	enum class TComponentGraphErrorKind
	{
		Ownership,
		Property,
		Reference,
		Event
	};

	class TComponentGraphError : public std::invalid_argument
	{
	public:
		TComponentGraphError(TComponentGraphErrorKind Kind, std::string_view Id, std::string_view Field, const char* Expected)
			: std::invalid_argument(Expected)
			, Kind_(Kind)
			, Id_(Id)
			, Field_(Field)
		{
		}

		TComponentGraphErrorKind GetKind() const noexcept
		{
			return Kind_;
		}

		std::string_view GetId() const noexcept
		{
			return Id_;
		}

		std::string_view GetField() const noexcept
		{
			return Field_;
		}

	private:
		TComponentGraphErrorKind Kind_;
		std::string Id_, Field_;
	};
}
