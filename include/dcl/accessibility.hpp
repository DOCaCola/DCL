#pragma once
#include <dcl/component.hpp>
#include <bitset>
#include <initializer_list>
#include <optional>
#include <cstdint>
#include <string>
#include <variant>

namespace Dcl
{
	struct TAutomaticAccessibleText
	{
		bool operator==(const TAutomaticAccessibleText&) const = default;
	};

	struct TExplicitAccessibleText
	{
		std::wstring Text;
		bool operator==(const TExplicitAccessibleText&) const = default;
	};

	using TAccessibleText = std::variant<TAutomaticAccessibleText, TExplicitAccessibleText>;
	enum class TAccessibleViewMembership
	{
		Content,
		Control,
		Raw
	};
	enum class TAccessibleRole
	{
		Auto,
		Window,
		Pane,
		Group,
		Text,
		Button,
		Edit,
		ComboBox,
		List,
		ListItem,
		Tree,
		TreeItem,
		Tab,
		TabItem,
		MenuBar,
		Menu,
		MenuItem,
		ToolBar,
		StatusBar,
		Separator,
		Slider,
		ProgressBar,
		Table,
		DataItem,
		Header,
		HeaderItem,
		RadioButton,
		CheckBox,
		Spinner,
		Image,
		Calendar,
		Link,
		DataGrid,
		ScrollBar
	};

	namespace Detail
	{
		struct TAccessibilityAccess;
		struct TAuthoredAccessibilityAccess;

		struct TAuthoredAccessibility
		{
			TAccessibleText Name = TAutomaticAccessibleText{};
			TAccessibleText Description = TAutomaticAccessibleText{};
			TAccessibleRole Role = TAccessibleRole::Auto;
			TAccessibleViewMembership View = TAccessibleViewMembership::Content;
			std::uint64_t Revision = 0;
		};
	}

	using TAccessiblePartId = std::uint64_t;

	struct TAccessibleReference
	{
		TComponentRef<TComponent> Owner;
		TAccessiblePartId Part = 0;
	};
	enum class TAccessiblePattern
	{
		Legacy,
		Invoke,
		Value,
		RangeValue,
		Selection,
		SelectionItem,
		ExpandCollapse,
		Toggle,
		Scroll,
		ScrollItem,
		Grid,
		GridItem,
		Table,
		TableItem,
		MultipleView,
		ItemContainer,
		VirtualizedItem,
		Count
	};

	class TAccessiblePatternSet
	{
	public:
		TAccessiblePatternSet() = default;

		TAccessiblePatternSet(std::initializer_list<TAccessiblePattern> Values)
		{
			for (const auto Value : Values)
				Add(Value);
		}

		bool Contains(TAccessiblePattern Value) const
		{
			return Bits_.test(static_cast<std::size_t>(Value));
		}

		void Add(TAccessiblePattern Value)
		{
			Bits_.set(static_cast<std::size_t>(Value));
		}

		void Remove(TAccessiblePattern Value)
		{
			Bits_.reset(static_cast<std::size_t>(Value));
		}

		bool operator==(const TAccessiblePatternSet&) const = default;

	private:
		std::bitset<static_cast<std::size_t>(TAccessiblePattern::Count)> Bits_;
	};
	enum class TAccessibleOrientation
	{
		None,
		Horizontal,
		Vertical
	};
	enum class TAccessibleExpandState
	{
		Collapsed,
		Expanded,
		PartiallyExpanded,
		Leaf
	};
	enum class TAccessibleToggleState
	{
		Off,
		On,
		Indeterminate
	};
	enum class TAccessibleTableOrder
	{
		RowMajor,
		ColumnMajor,
		Indeterminate
	};

	struct TAccessibleBounds
	{
		double X = 0, Y = 0, Width = 0, Height = 0;
		bool operator==(const TAccessibleBounds&) const = default;
	};

	struct TAccessibleRange
	{
		double Value = 0, Minimum = 0, Maximum = 0, SmallChange = 0, LargeChange = 0;
		bool ReadOnly = true;
		bool operator==(const TAccessibleRange&) const = default;
	};

	struct TAccessibleScroll
	{
		double HorizontalPercent = -1, VerticalPercent = -1, HorizontalViewSize = 100, VerticalViewSize = 100;
		bool HorizontalScrollable = false, VerticalScrollable = false;
		bool operator==(const TAccessibleScroll&) const = default;
	};

	struct TAccessibleSelectionPolicy
	{
		bool Multiple = false, Required = false;
		// A nonzero revision represents a bulk selection. Raise one invalidation, enumerating only on an explicit client query.
		std::uint64_t BulkRevision = 0;
		// Virtual peers can renew their parts without changing the selected records.
		std::uint64_t IdentityRevision = 0;
		bool operator==(const TAccessibleSelectionPolicy&) const = default;
	};

	struct TAccessibleGrid
	{
		int Rows = 0, Columns = 0;
		bool operator==(const TAccessibleGrid&) const = default;
	};

	struct TAccessibleGridItem
	{
		TAccessibleReference Container;
		int Row = 0, Column = 0, RowSpan = 1, ColumnSpan = 1;
	};

	struct TAccessibleViewId
	{
		std::int32_t Value = 0;
		bool operator==(const TAccessibleViewId&) const = default;
	};

	struct TAccessibleView
	{
		TAccessibleViewId Id;
		std::wstring Name;
		bool operator==(const TAccessibleView&) const = default;
	};

	struct TAccessibleViews
	{
		TAccessibleViewId Current;
		std::vector<TAccessibleView> Supported;
		bool operator==(const TAccessibleViews&) const = default;
	};

	// Class/part semantics. The library applies owner-part authored overrides for protocols.
	struct TAccessibleSnapshot
	{
		TAccessibleRole Role = TAccessibleRole::Pane;
		std::wstring Name, Description, Value, HelpText, ItemType, ItemStatus;
		int Level = 0, PositionInSet = 0, SizeOfSet = 0;
		std::wstring AccessKey, KeyboardShortcut, AutomationId;
		bool Enabled = false, ReadOnly = false, Visible = false, Offscreen = true;
		bool Focusable = false, Focused = false, Selected = false, HasPopup = false;
		bool Password = false;
		TAccessibleOrientation Orientation = TAccessibleOrientation::None;
		TAccessibleBounds Bounds;
		TAccessiblePatternSet Patterns;
		std::optional<TAccessibleRange> Range;
		std::optional<TAccessibleScroll> Scroll;
		std::optional<TAccessibleExpandState> Expand;
		std::optional<TAccessibleToggleState> Toggle;
		TAccessibleSelectionPolicy SelectionPolicy;
		std::optional<TAccessibleGrid> Grid;
		std::optional<TAccessibleGridItem> GridItem;
		TAccessibleTableOrder TableOrder = TAccessibleTableOrder::Indeterminate;
		std::vector<TAccessibleReference> RowHeaders, ColumnHeaders;
		std::optional<TAccessibleViews> Views;
		TAccessibleViewMembership View = TAccessibleViewMembership::Content;
	};
	enum class TAccessibleOperation
	{
		Invoke,
		SetValue,
		SetRangeValue,
		Select,
		AddToSelection,
		RemoveFromSelection,
		Expand,
		Collapse,
		Toggle,
		FocusInternal,
		Scroll,
		SetScrollPercent,
		ScrollIntoView,
		StartEdit,
		AcceptEdit,
		CancelEdit,
		SetCurrentView,
		Realize
	};
	enum class TAccessibleScrollAmount
	{
		LargeDecrement,
		SmallDecrement,
		None,
		LargeIncrement,
		SmallIncrement
	};

	struct TAccessibleScrollRequest
	{
		TAccessibleScrollAmount Horizontal = TAccessibleScrollAmount::None, Vertical = TAccessibleScrollAmount::None;
	};

	struct TAccessibleScrollPercent
	{
		double Horizontal = -1, Vertical = -1;
	};

	using TAccessibleArgument =
		std::variant<std::monostate, std::wstring, double, TAccessibleScrollRequest, TAccessibleScrollPercent, TAccessibleViewId>;

	struct TAccessibleRequest
	{
		TAccessiblePartId Part = 0;
		TAccessibleOperation Operation = TAccessibleOperation::Invoke;
		TAccessibleArgument Argument;
	};
	enum class TAccessibleChangeKind
	{
		Properties,
		State,
		Selection,
		Structure
	};

	struct TAccessibleChange
	{
		TAccessiblePartId Part = 0;
		TAccessibleChangeKind Kind = TAccessibleChangeKind::Properties;
	};

	struct TAccessibleLookup
	{
		bool Supported = false;
		std::optional<TAccessibleReference> Target;
	};
	enum class TAccessibleItemProperty
	{
		Next,
		Name,
		AutomationId,
		IsSelected,
		HasKeyboardFocus
	};

	struct TAccessibleItemQuery
	{
		TAccessibleItemProperty Property = TAccessibleItemProperty::Next;
		std::wstring_view Text;
		bool Flag = false;
	};

	class TAccessiblePeer
	{
	public:
		DCL_API virtual ~TAccessiblePeer();
		TAccessiblePeer(const TAccessiblePeer&) = delete;
		TAccessiblePeer& operator=(const TAccessiblePeer&) = delete;
		DCL_API TAccessibleSnapshot Read(TAccessiblePartId) const;
		virtual TAccessiblePatternSet GetPatterns(TAccessiblePartId) const = 0;
		virtual std::vector<TAccessibleReference> Children(TAccessiblePartId) const = 0;
		virtual std::optional<TAccessibleReference> Parent(TAccessiblePartId) const = 0;
		virtual std::vector<TAccessibleReference> Selection(TAccessiblePartId) const = 0;
		virtual void Execute(const TAccessibleRequest&) = 0;

		virtual TAccessibleLookup FocusedPart(TAccessiblePartId) const
		{
			return {};
		}

		virtual TAccessibleLookup FindItem(TAccessiblePartId, std::optional<TAccessiblePartId>, const TAccessibleItemQuery&) const
		{
			return {};
		}

		virtual TAccessibleLookup GridCell(TAccessiblePartId, int, int) const
		{
			return {};
		}

	protected:
		virtual TAccessibleSnapshot ReadState(TAccessiblePartId) const = 0;
		DCL_API explicit TAccessiblePeer(TComponent& Owner);
		DCL_API TAccessiblePartId NewPartId();
		DCL_API void PublishChanges(std::span<const TAccessibleChange>);

	private:
		friend struct Detail::TAccessibilityAccess;
		struct TState;
		std::unique_ptr<TState> State_;
	};

}
