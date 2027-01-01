#include <dcl/windows_property_grid.hpp>
#include <dcl/form_components.hpp>
#include "accessibility_native_property_grid.hpp"
#include <algorithm>
#include <climits>
#include <cmath>
#include <ranges>
#include <system_error>
#include <windowsx.h>
#include <commctrl.h>

namespace Dcl
{
	namespace
	{
		constexpr UINT_PTR GridEditorSubclass = 0xDC8;

		bool GridChoice(TPropertyEditorKind Kind)
		{
			return Kind == TPropertyEditorKind::Choice || Kind == TPropertyEditorKind::Reference;
		}

		bool GridSameEditorRow(const TPropertyGridRow& Old, const TPropertyGridRow& Next)
		{
			return !Next.ReadOnly && Next.Editor == Old.Editor && Next.Value == Old.Value && Next.ChoiceToken == Old.ChoiceToken &&
				Next.Presentation == Old.Presentation && Next.Buttons == Old.Buttons && Next.Min == Old.Min && Next.Max == Old.Max &&
				Next.Step == Old.Step && Next.ChoicePreviews == Old.ChoicePreviews && Next.Mixed == Old.Mixed && Next.Choices == Old.Choices &&
				Next.DialogValue == Old.DialogValue && Next.CivilLimits == Old.CivilLimits && Next.Path == Old.Path;
		}

		void GridRequire(bool Value, const char* Operation)
		{
			if (!Value)
				throw std::system_error(GetLastError(), std::system_category(), Operation);
		}

		void GridText(std::wstring_view Text)
		{
			TControl::ValidateCaption(Text);
		}

		void ValidateGridChoices(std::span<const TMetadataChoice> Choices)
		{
			std::unordered_set<std::wstring_view> Tokens;
			Tokens.reserve(Choices.size());
			for (const auto& Choice : Choices)
			{
				GridText(Choice.Label);
				GridText(Choice.Token);
				if (Choice.Label.empty())
					throw std::invalid_argument("Choice label is empty.");
				if (!Tokens.insert(Choice.Token).second)
					throw std::invalid_argument("Duplicate grid choice token.");
			}
		}

		int GridCoordinate(std::int64_t Value, LONG Width)
		{
			return static_cast<int>(std::clamp<std::int64_t>(Value, 0, Width));
		}

		// Category rows are created by the grid; application keys cannot use the prefix.
		constexpr std::string_view GridCategoryPrefix = "category:";

		bool GridCategoryRow(const TPropertyGridRow& Row)
		{
			return Row.Key.starts_with(GridCategoryPrefix);
		}

		bool GridNameBefore(const TPropertyGridRow& A, const TPropertyGridRow& B)
		{
			const auto Order =
				CompareStringOrdinal(A.Name.data(), static_cast<int>(A.Name.size()), B.Name.data(), static_cast<int>(B.Name.size()), TRUE);
			return Order == CSTR_LESS_THAN;
		}

		// Sorts the top-level rows and the member rows below each parent by name. The
		// categorized order adds one collapsible row per category, sorted by name, and
		// moves each top-level row below its category.
		std::vector<TPropertyGridRow> GridArrangedRows(std::vector<TPropertyGridRow> Rows, TPropertySort Sort)
		{
			if (Sort == TPropertySort::Unsorted)
				return Rows;
			std::vector<TPropertyGridRow> TopLevel(0);
			std::vector<TPropertyGridRow> Members(0);
			for (auto& Row : Rows)
			{
				if (Row.Parent.empty())
					TopLevel.push_back(std::move(Row));
				else
					Members.push_back(std::move(Row));
			}
			std::ranges::stable_sort(TopLevel, GridNameBefore);
			std::ranges::stable_sort(Members, GridNameBefore);
			std::vector<TPropertyGridRow> Result(0);
			Result.reserve(Rows.size() + TopLevel.size());
			if (Sort == TPropertySort::Categorized)
			{
				for (auto& Row : TopLevel)
				{
					const std::wstring_view Name = Row.Category.empty() ? L"Misc" : std::wstring_view(Row.Category);
					Row.Parent = std::string(GridCategoryPrefix) + Detail::Utf8(Name);
					const auto Known = std::ranges::find(Result, Row.Parent, &TPropertyGridRow::Key);
					if (Known != Result.end())
					{
						if (Row.CategoryImageIndex != -1)
						{
							if (Known->ImageIndex != -1 && Known->ImageIndex != Row.CategoryImageIndex)
								throw std::invalid_argument("Inconsistent property grid category images.");
							Known->ImageIndex = Row.CategoryImageIndex;
						}
						continue;
					}
					TPropertyGridRow Category;
					Category.ImageIndex = Row.CategoryImageIndex;
					Category.Key = Row.Parent;
					Category.Name = Name;
					Category.Editor = TPropertyEditorKind::Parent;
					Category.ReadOnly = true;
					Result.push_back(std::move(Category));
				}
				std::ranges::stable_sort(Result, GridNameBefore);
			}
			for (auto& Row : TopLevel)
				Result.push_back(std::move(Row));
			for (auto& Row : Members)
				Result.push_back(std::move(Row));
			return Result;
		}

		// Each comma-separated alternative contains required words and !exclusions.
		bool GridNameMatches(std::wstring_view Name, std::wstring_view Filter)
		{
			for (const auto Alternative : Filter | std::views::split(L','))
			{
				bool Found = false;
				for (const auto Term : Alternative | std::views::split(L' '))
				{
					std::wstring_view Word(Term.begin(), Term.end());
					if (Word.empty())
						continue;
					const bool Exclude = Word.front() == L'!';
					if (Exclude)
						Word.remove_prefix(1);
					if (Word.empty())
						continue;
					const bool Present = FindStringOrdinal(FIND_FROMSTART, Name.data(), static_cast<int>(Name.size()), Word.data(),
											 static_cast<int>(Word.size()), TRUE) >= 0;
					Found = Present != Exclude;
					if (!Found)
						break;
				}
				if (Found)
					return true;
			}
			return false;
		}

		template<class TIndex>
		std::vector<unsigned char> GridMatches(const std::vector<TPropertyGridRow>& Rows, const TIndex& Index, std::wstring_view Filter)
		{
			if (Filter.empty())
				return {};
			std::vector<unsigned char> Included(Rows.size());
			for (std::size_t I = 0; I < Rows.size(); ++I)
			{
				if (GridCategoryRow(Rows[I]) || !GridNameMatches(Rows[I].Name, Filter))
					continue;
				for (auto N = I; !Included[N]; N = Index.at(Rows[N].Parent))
				{
					Included[N] = 1;
					if (Rows[N].Parent.empty())
						break;
				}
			}
			return Included;
		}

		template<class TIndex, class TExpanded>
		void GridVisible(std::vector<std::size_t>& Visible, const std::vector<TPropertyGridRow>& Rows, const TIndex& Index,
			std::span<const unsigned char> Included, TExpanded Expanded)
		{
			Visible.reserve(Rows.size());
			const auto End = Rows.size();
			std::vector<std::size_t> First(End + 1, End), Next(End, End), Pending(0);
			Pending.reserve(End);
			for (auto I = End; I; --I)
			{
				const auto N = I - 1;
				if (!Included.empty() && !Included[N])
					continue;
				const auto Parent = Rows[N].Parent.empty() ? End : Index.at(Rows[N].Parent);
				Next[N] = First[Parent];
				First[Parent] = N;
			}
			auto I = First[End];
			while (I != End)
			{
				Visible.push_back(I);
				if (Rows[I].IsExpandable() && Expanded(I) && First[I] != End)
				{
					if (Next[I] != End)
						Pending.push_back(Next[I]);
					I = First[I];
				}
				else if (Next[I] != End)
					I = Next[I];
				else if (!Pending.empty())
				{
					I = Pending.back();
					Pending.pop_back();
				}
				else
					I = End;
			}
		}
	}

	namespace Detail
	{
		struct TGridBinding;

		struct TPreparedGridRows
		{
			std::vector<std::size_t> Supplied;

			void RememberOrder(std::span<const TPropertyGridRow> Input)
			{
				Supplied.reserve(Input.size());
				for (const auto& Row : Input)
					Supplied.push_back(Members->Keys.at(Row.Key));
			}

			std::vector<unsigned char> Included;
			std::vector<TPropertyGridRow> Rows;
			std::vector<std::size_t> Visible;
			std::string Selected;
			std::wstring DiscardMessage;
			std::optional<std::uint64_t> BindingSerial;
			int ScrollOffset = 0;
			bool Discard = false, Close = false, ClearError = false;
			std::shared_ptr<const TPropertyGridAccessibleMembers> Members;
		};

		struct TPropertyGridAccess
		{
			static void Attach(TWinControl& Editor, TPropertyGrid& Grid)
			{
				Editor.SetParentCore(&Grid, TControl::TParentRelation::Intrinsic);
			}

			static void Hide(TWinControl& C) noexcept
			{
				C.Visible_ = false;
			}

			static auto Session(TWinControl& C)
			{
				return C.Session_;
			}

			static bool Current(TWinControl& C, HWND Window, UINT M, WPARAM W, LPARAM L)
			{
				return C.GetHandle() == Window && TCollectionAccess::InputActive(C) && !TWidgetAccess::DispatchStale(*C.Session_, Window, M, W, L);
			}
		};

		struct TPropertyGridState
		{
			std::wstring NameFilter;
			std::vector<unsigned char> Included;
			std::unordered_set<std::string> SavedCollapsed;
			std::string SavedSelection;
			int SavedScroll = 0;

			struct TEditors
			{
				TComponentPtr<TTextEdit> Text;
				TComponentPtr<TGridPickEdit> Choice;
				TComponentPtr<TButton> Dialog;
			};

			std::unique_ptr<TEditors> Editors;
			TComponentRef<TComponent> Target;
			std::uint64_t BindingSerial = 0;
			bool BindingPending = false;
			std::shared_ptr<TGridBinding> Binding;
			std::shared_ptr<TGridEditLease> EditLease;
			TComponentRef<TComponent> ChoicesReceiver;
			TPropertyGridChoicesAccess::TSource ChoicesSource = nullptr;
			std::vector<TMetadataChoice> EditingChoices;
			std::vector<std::size_t> Supplied;
			std::vector<TPropertyGridRow> Rows = std::vector<TPropertyGridRow>(0);
			std::vector<std::size_t> Visible = std::vector<std::size_t>(0);
			std::shared_ptr<const TPropertyGridAccessibleMembers> Members = std::make_shared<const TPropertyGridAccessibleMembers>();
			std::string Selected = "", Editing = "";
			std::wstring Error = L"";
			TTextEdit* Text = nullptr;
			TGridPickEdit* Choice = nullptr;
			TButton* Dialog = nullptr;
			std::variant<TComponentRef<TStringListDialog>, TComponentRef<TImageListDialog>, TComponentRef<TStatusBarPanelsDialog>,
				TComponentRef<TFileFiltersDialog>, TComponentRef<TListDataDialog>, TComponentRef<TFontEditorDialog>,
				TComponentRef<TColorEditorDialog>, TComponentRef<TAccessibleTextDialog>, TComponentRef<TPaintStyleDialog>,
				TComponentRef<TCivilDialog>, TComponentRef<Detail::TCheckedItemsDialog>, TComponentRef<Detail::TComboExItemsDialog>,
				TComponentRef<Detail::TGridCollectionDialog>, TComponentRef<Detail::TGridCellsDialog>, TComponentRef<Detail::TGridRecordsDialog>>
				ActiveDialog;
			bool DialogLease = false;
			std::function<bool()> DialogCurrent;
			int Height = 0, Divider = 120, ScrollOffset = 0, ScrollPixels = 0, DragStart = 0;
			TPropertySort Sort = TPropertySort::Categorized;
			bool Drag = false, Arranging = false, Accepting = false, Changed = false, Measured = false;
			bool Picking = false;

			TTreeGlyphPainter Glyphs;

			struct TPart
			{
				TAccessiblePartId Row = 0;
				std::size_t Index = 0;
				bool Chevron = false;
				bool operator==(const TPart&) const = default;
			} Hot, Pressed, Cursor;

			bool ArrangementPending = false;
			std::uint64_t ArrangementRevision = 0;
			std::uint64_t Generation = 0, Meaning = 0;
		};

		std::shared_ptr<const TPropertyGridAccessibleMembers> PrepareGridAccessibleMembers(
			const TPropertyGridState& State, std::span<const TPropertyGridRow> Rows, bool Rebind)
		{
			auto Next = std::make_shared<TPropertyGridAccessibleMembers>();
			Next->Next = State.Members->Next;
			Next->Rows.reserve(Rows.size());
			Next->Parts.reserve(Rows.size());
			Next->Keys.reserve(Rows.size());
			for (std::size_t I = 0; I < Rows.size(); ++I)
			{
				TAccessiblePartId Id = 0;
				if (!Rebind)
					if (const auto Found = State.Members->Keys.find(Rows[I].Key); Found != State.Members->Keys.end())
					{
						const auto Old = Found->second;
						if (State.Rows[Old].Editor == Rows[I].Editor)
							Id = State.Members->Rows[Old];
					}
				if (!Id)
				{
					if (Next->Next == UINT64_MAX)
						throw std::overflow_error("Property grid accessible identity exhausted.");
					Id = Next->Next++;
				}
				Next->Rows.push_back(Id);
				Next->All.push_back(Id);
				if (!Rows[I].Buttons.empty())
				{
					auto& Parts = Next->Buttons[Id];
					if (const auto Prev = State.Members->Buttons.find(Id);
						Prev != State.Members->Buttons.end() && State.Rows[State.Members->Parts.at(Id)].Buttons == Rows[I].Buttons)
						Parts = Prev->second;
					else
					{
						for (std::size_t J = 0; J < Rows[I].Buttons.size(); ++J)
						{
							if (Next->Next == UINT64_MAX)
								throw std::overflow_error("Property button identity exhausted.");
							Parts.push_back(Next->Next++);
						}
					}
					for (std::size_t J = 0; J < Parts.size(); ++J)
					{
						Next->All.push_back(Parts[J]);
						Next->ButtonIndex.emplace(Parts[J], J);
						Next->Parts.emplace(Parts[J], I);
					}
				}
				Next->Parts.emplace(Id, I);
				Next->Keys.emplace(Rows[I].Key, I);
			}
			return Next;
		}

		std::shared_ptr<const TPropertyGridAccessibleMembers> TPropertyGridAccessibilityAccess::Members(const TPropertyGrid& C)
		{
			C.GetContext().CheckThread();
			return C.Grid_->Members;
		}

		TAccessiblePartId TPropertyGridAccessibilityAccess::Selected(const TPropertyGrid& C)
		{
			const auto& S = *C.Grid_;
			const auto At = S.Members->Keys.find(S.Selected);
			return At == S.Members->Keys.end() ? 0 : S.Members->Rows[At->second];
		}

		const std::vector<std::size_t>& TPropertyGridAccessibilityAccess::Visible(const TPropertyGrid& C)
		{
			return C.Grid_->Visible;
		}

		std::optional<std::size_t> TPropertyGridAccessibilityAccess::VisibleIndex(const TPropertyGrid& C, TAccessiblePartId Id)
		{
			const auto& S = *C.Grid_;
			const auto Part = S.Members->Parts.find(Id);
			if (Part == S.Members->Parts.end())
				return {};
			const auto At = std::find(S.Visible.begin(), S.Visible.end(), Part->second);
			return At == S.Visible.end() ? std::optional<std::size_t>{} : static_cast<std::size_t>(At - S.Visible.begin());
		}

		int TPropertyGridAccessibilityAccess::RowHeight(const TPropertyGrid& C)
		{
			return C.Grid_->Height;
		}

		int TPropertyGridAccessibilityAccess::ScrollPixels(const TPropertyGrid& C)
		{
			return C.Grid_->ScrollPixels;
		}

		std::uint64_t TPropertyGridAccessibilityAccess::Binding(const TPropertyGrid& C)
		{
			return C.Grid_->BindingSerial;
		}

		std::uint64_t TPropertyGridAccessibilityAccess::Generation(const TPropertyGrid& C)
		{
			return C.Grid_->Generation;
		}

		std::uint64_t TPropertyGridAccessibilityAccess::Arrangement(const TPropertyGrid& C)
		{
			return C.Grid_->ArrangementRevision;
		}

		std::vector<TComponentRef<TWinControl>> TPropertyGridAccessibilityAccess::Editors(const TPropertyGrid& C, TAccessiblePartId Id)
		{
			const auto& S = *C.Grid_;
			const auto At = S.Members->Parts.find(Id);
			if (At == S.Members->Parts.end() || S.Members->ButtonIndex.contains(Id) || S.Rows[At->second].Key != S.Editing ||
				!IsEditor(C, *C.GetEditControl()))
				return {};
			std::vector<TComponentRef<TWinControl>> Result;
			Result.emplace_back(*C.GetEditControl());
			if (!S.Picking && S.Rows[At->second].HasDialogButton())
				Result.emplace_back(*S.Dialog);
			return Result;
		}

		TPropertyGridAccessibleClaim::TPropertyGridAccessibleClaim(TPropertyGrid& C)
			: Grid(C)
			, Window(C.GetHandle())
			, Native(TNativeAccessibilityAccess::Generation(C))
			, Binding(TPropertyGridAccessibilityAccess::Binding(C))
			, Generation(TPropertyGridAccessibilityAccess::Generation(C))
			, Arrangement(TPropertyGridAccessibilityAccess::Arrangement(C))
			, Members(TPropertyGridAccessibilityAccess::Members(C))
		{
		}

		bool TPropertyGridAccessibleClaim::Current() const
		{
			const auto* C = Grid.Get();
			return C && C->GetHandle() == Window && TNativeAccessibilityAccess::Generation(*C) == Native &&
				TPropertyGridAccessibilityAccess::Binding(*C) == Binding && TPropertyGridAccessibilityAccess::Generation(*C) == Generation &&
				TPropertyGridAccessibilityAccess::Arrangement(*C) == Arrangement && TPropertyGridAccessibilityAccess::Members(*C) == Members;
		}
	}

#include "property_grid_parts.inc"
#include "property_grid_accessibility.inc"

	TPropertyGrid::TPropertyGrid(TConstructionKey Key)
		: TCustomControl(Key, TConstructionModes::RuntimeAndDesign)
		, Grid_(std::make_unique<Detail::TPropertyGridState>())
		, OnSelectionChange_(*this)
		, OnAccepted_(*this)
		, OnError_(*this)
		, OnButtonClick_(*this)
		, OnGetRowImage_(*this)
	{
	}

	TPropertyGrid::~TPropertyGrid() noexcept = default;

	TWinControl* TPropertyGrid::NativePopupSource(TWinControl& Candidate)
	{
		return Grid_->Text == &Candidate || Grid_->Choice == &Candidate ? this : &Candidate;
	}

	std::uint64_t TPropertyGrid::NativePopupGeneration() const
	{
		return Grid_->Meaning;
	}

	std::optional<RECT> TPropertyGrid::NativePopupAnchor() const
	{
		if (GetSelectedKey().empty())
			return {};
		const auto Row = GetRowRect(GetSelectedKey());
		if (!Row)
			return {};
		return Detail::PixelBoundsToRect(*Row);
	}

#include "property_binding.inc"
#include "property_bound_edit.inc"

	bool Detail::TPropertyGridAccessibilityAccess::IsEditor(const TPropertyGrid& C, const TWinControl& Editor)
	{
		const auto& S = *C.Grid_;
		if (S.Editing.empty() || S.Editing != S.Selected || (S.EditLease && !S.EditLease->BasisCurrent()))
			return false;
		const auto* Row = C.FindRow(S.Editing);
		if (!Row)
			return false;
		return C.GetEditControl() == &Editor || (S.Dialog == &Editor && Row->HasDialogButton());
	}

	void TPropertyGrid::PrepareEditors()
	{
		auto& S = *Grid_;
		if (S.Editors)
			return;
		const TComponentRef<TPropertyGrid> Self(*this);
		const auto Window = GetHandle();
		auto Prepared = std::make_unique<Detail::TPropertyGridState::TEditors>();
		const TConstructionContext Context(GetContext());
		Prepared->Text = MakeComponent<Detail::TPropertyGridIntrinsicEditor<TTextEdit>>(Context, *this);
		Prepared->Choice = MakeComponent<Detail::TPropertyGridIntrinsicEditor<Detail::TGridPickEdit>>(Context, *this);
		Prepared->Dialog = MakeComponent<Detail::TPropertyGridIntrinsicEditor<TButton>>(Context, *this);
		Prepared->Text->Visible = false;
		Prepared->Text->ControlId = 0xF01;
		Prepared->Text->Border = false;
		Prepared->Text->SetMaxLength(0);
		Prepared->Choice->Visible = false;
		Prepared->Choice->ControlId = 0xF02;
		Prepared->Dialog->Visible = false;
		Prepared->Dialog->ControlId = 0xF03;
		Prepared->Dialog->Caption = L"...";
		Prepared->Text->GetOnEditChange().BindRuntime(*this,
			[this](TComponent&)
			{
				Detail::FrameworkCallback(
					[&]
					{
						EditorChanged();
					});
			});
		Prepared->Text->GetOnAccept().BindRuntime(*this,
			[this](TComponent&)
			{
				Detail::FrameworkCallback(
					[&]
					{
						AcceptEdit(TPropertyAcceptCause::Enter);
					});
			});
		Prepared->Text->GetOnCancel().BindRuntime(*this,
			[this](TComponent&)
			{
				Detail::FrameworkCallback(
					[&]
					{
						CancelEdit();
					});
			});
		Prepared->Choice->PopupAccessibilityRoot = TComponentRef<TWinControl>(*this);
		Prepared->Choice->SetReadOnly(true);
		Prepared->Choice->Changed = [this]
		{
			EditorChanged();
		};
		Prepared->Choice->Picked = [this]
		{
			AcceptEdit(TPropertyAcceptCause::Choice);
		};
		Prepared->Dialog->GetOnClick().BindRuntime(*this,
			[this](TComponent&)
			{
				Detail::FrameworkCallback(
					[&]
					{
						if (!HasPendingEdit())
							BeginEdit();
						else
							OpenDialog();
					});
			});
		for (auto* Child : std::array<TWinControl*, 3>{ Prepared->Text.get(), Prepared->Choice.get(), Prepared->Dialog.get() })
		{
			Detail::TPropertyGridAccess::Attach(*Child, *this);
			if (!Self || GetHandle() != Window)
				throw std::logic_error("Property grid changed while preparing editors.");
			Child->Realize();
		}
		S.Text = Prepared->Text.get();
		S.Choice = Prepared->Choice.get();
		S.Dialog = Prepared->Dialog.get();
		S.Editors = std::move(Prepared);
	}

	void TPropertyGrid::SetRows(std::span<const TPropertyGridRow> Rows)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (Grid_->Target.GetIdentity())
			throw std::logic_error("Application rows cannot replace a bound grid.");
		auto Prepared = PrepareRows(Rows, Grid_->ChoicesSource != nullptr, Grid_->Sort);
		Prepared->RememberOrder(Rows);
		PublishRows(*Prepared);
		CompleteRows(*Prepared);
	}

	namespace
	{
		void PrepareGridRow(TPropertyGridRow& R, bool DynamicReferences)
		{
			if (GridCategoryRow(R))
				throw std::invalid_argument("Property grid row keys starting with category: are reserved for category rows.");
			GridText(R.Name);
			GridText(R.Description);
			GridText(R.Value);
			GridText(R.ChoiceToken);
			GridText(R.Category);
			Detail::ItemImageIndex(R.ImageIndex);
			Detail::ItemImageIndex(R.CategoryImageIndex);
			ValidateGridParts(R);
			if (R.Editor != TPropertyEditorKind::Text && R.Editor != TPropertyEditorKind::Choice && R.Editor != TPropertyEditorKind::Parent &&
				R.Editor != TPropertyEditorKind::Dialog && R.Editor != TPropertyEditorKind::Reference)
				throw std::invalid_argument("Unknown property grid editor.");
			if (GridChoice(R.Editor) && !(R.Editor == TPropertyEditorKind::Reference && DynamicReferences) && R.Choices.empty())
				throw std::invalid_argument("Choice editor requires choices.");
			ValidateGridChoices(R.Choices);
			if (GridChoice(R.Editor) && !R.Mixed && !R.ReadOnly &&
				!(R.Editor == TPropertyEditorKind::Reference && (R.UnlistedReference || DynamicReferences)) &&
				std::none_of(R.Choices.begin(), R.Choices.end(),
					[&](const auto& Choice)
					{
						return (R.Editor == TPropertyEditorKind::Reference ? Choice.Token == R.ChoiceToken : Choice.Label == R.Value);
					}))
				throw std::invalid_argument("Grid value is outside its choice labels.");

			if (!R.Mixed && !R.ChoicePreviews.empty() && GridChoice(R.Editor))
			{
				for (std::size_t I = 0; I < R.Choices.size(); ++I)
					if (R.Editor == TPropertyEditorKind::Choice ? R.Value == R.Choices[I].Label : R.ChoiceToken == R.Choices[I].Token)
					{
						R.PreviewColor = R.ChoicePreviews[I].Color;
						R.PreviewImage = R.ChoicePreviews[I].Image;
						break;
					}
			}
		}
	}

	std::vector<TPropertyGridRow> TPropertyGrid::GetRows() const
	{
		GetContext().CheckThread();
		const auto& S = *Grid_;
		if (S.Target.GetIdentity())
			throw std::logic_error("A bound grid has no application rows.");
		std::vector<TPropertyGridRow> Supplied;
		Supplied.reserve(S.Supplied.size());
		for (const auto Index : S.Supplied)
		{
			Supplied.push_back(S.Rows[Index]);
			if (Supplied.back().Parent.starts_with(GridCategoryPrefix))
				Supplied.back().Parent.clear();
		}
		return Supplied;
	}

	void TPropertyGrid::UpdateRow(TPropertyGridRow Row)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		auto& S = *Grid_;
		if (S.Target.GetIdentity())
			throw std::logic_error("A bound grid owns its rows.");
		const auto At = S.Members->Keys.find(Row.Key);
		if (At == S.Members->Keys.end() || GridCategoryRow(Row))
			throw std::invalid_argument("Unknown supplied row key.");
		const auto Index = At->second;
		auto& Old = S.Rows[Index];
		if (Row.Parent.empty() && Old.Parent.starts_with(GridCategoryPrefix))
			Row.Parent = Old.Parent;
		if (Row.Name != Old.Name || Row.Parent != Old.Parent || Row.Category != Old.Category || Row.CategoryImageIndex != Old.CategoryImageIndex ||
			Row.Editor != Old.Editor || Row.HasMembers != Old.HasMembers || Row.Expanded != Old.Expanded || Row.Buttons != Old.Buttons ||
			Row.Presentation != Old.Presentation || Row.Path != Old.Path)
			throw std::invalid_argument("Use SetRows for structural changes and SetExpanded for expansion.");
		PrepareGridRow(Row, S.ChoicesSource != nullptr);
		const bool Same = GridSameEditorRow(Old, Row);
		const bool Discard = !Same && S.Editing == Row.Key;
		if (Discard && S.Accepting)
			throw std::logic_error("Cannot replace the row being accepted.");
		const auto Members = S.Members;
		const auto Id = Members->Rows[Index];
		const TComponentRef<TPropertyGrid> Self(*this);
		// A slider tracks its range throughout the press, including values published by OnAccepted.
		const bool SameTrack = Row.Presentation == TPropertyGridPresentation::Slider && !Row.ReadOnly && Row.Min == Old.Min && Row.Max == Old.Max &&
			Row.Step == Old.Step;
		const bool KeepsPress = S.Pressed.Row && (S.Pressed.Row != Id || SameTrack);
		static_assert(std::is_nothrow_move_assignable_v<TPropertyGridRow>);
		Old = std::move(Row);
		if (!S.Accepting && !KeepsPress)
			++S.Meaning;
		if (!Same && S.Selected == Old.Key)
			S.Error.clear();
		if (Discard)
		{
			CloseEditor();
			if (!Self || S.Members != Members)
				return;
			S.Error = L"Pending edit discarded because its property value or row changed.";
		}
		if (const auto Bounds = GetRowRect(Old.Key))
		{
			const auto R = Detail::PixelBoundsToRect(*Bounds);
			InvalidateRect(GetHandle(), &R, FALSE);
		}
		Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ Id, TAccessibleChangeKind::Properties } });
		if (Discard && Self)
			Detail::ApplicationCallback(
				[&]
				{
					OnError_.Invoke();
				});
	}

	std::unique_ptr<Detail::TPreparedGridRows> TPropertyGrid::PrepareRows(
		std::span<const TPropertyGridRow> Rows, bool DynamicReferences, TPropertySort Sort)
	{
		auto& S = *Grid_;
		auto Result = std::make_unique<Detail::TPreparedGridRows>();
		if (S.Measured && Rows.size() > static_cast<std::size_t>(INT_MAX / S.Height))
			throw std::out_of_range("Property grid row extent exceeds native scrolling range.");
		std::vector<TPropertyGridRow> Prepared(0);
		Prepared.reserve(Rows.size());
		std::unordered_set<std::string_view> Keys;
		Keys.reserve(Rows.size());
		for (const auto& R : Rows)
		{
			if (R.Key.empty() || !Keys.insert(R.Key).second)
				throw std::invalid_argument("Property grid requires unique nonempty row keys.");
			Prepared.push_back(R);
			PrepareGridRow(Prepared.back(), DynamicReferences);
		}
		Prepared = GridArrangedRows(std::move(Prepared), Sort);
		std::unordered_map<std::string_view, std::size_t> Index;
		Index.reserve(Prepared.size());
		for (std::size_t I = 0; I < Prepared.size(); ++I)
		{
			auto& Row = Prepared[I];
			Index.emplace(Row.Key, I);
			if (Row.IsExpandable())
				if (const auto* Old = FindRow(Row.Key); Old && Old->IsExpandable())
					Row.Expanded = Old->Expanded;
		}
		const auto End = Prepared.size();
		std::vector<std::size_t> Parents(End, End);
		std::vector<unsigned char> Marks(End, 0);
		for (std::size_t I = 0; I < End; ++I)
			if (!Prepared[I].Parent.empty())
			{
				const auto P = Index.find(Prepared[I].Parent);
				if (P == Index.end() || !Prepared[P->second].IsExpandable())
					throw std::invalid_argument("Invalid property grid parent graph.");
				Parents[I] = P->second;
			}
		for (std::size_t I = 0; I < End; ++I)
			if (!Marks[I])
			{
				auto P = I;
				while (P != End && !Marks[P])
				{
					Marks[P] = 1;
					P = Parents[P];
				}
				if (P != End && Marks[P] == 1)
					throw std::invalid_argument("Invalid property grid parent graph.");
				P = I;
				while (P != End && Marks[P] == 1)
				{
					Marks[P] = 2;
					P = Parents[P];
				}
			}
		std::vector<std::size_t> VisibleRows;
		Result->Included = GridMatches(Prepared, Index, S.NameFilter);
		GridVisible(VisibleRows, Prepared, Index, Result->Included,
			[&](std::size_t I)
			{
				return Prepared[I].Expanded;
			});
		const auto Selected = S.Selected;
		const auto PreviousAt = std::find_if(S.Visible.begin(), S.Visible.end(),
			[&](auto I)
			{
				return S.Rows[I].Key == Selected;
			});
		const auto PreviousIndex = PreviousAt == S.Visible.end() ? 0 : static_cast<std::size_t>(PreviousAt - S.Visible.begin());
		std::string Anchor = "";
		int PreviousAnchorIndex = 0;
		if (GetHandle() && S.Measured && !S.Visible.empty())
		{
			const auto TopRow = std::min(static_cast<std::size_t>(S.ScrollPixels / S.Height), S.Visible.size() - 1);
			Anchor = S.Rows[S.Visible[TopRow]].Key;
			PreviousAnchorIndex = static_cast<int>(TopRow);
		}
		const auto SelectedVisible = std::find_if(VisibleRows.begin(), VisibleRows.end(),
			[&](auto I)
			{
				return Prepared[I].Key == Selected;
			});
		std::string NextSelected = SelectedVisible != VisibleRows.end() ? Selected
			: VisibleRows.empty()                                       ? ""
																		: Prepared[VisibleRows[std::min(PreviousIndex, VisibleRows.size() - 1)]].Key;
		const auto TopRow = std::find_if(VisibleRows.begin(), VisibleRows.end(),
			[&](auto I)
			{
				return Prepared[I].Key == Anchor;
			});
		const int NextScroll = TopRow == VisibleRows.end() ? S.ScrollOffset
														   : Detail::GridRefreshScrollOffset(S.ScrollOffset, GetWindowDpi().value(),
																 static_cast<int>(TopRow - VisibleRows.begin()) - PreviousAnchorIndex, S.Height);
		bool Discard = false;
		if (!S.Editing.empty() && !S.Accepting)
		{
			const auto* Old = FindRow(S.Editing);
			const auto New = std::find_if(Prepared.begin(), Prepared.end(),
				[&](const auto& R)
				{
					return R.Key == S.Editing;
				});
			Discard = New == Prepared.end() || !Old || !GridSameEditorRow(*Old, *New) ||
				std::find(VisibleRows.begin(), VisibleRows.end(), static_cast<std::size_t>(New - Prepared.begin())) == VisibleRows.end();
		}
		const auto* ErrorRow = FindRow(S.Selected);
		const auto NextErrorRow = std::find_if(Prepared.begin(), Prepared.end(),
			[&](const auto& R)
			{
				return R.Key == S.Selected;
			});
		Result->ClearError = !S.Error.empty() && (!ErrorRow || NextErrorRow == Prepared.end() || !GridSameEditorRow(*ErrorRow, *NextErrorRow));
		std::wstring DiscardMessage;
		if (Discard || (S.DialogLease && !S.Accepting && S.DialogCurrent))
			DiscardMessage = L"Pending edit discarded because its property value or row changed.";
		PrepareArrange();
		Result->Members = Detail::PrepareGridAccessibleMembers(S, Prepared, false);
		Result->Rows = std::move(Prepared);
		Result->Visible = std::move(VisibleRows);
		Result->Selected = std::move(NextSelected);
		Result->ScrollOffset = NextScroll;
		Result->Discard = Discard;
		Result->Close = Discard;
		Result->DiscardMessage = std::move(DiscardMessage);
		return Result;
	}

	void TPropertyGrid::PublishRows(Detail::TPreparedGridRows& P) noexcept
	{
		auto& S = *Grid_;
		S.Supplied.swap(P.Supplied);
		S.Rows.swap(P.Rows);
		S.Visible.swap(P.Visible);
		S.Included.swap(P.Included);
		S.Selected.swap(P.Selected);
		S.ScrollOffset = P.ScrollOffset;
		S.Members.swap(P.Members);
		Detail::TNativeAccessibilityAccess::RetireMissingParts(*this, S.Members->All);
		if (!S.Accepting)
			++S.Meaning;
		if (P.ClearError)
			S.Error.clear();
	}

	void TPropertyGrid::CompleteRows(Detail::TPreparedGridRows& P)
	{
		const TComponentRef<TPropertyGrid> Self(*this);
		auto& S = *Grid_;
		bool Discard = P.Discard;
		const auto Current = [&]
		{
			return Self && (!P.BindingSerial || S.BindingSerial == *P.BindingSerial);
		};
		if (!Current())
			return;
		if (P.Close)
			CloseEditor();
		if (!Current())
			return;
		if (S.DialogLease && !S.Accepting && S.DialogCurrent && !S.DialogCurrent())
		{
			CloseEditor();
			Discard = true;
		}
		if (!Current())
			return;
		Arrange();
		if (!Current())
			return;
		Invalidate();
		Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
		if (!Current())
			return;
		if (S.Editors && !S.Editing.empty())
			for (auto* Editor : std::array<TWinControl*, 3>{ S.Text, S.Choice, S.Dialog })
			{
				if (Detail::TPropertyGridAccessibilityAccess::IsEditor(*this, *Editor) && Detail::TNativeAccessibilityAccess::SourceState(*Editor))
					Detail::TNativeAccessibilityAccess::SourceChanged(*Editor, TAccessibleChangeKind::Properties);
				if (!Current())
					return;
			}
		if (Discard)
		{
			S.Error.swap(P.DiscardMessage);
			::Dcl::Detail::ApplicationCallback(
				[&]
				{
					OnError_.Invoke();
				});
		}
		if (Current() && GetMode() == TCreationMode::Runtime)
			::Dcl::Detail::ApplicationCallback(
				[&]
				{
					OnSelectionChange_.Invoke();
				});
	}

	void Detail::TPropertyGridChoicesAccess::SetSource(TPropertyGrid& Grid, TComponent& Receiver, TSource Source)
	{
		Grid.CheckMutable();
		if (Grid.Grid_->Target.GetIdentity())
			throw std::logic_error("A bound grid owns its reference choice source.");
		if (!Source)
			throw std::invalid_argument("A dynamic choice source requires a callback.");
		auto& State = *Grid.Grid_;
		const TComponentRef<TComponent> Next(Receiver);
		if (State.ChoicesReceiver.GetIdentity() == Next.GetIdentity() && State.ChoicesSource == Source)
			return;
		if (Grid.HasPendingEdit())
			throw std::logic_error("Finish the property edit before replacing its choice source.");
		if (State.Generation == UINT64_MAX)
			throw std::overflow_error("Property grid generation exhausted.");
		State.ChoicesReceiver = Next;
		State.ChoicesSource = Source;
		++State.Generation;
		++State.Meaning;
	}

	std::span<const TMetadataChoice> Detail::TPropertyGridChoicesAccess::EditingChoices(const TPropertyGrid& Grid)
	{
		Grid.GetContext().CheckThread();
		return Grid.Grid_->EditingChoices;
	}

	std::vector<TMetadataChoice> TPropertyGrid::ResolveChoices(std::string_view Key)
	{
		TDispatchScope Scope(GetContext());
		GetContext().CheckThread();
		const TComponentRef<TPropertyGrid> Self(*this);
		auto& S = *Grid_;
		const auto* Row = FindRow(Key);
		if (!Row || !GridChoice(Row->Editor))
			throw std::invalid_argument("The property row has no choice editor.");
		const auto Kind = Row->Editor;
		const std::string OwnedKey(Key);
		const auto Serial = S.BindingSerial, Generation = S.Generation;
		const auto Members = S.Members;
		std::vector<TMetadataChoice> Choices;
		if (Kind == TPropertyEditorKind::Reference && S.Target.GetIdentity())
			Choices = ResolveBoundChoices(OwnedKey);
		else if (Kind == TPropertyEditorKind::Reference && S.ChoicesSource)
		{
			const auto Receiver = S.ChoicesReceiver;
			const auto Source = S.ChoicesSource;
			if (!Receiver)
				throw std::logic_error("The property choice source has expired.");
			Choices = Detail::FrameworkCallback(
				[&]
				{
					return Source(*Receiver.Get(), OwnedKey);
				});
			if (!Receiver)
				throw std::logic_error("The property choice source expired during enumeration.");
		}
		else
			Choices = Row->Choices;
		if (!Self || S.BindingSerial != Serial || S.Generation != Generation || S.Members != Members)
			throw std::logic_error("The property rows changed during choice enumeration.");
		ValidateGridChoices(Choices);
		return Choices;
	}

	void TPropertyGrid::Clear()
	{
		SetRows({});
	}

	std::size_t TPropertyGrid::GetRowCount() const
	{
		GetContext().CheckThread();
		return Grid_->Rows.size();
	}

	const TPropertyGridRow& TPropertyGrid::GetRow(std::size_t I) const
	{
		GetContext().CheckThread();
		return Grid_->Rows.at(I);
	}

	const TPropertyGridRow* TPropertyGrid::FindRow(std::string_view Key) const
	{
		GetContext().CheckThread();
		const auto At = Grid_->Members->Keys.find(Key);
		return At == Grid_->Members->Keys.end() ? nullptr : &Grid_->Rows[At->second];
	}

	std::string_view TPropertyGrid::GetSelectedKey() const
	{
		GetContext().CheckThread();
		return Grid_->Selected;
	}

	const TPropertyGridRow* TPropertyGrid::GetSelectedRow() const
	{
		return FindRow(GetSelectedKey());
	}

	int TPropertyGrid::GetDivider() const
	{
		GetContext().CheckThread();
		return Grid_->Divider;
	}

	int TPropertyGrid::GetScrollOffset() const
	{
		GetContext().CheckThread();
		return Grid_->ScrollOffset;
	}

	std::optional<int> TPropertyGrid::GetRowHeightPixels() const
	{
		GetContext().CheckThread();
		if (!GetHandle() || !Grid_->Measured)
			return {};
		return Grid_->Height;
	}

	std::wstring_view TPropertyGrid::GetError() const
	{
		GetContext().CheckThread();
		return Grid_->Error;
	}

	void TPropertyGrid::Measure()
	{
		auto& S = *Grid_;
		if (!GetHandle())
			return;
		TEXTMETRICW Metric{};
		{
			const auto Window = GetHandle();
			const auto Dc = GetDC(Window);
			GridRequire(Dc != nullptr, "Grid font DC");

			struct TDc
			{
				HWND Window;
				HDC Dc;

				~TDc()
				{
					if (!ReleaseDC(Window, Dc))
						FatalNativeCleanup();
				}
			} Release{ Window, Dc };

			auto NativeFont = Detail::TNativeFontAccess::Select(*this, Dc);
			GridRequire(GetTextMetricsW(Dc, &Metric) != FALSE, "Grid font metrics");
		}
		const auto Dpi = GetDpiForWindow(GetHandle());
		const int HeightValue = Detail::GridRowHeightPixels(static_cast<int>(Metric.tmHeight), TDpi(Dpi));
		if (S.Rows.size() > static_cast<std::size_t>(INT_MAX / HeightValue))
			throw std::out_of_range("Grid font exceeds its scrolling extent.");
		S.Height = HeightValue;
		S.Measured = true;
	}

	std::optional<TPixelBounds> TPropertyGrid::GetRowRect(std::string_view Key) const
	{
		GetContext().CheckThread();
		if (!FindRow(Key))
			throw std::invalid_argument("Unknown grid row.");
		const auto& S = *Grid_;
		if (!GetHandle() || !S.Measured)
			return {};
		const auto I = std::find_if(S.Visible.begin(), S.Visible.end(),
			[&](auto N)
			{
				return S.Rows[N].Key == Key;
			});
		if (I == S.Visible.end())
			return {};
		RECT Client{};
		GridRequire(GetClientRect(GetHandle(), &Client) != FALSE, "Grid client rectangle");
		const auto Y = static_cast<int>(I - S.Visible.begin()) * S.Height - S.ScrollPixels;
		return TPixelBounds{ 0, Y, static_cast<int>(Client.right), S.Height };
	}

	void TPropertyGrid::PrepareArrange()
	{
		if (Grid_->ArrangementRevision == UINT64_MAX)
			throw std::overflow_error("Property grid arrangement revision exhausted.");
		if (!GetHandle() || !Detail::TLayoutAccess::Ready(*this))
			return;
		auto Prepared = Detail::TLayoutAccess::PrepareChange(*this);
		Detail::TLayoutAccess::PrepareRequests(*this, false);
		Prepared.Install();
	}

	void TPropertyGrid::RequestArrange()
	{
		auto& S = *Grid_;
		if (S.ArrangementRevision == UINT64_MAX)
			throw std::overflow_error("Property grid arrangement revision exhausted.");
		++S.ArrangementRevision;
		S.ArrangementPending = true;
		if (GetHandle() && Detail::TLayoutAccess::Ready(*this))
			Detail::TLayoutAccess::RequestProjection(*this);
	}

	void TPropertyGrid::Arrange()
	{
		if (GetMode() == TCreationMode::Design)
		{
			Detail::TLayoutAccess::ProjectChange(*this,
				[&]
				{
					RequestArrange();
					if (GetHandle())
						Detail::TLayoutAccess::Drain(*Detail::TPropertyGridAccess::Session(*this));
				});
			return;
		}
		try
		{
			RequestArrange();
			if (GetHandle())
				Detail::TLayoutAccess::Drain(*Detail::TPropertyGridAccess::Session(*this), Detail::TProjectionContext::Reporting);
		}
		catch (...)
		{
			Detail::TLayoutAccess::IntrinsicFailure(*this, std::current_exception());
		}
	}

	void TPropertyGrid::ProjectArrange()
	{
		auto& S = *Grid_;
		if (!GetHandle() || S.Arranging || !S.ArrangementPending)
			return;
		const auto Basis = Detail::TLayoutAccess::Basis(*this);
		const auto Revision = S.ArrangementRevision;
		const auto Current = [&]
		{
			return Detail::TLayoutAccess::Current(Basis) && S.ArrangementRevision == Revision;
		};
		S.ArrangementPending = false;
		S.Arranging = true;

		struct TGuard
		{
			bool& Flag;

			~TGuard()
			{
				Flag = false;
			}
		} Guard{ S.Arranging };

		try
		{
			RECT Client{};
			GridRequire(GetClientRect(GetHandle(), &Client) != FALSE, "Grid client rectangle");
			const int Extent = static_cast<int>(S.Visible.size()) * S.Height;
			S.ScrollPixels = Detail::GridScrollPixels(S.ScrollOffset, GetWindowDpi().value(), Extent, static_cast<int>(Client.bottom));
			SCROLLINFO Info{ sizeof(Info), SIF_RANGE | SIF_PAGE | SIF_POS, 0, std::max(0, Extent - 1), static_cast<UINT>(Client.bottom),
				S.ScrollPixels, 0 };
			SetScrollInfo(GetHandle(), SB_VERT, &Info, TRUE);
			if (!Current())
				return;
			GridRequire(GetClientRect(GetHandle(), &Client) != FALSE, "Grid scrolled client");
			const auto DividerX = std::clamp(Detail::GridLengthPixels(S.Divider, GetWindowDpi().value()), 0, static_cast<int>(Client.right));
			if (!S.Editing.empty())
			{
				// Editors fill the value cell below the row line; the dialog button is
				// square at its right end.
				auto R = Detail::PixelBoundsToRect(GetRowRect(S.Editing).value());
				const auto* Row = FindRow(S.Editing);
				const int Content = S.Height - 1;
				const int ButtonWidth = Row && !S.Picking && Row->HasDialogButton() ? Content : 0;
				const auto ChoiceLeft = GridCoordinate(static_cast<std::int64_t>(DividerX) +
						(Row && Row->Preview != TPropertyPreview::None ? Detail::GridLengthPixels(27, GetWindowDpi().value()) : 1),
					Client.right);
				const auto TextLeft =
					GridCoordinate(static_cast<std::int64_t>(DividerX) + Detail::GridLengthPixels(2, GetWindowDpi().value()), Client.right);
				if (Row && (S.Picking || GridChoice(Row->Editor)))
				{
					const int Width = std::max(0, static_cast<int>(Client.right) - ChoiceLeft);
					Detail::TControlAccess::SetViewPixelBounds(*S.Choice, { ChoiceLeft, R.top + 1, Width, Content });
				}
				else
				{
					const int Width = std::max(0, static_cast<int>(Client.right) - TextLeft - ButtonWidth);
					Detail::TControlAccess::SetViewPixelBounds(*S.Text, { TextLeft, R.top + 1, Width, Content });
				}
				if (!Current())
					return;
				if (ButtonWidth)
					Detail::TControlAccess::SetViewPixelBounds(*S.Dialog, { Client.right - ButtonWidth, R.top + 1, ButtonWidth, Content });
				if (!Current())
					return;
			}
			Invalidate();
		}
		catch (...)
		{
			S.ArrangementPending = true;
			throw;
		}
	}

	void TPropertyGrid::SizeNativeIntrinsic()
	{
		const TComponentRef<TPropertyGrid> Self(*this);
		(void)CheckBinding();
		if (!Self)
			return;
		const auto Basis = Detail::TLayoutAccess::Basis(*this);
		if (!Grid_->Measured)
			Measure();
		if (!Detail::TLayoutAccess::Current(Basis))
			return;
		RequestArrange();
		ProjectArrange();
	}

	void TPropertyGrid::ProjectNativeIntrinsic()
	{
		ProjectArrange();
	}

	bool TPropertyGrid::NativeIntrinsicLayoutActive() const
	{
		return Grid_->Arranging;
	}

	void TPropertyGrid::SetDivider(int Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (Value < 0)
			throw std::out_of_range("Negative property divider.");
		if (const auto Dpi = GetWindowDpi())
			(void)Detail::GridLengthPixels(Value, *Dpi);
		const TComponentRef<TPropertyGrid> Self(*this);
		PrepareArrange();
		Detail::TCollectionAccess::PublishGridDivider(*this, Value);
		Arrange();
		if (Self)
			Invalidate();
	}

	void Detail::TCollectionAccess::PublishGridDivider(TPropertyGrid& Grid, int Value) noexcept
	{
		Grid.Grid_->Divider = Value;
	}

	struct Detail::TCollectionAccess::TGridDividerWrite final : TPreparedPropertyWrite
	{
		TComponentRef<TPropertyGrid> Target;
		TLayoutAccess::TWriteGuard Layout;
		std::uint64_t Generation, ArrangementRevision;
		int Value;

		TGridDividerWrite(TPropertyGrid& C, int V)
			: Target(C)
			, Layout(C)
			, Generation(C.Grid_->Generation)
			, ArrangementRevision(C.Grid_->ArrangementRevision)
			, Value(V)
		{
			if (Value < 0)
				throw std::out_of_range("Negative property divider.");
			if (const auto Dpi = C.GetWindowDpi())
				(void)Detail::GridLengthPixels(Value, *Dpi);
			C.PrepareArrange();
		}

		bool IsCurrent() const override
		{
			auto* C = Target.Get();
			return C && Layout.Current() && C->Grid_->Generation == Generation && C->Grid_->ArrangementRevision == ArrangementRevision;
		}

		void Publish() noexcept override
		{
			PublishGridDivider(*Target.Get(), Value);
		}

		void Complete() override
		{
			auto& C = *Target.Get();
			TCallbackFailureScope Callbacks(TProjectionContext::Throwing);
			C.Arrange();
			if (Target)
				C.Invalidate();
			TCallbackFailureScope::Check();
			if (!Target || C.Grid_->Divider != Value || C.Grid_->ArrangementRevision != ArrangementRevision + 1)
				throw std::logic_error("Prepared property divider was superseded.");
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> Detail::TCollectionAccess::PrepareGridDivider(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TGridDividerWrite>(DescriptorReceiver<TPropertyGrid>(C), CheckedIntegerCast<int>(std::get<std::int64_t>(V[0])));
	}

	bool TPropertyGrid::SetScrollOffset(int Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (Value < 0)
			throw std::out_of_range("Negative grid scroll position.");
		if (const auto Dpi = GetWindowDpi())
			(void)Detail::GridLengthPixels(Value, *Dpi);
		const TComponentRef<TPropertyGrid> Self(*this);
		if (!CheckBinding() || !Self)
			return false;
		if (HasPendingEdit())
		{
			RECT Client{};
			GridRequire(GetClientRect(GetHandle(), &Client) != FALSE, "Grid scroll client");
			const auto R = GetRowRect(Grid_->Editing).value();
			const int Y = R.Top + Grid_->ScrollPixels - Detail::GridLengthPixels(Value, GetWindowDpi().value());
			if ((Y < 0 || Y + Grid_->Height > Client.bottom) && !AcceptEdit(TPropertyAcceptCause::Navigation))
				return false;
		}
		if (!Self)
			return false;
		PrepareArrange();
		Grid_->ScrollOffset = Value;
		Arrange();
		if (!Self)
			return false;
		Invalidate();
		Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::State } });
		return true;
	}

	TPropertySort TPropertyGrid::GetPropertySort() const
	{
		GetContext().CheckThread();
		return Grid_->Sort;
	}

	// A bound grid rebuilds its rows from the target in the new order, unless its
	// binding is still deferred and will build them in that order. Application
	// rows are arranged again from the grid's rows without their category rows.
	struct Detail::TCollectionAccess::TGridSortWrite final : TPreparedPropertyWrite
	{
		TPropertyReceiver<TPropertyGrid> Target;
		std::uint64_t Generation, Meaning;
		TPropertySort Value;
		std::unique_ptr<TPreparedGridRows> Rows;

		TGridSortWrite(TPropertyGrid& C, TPropertySort V)
			: Target(C)
			, Generation(C.Grid_->Generation)
			, Meaning(C.Grid_->Meaning)
			, Value(V)
		{
			if (Value != TPropertySort::Categorized && Value != TPropertySort::Alphabetical && Value != TPropertySort::Unsorted)
				throw std::invalid_argument("Unknown property sort.");
			auto& S = *C.Grid_;
			if (S.Target.GetIdentity())
				return;
			const auto Application = C.GetRows();
			Rows = C.PrepareRows(Application, S.ChoicesSource != nullptr, Value);
			Rows->RememberOrder(Application);
		}

		bool IsCurrent() const override
		{
			auto* C = Target.Model();
			return C && C->Grid_->Generation == Generation && C->Grid_->Meaning == Meaning;
		}

		void Publish() noexcept override
		{
			auto& C = *Target.Model();
			C.Grid_->Sort = Value;
			if (Rows)
				C.PublishRows(*Rows);
		}

		void Complete() override
		{
			if (!Target)
				return;
			auto& C = *Target.Get();
			if (Rows)
				C.CompleteRows(*Rows);
			else if (!C.IsLoading() && !C.Grid_->BindingPending)
				C.RefreshView();
		}
	};

	std::unique_ptr<TPreparedPropertyWrite> Detail::TCollectionAccess::PrepareGridSort(
		TComponent& C, std::span<const TPropertyValue>, std::span<const TPropertyValue> V)
	{
		return std::make_unique<TGridSortWrite>(DescriptorReceiver<TPropertyGrid>(C), static_cast<TPropertySort>(std::get<std::int64_t>(V[0])));
	}

	void TPropertyGrid::SetPropertySort(TPropertySort Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (Grid_->Sort == Value)
			return;
		const Detail::TPropertyReceiver<TPropertyGrid> Self(*this);
		if ((HasPendingEdit() && !AcceptEdit(TPropertyAcceptCause::Navigation)) || !Self.Model())
			return;
		auto Write = std::make_unique<Detail::TCollectionAccess::TGridSortWrite>(*this, Value);
		Write->Publish();
		Write->Complete();
	}

	std::wstring_view TPropertyGrid::GetPropertyNameFilter() const
	{
		GetContext().CheckThread();
		return Grid_->NameFilter;
	}

	bool TPropertyGrid::SetPropertyNameFilter(std::wstring_view Value)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		GridText(Value);
		std::wstring Filter(Value);
		const TComponentRef<TPropertyGrid> Self(*this);
		if (!CheckBinding() || !Self)
			return false;
		auto& S = *Grid_;
		if (S.NameFilter == Filter)
			return true;

		auto Included = GridMatches(S.Rows, S.Members->Keys, Filter);
		const auto Expanded = [&](std::size_t I)
		{
			return !Filter.empty() || !S.SavedCollapsed.contains(S.Rows[I].Key);
		};
		std::vector<std::size_t> VisibleRows;
		GridVisible(VisibleRows, S.Rows, S.Members->Keys, Included, Expanded);
		const auto Find = [&](const std::string& Key)
		{
			return std::ranges::find_if(VisibleRows,
				[&](auto I)
				{
					return S.Rows[I].Key == Key;
				});
		};
		if (!S.Editing.empty() && Find(S.Editing) == VisibleRows.end())
		{
			// Acceptance can replace the rows. Rebuild the view from the accepted model.
			if (!AcceptEdit(TPropertyAcceptCause::Navigation) || !Self || HasPendingEdit())
				return false;
			return SetPropertyNameFilter(Filter);
		}
		const auto& Preferred = Filter.empty() && S.Editing.empty() ? S.SavedSelection : S.Selected;
		auto PreferredRow = Find(Preferred);
		if (PreferredRow == VisibleRows.end())
			PreferredRow = std::ranges::find_if(VisibleRows,
				[&](auto I)
				{
					return S.Rows[I].Editor != TPropertyEditorKind::Parent;
				});
		if (PreferredRow == VisibleRows.end())
			PreferredRow = VisibleRows.begin();
		std::string Selected = PreferredRow == VisibleRows.end() ? "" : S.Rows[*PreferredRow].Key;
		const bool Changed = Selected != S.Selected;
		int Scroll = Filter.empty() ? S.SavedScroll : 0;
		if (PreferredRow != VisibleRows.end() && GetHandle() && S.Measured && (!Filter.empty() || !S.Editing.empty()))
		{
			RECT Client{};
			GridRequire(GetClientRect(GetHandle(), &Client) != FALSE, "Grid filter client");
			const int Bottom = static_cast<int>(PreferredRow - VisibleRows.begin() + 1) * S.Height;
			Scroll = Detail::GridOffset(std::max(0, Bottom - static_cast<int>(Client.bottom)), *GetWindowDpi());
		}
		PrepareArrange();
		if (S.NameFilter.empty())
		{
			std::unordered_set<std::string> Collapsed;
			for (const auto& Row : S.Rows)
			{
				if (Row.IsExpandable() && !Row.Expanded)
					Collapsed.insert(Row.Key);
			}
			S.SavedSelection = S.Selected;
			S.SavedScroll = S.ScrollOffset;
			S.SavedCollapsed.swap(Collapsed);
		}
		for (std::size_t I = 0; I < S.Rows.size(); ++I)
		{
			if (S.Rows[I].IsExpandable())
				S.Rows[I].Expanded = Expanded(I);
		}
		if (Filter.empty())
		{
			S.SavedCollapsed.clear();
			S.SavedSelection.clear();
		}
		S.NameFilter.swap(Filter);
		S.Included.swap(Included);
		S.Visible.swap(VisibleRows);
		S.Selected.swap(Selected);
		S.ScrollOffset = Scroll;
		if (Changed)
			S.Error.clear();
		++S.Meaning;
		Arrange();
		if (!Self)
			return false;
		Invalidate();
		Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
		if (Changed && Self && GetMode() == TCreationMode::Runtime)
			Detail::ApplicationCallback(
				[&]
				{
					OnSelectionChange_.Invoke();
				});
		return true;
	}

	bool TPropertyGrid::SelectRow(std::string_view Key)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		const TComponentRef<TPropertyGrid> Self(*this);
		if (!CheckBinding() || !Self)
			return false;
		auto& S = *Grid_;
		const auto* Requested = FindRow(Key);
		if (!Requested)
			throw std::invalid_argument("Unknown grid row.");
		if (!S.Included.empty() && !S.Included[Requested - S.Rows.data()])
			return false;
		if (S.Selected == Key)
			return true;
		std::string Prepared(Key);
		if ((GetMode() == TCreationMode::Runtime && !AcceptEdit(TPropertyAcceptCause::Navigation)) || !Self)
			return false;
		const auto* RequestedRow = FindRow(Prepared);
		if (!RequestedRow || (!S.Included.empty() && !S.Included[RequestedRow - S.Rows.data()]))
			return false;
		std::unordered_set<std::size_t> Expand;
		for (auto Ancestor = std::string_view(RequestedRow->Parent); !Ancestor.empty();)
		{
			const auto Index = S.Members->Keys.find(Ancestor)->second;
			const auto& Row = S.Rows[Index];
			if (!Row.Expanded)
				Expand.insert(Index);
			Ancestor = Row.Parent;
		}
		std::vector<std::size_t> VisibleRows;
		if (!Expand.empty())
			GridVisible(VisibleRows, S.Rows, S.Members->Keys, S.Included,
				[&](std::size_t I)
				{
					return S.Rows[I].Expanded || Expand.contains(I);
				});
		PrepareArrange();
		if (!Expand.empty())
		{
			for (const auto I : Expand)
				S.Rows[I].Expanded = true;
			S.Visible.swap(VisibleRows);
		}
		S.Selected.swap(Prepared);
		S.Error.clear();
		const auto R = GetRowRect(S.Selected);
		RECT Client{};
		if (R)
		{
			GridRequire(GetClientRect(GetHandle(), &Client) != FALSE, "Grid selection client");
			int Pixels = S.ScrollPixels;
			if (R->Top < 0)
				Pixels += R->Top;
			else if (R->Top + R->Height > Client.bottom)
				Pixels += R->Top + R->Height - Client.bottom;
			if (Pixels != S.ScrollPixels)
				S.ScrollOffset = Detail::GridOffset(Pixels, GetWindowDpi().value());
		}
		Arrange();
		if (!Self)
			return false;
		Invalidate();
		Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Selection } });
		if (Self && GetMode() == TCreationMode::Runtime)
			::Dcl::Detail::ApplicationCallback(
				[&]
				{
					OnSelectionChange_.Invoke();
				});
		return true;
	}

	bool TPropertyGrid::SetExpanded(std::string_view Key, bool Expanded)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		const TComponentRef<TPropertyGrid> Self(*this);
		if (!CheckBinding() || !Self)
			return false;
		const auto* R = FindRow(Key);
		if (!R || !R->IsExpandable())
			throw std::invalid_argument("Grid row is not expandable.");
		std::string Prepared(Key);
		if ((GetMode() == TCreationMode::Runtime && !AcceptEdit(TPropertyAcceptCause::Navigation)) || !Self)
			return false;
		auto& State = *Grid_;
		const auto Found = State.Members->Keys.find(Prepared);
		if (Found == State.Members->Keys.end() || !State.Rows[Found->second].IsExpandable())
			return false;
		const auto Index = Found->second;
		std::vector<std::size_t> VisibleRows;
		if (!State.Included.empty() && !State.Included[Index])
			return false;
		GridVisible(VisibleRows, State.Rows, State.Members->Keys, State.Included,
			[&](std::size_t I)
			{
				return I == Index ? Expanded : State.Rows[I].Expanded;
			});
		const bool SelectParent = std::ranges::none_of(VisibleRows,
			[&](auto I)
			{
				return State.Rows[I].Key == State.Selected;
			});
		PrepareArrange();
		State.Rows[Index].Expanded = Expanded;
		State.Visible.swap(VisibleRows);
		if (SelectParent)
			Grid_->Selected.swap(Prepared);
		Arrange();
		if (!Self)
			return false;
		Invalidate();
		Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
		if (Self && GetMode() == TCreationMode::Runtime)
			::Dcl::Detail::ApplicationCallback(
				[&]
				{
					OnSelectionChange_.Invoke();
				});
		return true;
	}

	bool TPropertyGrid::HasPendingEdit() const
	{
		GetContext().CheckThread();
		return !Grid_->Editing.empty();
	}

	TWinControl* TPropertyGrid::GetEditControl() const
	{
		if (!HasPendingEdit())
			return nullptr;
		const auto* R = FindRow(Grid_->Editing);
		return R && (Grid_->Picking || GridChoice(R->Editor)) ? static_cast<TWinControl*>(Grid_->Choice) : Grid_->Text;
	}

	bool TPropertyGrid::BeginEdit()
	{
		return StartEdit(false);
	}

	bool TPropertyGrid::StartEdit(bool Pick)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		const TComponentRef<TPropertyGrid> Self(*this);
		if (GetMode() != TCreationMode::Runtime || !CheckBinding() || !Self)
			return false;
		auto& S = *Grid_;
		if (S.Accepting)
			return false;
		if (HasPendingEdit())
			return true;
		const auto* Selected = GetSelectedRow();
		if (!Selected || Selected->ReadOnly || Selected->Editor == TPropertyEditorKind::Parent)
			return false;
		const auto RowValue = *Selected;
		const auto* Row = &RowValue;
		if (!GetHandle())
			throw std::logic_error("Grid editing requires a realized control.");
		if (Row->Presentation == TGridFace::Buttons && Row->Editor != TPropertyEditorKind::Dialog)
			return false;
		const auto Kind = Pick ? TPropertyEditorKind::Choice : Row->Editor;
		std::string Key(Row->Key);
		const std::wstring Text(Row->Mixed ? L"" : Row->Value);
		std::vector<TMetadataChoice> Choices;
		const auto Serial = S.BindingSerial, Generation = S.Generation;
		if (Generation > UINT64_MAX - 2)
			throw std::overflow_error("Property grid editor generation exhausted.");
		auto Lease = PrepareBoundEdit(Key, Generation + 1);
		const auto Current = [&]
		{
			return Self && S.BindingSerial == Serial && S.Generation == Generation;
		};
		const auto EditingCurrent = [&]
		{
			return Self && S.BindingSerial == Serial && S.Generation == Generation + 1 && S.Editing == Key;
		};
		const bool HadEditors = static_cast<bool>(S.Editors);
		try
		{
			if (GridChoice(Kind))
			{
				Choices = Pick ? Row->Choices : ResolveChoices(Key);
				if (!Current())
					return false;
				if (Choices.empty())
					throw std::invalid_argument("No common valid choices are available.");
			}
			PrepareEditors();
			if (!Current())
				return false;
			if (GridChoice(Kind))
			{
				std::vector<std::wstring_view> Labels(0);
				Labels.reserve(Choices.size());
				std::optional<std::size_t> Choice;
				for (std::size_t I = 0; I < Choices.size(); ++I)
				{
					Labels.push_back(Choices[I].Label);
					if (!Row->Mixed &&
						((Pick || Kind == TPropertyEditorKind::Reference) ? Choices[I].Token == Row->ChoiceToken : Choices[I].Label == Row->Value))
						Choice = I;
				}
				S.Choice->Previews = Row->ChoicePreviews;
				S.Choice->SetItems(Labels, Choice);
			}
			else
			{
				S.Text->ReadOnly = Kind == TPropertyEditorKind::Dialog;
				S.Text->SetTextHint(Row->CueText);
				S.Text->SetText(Text);
			}
			GridRequire(::Dcl::Detail::SetModalPublicationSubclass<EditorProcedure>(
							S.Text->GetHandle(), GridEditorSubclass, reinterpret_cast<DWORD_PTR>(this)) != FALSE,
				"Grid text association");
			GridRequire(::Dcl::Detail::SetModalPublicationSubclass<EditorProcedure>(
							S.Choice->GetHandle(), GridEditorSubclass, reinterpret_cast<DWORD_PTR>(this)) != FALSE,
				"Grid choice association");
			if (GridChoice(Kind))
				S.Choice->Install();
			if (!Current())
				return false;
			Measure();
			PrepareArrange();
			if (!Current())
				return false;
			S.Picking = Pick;
			S.Editing = Key;
			++S.Generation;
			++S.Meaning;
			S.EditLease = std::move(Lease);
			S.EditingChoices = std::move(Choices);
			S.Changed = false;
			S.Error.clear();
			Arrange();
			if (!EditingCurrent())
				return false;
			const bool Listening = UiaClientsAreListening() != FALSE;
			if (Listening)
			{
				const auto Editors =
					Detail::TPropertyGridAccessibilityAccess::Editors(*this, Detail::TPropertyGridAccessibilityAccess::Selected(*this));
				for (const auto& Editor : Editors)
				{
					(void)Detail::TNativeAccessibilityAccess::PrepareObservedReference(*this, { Editor, 0 }, Listening);
					if (!Self || S.BindingSerial != Serial || S.Generation != Generation + 1 || S.Editing != Key)
						return false;
				}
			}
			if (GridChoice(Kind))
				S.Choice->Visible = true;
			else
			{
				S.Text->Visible = true;
				if (!EditingCurrent())
					return false;
				S.Text->SelectAll();
				if (!EditingCurrent())
					return false;
				if (Row->HasDialogButton())
					S.Dialog->Visible = true;
			}
			if (!EditingCurrent())
				return false;
			Detail::TFormAccess::Focus(*this, GetEditControl()->GetHandle());
			if (!EditingCurrent())
				return false;
			Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
			if (!EditingCurrent())
				return false;
		}
		catch (...)
		{
			if (Self && S.BindingSerial == Serial && (S.Generation == Generation || (S.Generation == Generation + 1 && S.Editing == Key)))
			{
				if (HadEditors)
					CloseEditor();
				else
				{
					S.Picking = false;
					S.Editing.clear();
					++S.Generation;
					++S.Meaning;
					S.Changed = false;
					S.Editors.reset();
					S.Text = nullptr;
					S.Choice = nullptr;
					S.Dialog = nullptr;
				}
			}
			throw;
		}
		if (Kind == TPropertyEditorKind::Dialog)
		{
			try
			{
				OpenDialog();
			}
			catch (...)
			{
				if (Self)
					CloseEditor();
				throw;
			}
		}
		return true;
	}

	void TPropertyGrid::CloseEditor()
	{
		auto& S = *Grid_;
		if (!S.Editors)
			return;
		const TComponentRef<TPropertyGrid> Self(*this);
		const auto Serial = S.BindingSerial;
		const auto Before = S.Generation;
		std::visit(
			[](const auto& Ref)
			{
				if (auto* Active = Ref.Get())
					Active->Abort();
			},
			S.ActiveDialog);
		if (!Self || S.BindingSerial != Serial || S.Generation != Before)
			return;
		const auto Focus = GetFocus();
		const bool RestoreFocus = Focus &&
			(Focus == S.Text->GetHandle() || IsChild(S.Text->GetHandle(), Focus) || Focus == S.Choice->GetHandle() ||
				IsChild(S.Choice->GetHandle(), Focus) || Focus == S.Dialog->GetHandle());
		for (auto* Editor : std::array<TWinControl*, 3>{ S.Text, S.Choice, S.Dialog })
			Detail::RetireGridEditor(*Editor);
		S.Picking = false;
		S.Editing.clear();
		const auto Generation = ++S.Generation;
		++S.Meaning;
		S.EditLease.reset();
		S.EditingChoices.clear();
		S.Changed = false;
		const auto Current = [&]
		{
			return Self && S.BindingSerial == Serial && S.Generation == Generation;
		};
		S.Choice->SetDroppedDown(false);
		if (!Current())
			return;
		// Closing has published the new edit generation. Hide the editors together
		// and report any failure arranging the resulting view through the session.
		const auto Session = Detail::TPropertyGridAccess::Session(*this);
		{
			++Session->LayoutBatchDepth;

			struct TLayoutHold
			{
				Detail::TNativeSession& Session;

				~TLayoutHold()
				{
					--Session.LayoutBatchDepth;
				}
			} Hold{ *Session };

			S.Choice->Visible = false;
			if (Current())
				S.Text->Visible = false;
			if (Current())
				S.Dialog->Visible = false;
		}
		Detail::TApplicationFailureScope Applications;
		try
		{
			Detail::TLayoutAccess::Drain(*Session);
		}
		catch (...)
		{
			if (Detail::TApplicationFailureScope::CurrentError())
				throw;
			Session->ReportDeferred(std::current_exception(), TDeferredFailureSource::ControlViews);
		}
		if (Current() && RestoreFocus)
			Detail::TFormAccess::Focus(*this, GetHandle());
		if (Current())
			Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Structure } });
	}

	void TPropertyGrid::CancelEdit()
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		if (GetMode() != TCreationMode::Runtime || !HasPendingEdit())
			return;
		const TComponentRef<TPropertyGrid> Self(*this);
		const auto Serial = Grid_->BindingSerial, Generation = Grid_->Generation;
		CloseEditor();
		if (!Self || Grid_->BindingSerial != Serial || Grid_->Generation != Generation + 1)
			return;
		Grid_->Error.clear();
		Invalidate();
		Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
		if (!Self || Grid_->BindingSerial != Serial || Grid_->Generation != Generation + 1)
			return;
		::Dcl::Detail::ApplicationCallback(
			[&]
			{
				OnSelectionChange_.Invoke();
			});
	}

	void TPropertyGrid::EditorChanged()
	{
		if (HasPendingEdit())
			Grid_->Changed = true;
	}

	bool TPropertyGrid::AcceptEdit(TPropertyAcceptCause Cause)
	{
		return ApplyEdit(Cause, nullptr);
	}

	bool TPropertyGrid::ApplyEdit(TPropertyAcceptCause Cause, const TPropertyGridEdit* Direct)
	{
		TDispatchScope Scope(GetContext());
		CheckMutable();
		const TComponentRef<TPropertyGrid> Self(*this);
		if (GetMode() != TCreationMode::Runtime || !CheckBinding() || !Self)
			return false;
		auto& S = *Grid_;
		if (!Direct && !HasPendingEdit())
			return true;
		if (S.Accepting || (Direct && (HasPendingEdit() || S.Selected != Direct->Key)))
			return false;
		const auto* Found = FindRow(Direct ? Direct->Key : S.Editing);
		if (!Found)
			throw std::logic_error("Pending grid row disappeared.");
		auto RowValue = *Found;
		if (!Direct)
			RowValue.Choices = S.EditingChoices;
		const auto* Row = &RowValue;
		TPropertyGridEdit Edit = Direct ? *Direct : TPropertyGridEdit{};
		Edit.Key = Row->Key;
		Edit.Cause = Cause;
		const auto Generation = S.Generation;
		auto Serial = S.BindingSerial;
		bool Discarded = false;
		const auto RowId = S.Members->Rows[S.Members->Keys.at(Edit.Key)];
		const auto Current = [&]
		{
			if (!Self || S.BindingSerial != Serial || S.Generation != Generation + (Discarded ? 1 : 0) ||
				(Direct ? S.Selected != Edit.Key || !S.Editing.empty()
						: Discarded ? !S.Editing.empty()
									: S.Editing != Edit.Key))
				return false;
			const auto At = S.Members->Keys.find(Edit.Key);
			return At != S.Members->Keys.end() && S.Members->Rows[At->second] == RowId;
		};
		const auto Error = [&](std::wstring Message)
		{
			if (!Current())
				return false;
			S.Error = std::move(Message);
			Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ 0, TAccessibleChangeKind::Properties } });
			if (Current())
				::Dcl::Detail::ApplicationCallback(
					[&]
					{
						OnError_.Invoke();
					});
			if (Direct || !Current() || Discarded || !IsWindowVisible(GetHandle()))
				return false;
			auto* Owner = Detail::TFormAccess::DpiRoot(*this);
			if (!Owner)
				return false;
			auto Dialog = MakeComponent<TTaskDialog>(TConstructionContext(GetContext()));
			Dialog->Caption = std::wstring(Owner->GetCaption());
			Dialog->Title = L"Invalid property value";
			Dialog->Text = S.Error;
			Dialog->MainIcon = TTaskDialogIcon::Error;
			Dialog->CommonButtons = TDCBF_OK_BUTTON | TDCBF_CANCEL_BUTTON;
			S.Accepting = true;
			try
			{
				Dialog->Execute(*Owner);
			}
			catch (...)
			{
				if (Self)
					S.Accepting = false;
				throw;
			}
			if (!Self)
				return false;
			S.Accepting = false;
			if (!Current())
				return false;
			if (Dialog->GetModalResult() == IDCANCEL)
			{
				CancelEdit();
				return true;
			}
			const auto Editor = GetEditControl()->GetHandle();
			Detail::TFormAccess::Focus(*this, Editor);
			if (Current() && !S.Picking && !GridChoice(Row->Editor))
				SendMessageW(Editor, EM_SETSEL, 0, -1);
			return false;
		};
		if (!Direct)
		{
			if (!S.Picking && Row->Editor == TPropertyEditorKind::Dialog)
			{
				if (S.DialogLease)
					return false;
				if (Cause == TPropertyAcceptCause::Focus || Cause == TPropertyAcceptCause::Navigation)
				{
					CloseEditor();
					Invalidate();
					return true;
				}
				OpenDialog();
				return !HasPendingEdit();
			}
			if (Row->Mixed && !S.Changed && Cause != TPropertyAcceptCause::Enter)
			{
				CloseEditor();
				Invalidate();
				return true;
			}
			if (S.Picking || GridChoice(Row->Editor))
			{
				Edit.Choice = S.Choice->GetCurrentIndex();
				if (!Current())
					return false;
				if (Edit.Choice)
				{
					Edit.Text = Row->Choices.at(*Edit.Choice).Token;
					if (S.Picking)
					{
						if (Row->Preview == TPropertyPreview::Color)
							Edit.DialogValue = Row->ChoicePreviews.at(*Edit.Choice).Color;
						else
							Edit.DialogValue = std::stoll(Edit.Text);
					}
				}
			}
			else
			{
				Edit.Text = S.Text->GetEditText();
				if (!Current())
					return false;
				const auto Status = S.Text->GetEditStatus();
				if (!Current())
					return false;
				if (Status != TTextEditStatus::Ready)
					return Error(Row->Name + L": finish valid, untruncated input before accepting this property.");
			}
			if ((S.Picking || GridChoice(Row->Editor)) && !Edit.Choice)
				return Error(Row->Name + L": choose a value.");
		}
		if (Row->Presentation == TGridFace::CheckBox && Edit.Text != L"true" && Edit.Text != L"false")
			return Error(Row->Name + L": choose true or false.");
		if (Row->Presentation == TPropertyGridPresentation::Slider && !ValidGridPosition(*Row, Edit.Text))
			return Error(Row->Name + L": choose a value in range on a valid step.");
		const bool Bound = S.Target.GetIdentity() != 0;
		bool Changed = true;
		S.Accepting = true;
		TPropertyAcceptResult Result;
		try
		{
			if (Direct && Bound)
			{
				auto Lease = PrepareBoundEdit(Edit.Key, Generation);
				if (!Current())
				{
					if (Self)
						S.Accepting = false;
					return false;
				}
				S.EditLease = std::move(Lease);
			}
			Result = Bound ? AcceptBoundValue(Edit, Changed, Serial, Discarded)
						   : Detail::ApplicationCallback(
								 [&]
								 {
									 return AcceptValue(Edit);
								 });
		}
		catch (...)
		{
			if (Self)
			{
				S.Accepting = false;
				if (Direct && S.Generation == Generation)
					S.EditLease.reset();
			}
			throw;
		}
		if (!Self)
			return false;
		S.Accepting = false;
		if (Direct && S.Generation == Generation)
			S.EditLease.reset();
		if (!Current())
			return false;
		if (!Result.Accepted)
			return Error(std::move(Result.Error));
		if (Discarded)
			return false;
		if (!Direct)
			CloseEditor();
		S.Error.clear();
		Invalidate();
		if (Direct)
			Detail::TAccessibilityAccess::Changed(*this, std::array{ TAccessibleChange{ RowId, TAccessibleChangeKind::Properties } });
		if (!Self || S.BindingSerial != Serial || S.Generation != Generation + (Direct ? 0 : 1))
			return false;
		if (Changed)
			::Dcl::Detail::ApplicationCallback(
				[&]
				{
					OnAccepted_.Invoke();
				});
		return true;
	}

	namespace
	{
		struct TPropertyValueText
		{
			std::wstring operator()(const TTrendSeries& Value) const
			{
				return std::to_wstring(Value.size()) + L" series";
			}

			std::wstring operator()(const TOptionalTrendReferenceLine& Value) const
			{
				return MetadataValueText(TMetadataValue{ Value });
			}

			std::wstring operator()(const TTrendScale& Value) const
			{
				return Value.Mode == TTrendScaleMode::Fixed ? L"Fixed" : L"Automatic";
			}

			std::wstring operator()(const TGestureDefinitions& V) const
			{
				return std::to_wstring(V.GetCount()) + L" entries";
			}

			std::wstring operator()(const TDataGridColumns& V) const
			{
				return std::to_wstring(V.GetCount()) + L" columns";
			}

			std::wstring operator()(const THeaderSections& V) const
			{
				return std::to_wstring(V.GetCount()) + L" entries";
			}

			std::wstring operator()(const TValueItemProps& V) const
			{
				return std::to_wstring(V.GetCount()) + L" entries";
			}

			std::wstring operator()(const TGridTracks& V) const
			{
				return std::to_wstring(V.GetCount()) + L" tracks";
			}

			std::wstring operator()(const TButtonEntryEdits& V) const
			{
				return std::to_wstring(V.GetCount()) + L" entries";
			}

			std::wstring operator()(const TCoolBandEdits& V) const
			{
				return std::to_wstring(V.GetCount()) + L" bands";
			}

			std::wstring operator()(const TGridCellsEditValue& V) const
			{
				return std::to_wstring(V.Columns) + L" × " + std::to_wstring(V.Rows);
			}

			std::wstring operator()(const TGridChildEdits& V) const
			{
				return std::to_wstring(V.GetCount()) + L" controls";
			}

			std::wstring operator()(const TComboExEditValue& V) const
			{
				return std::to_wstring(V.Items.GetCount()) + L" items";
			}

			std::wstring operator()(const TCheckedItemsEditValue& V) const
			{
				return std::to_wstring(V.Items.GetCount()) + L" items";
			}

			std::wstring operator()(const TCivilPropertyValue& V) const
			{
				return MetadataValueText(TMetadataValue{ V });
			}

			std::wstring operator()(const TPenValue& V) const
			{
				return MetadataValueText(TMetadataValue{ V });
			}

			std::wstring operator()(const TBrushValue& V) const
			{
				return MetadataValueText(TMetadataValue{ V });
			}

			std::wstring operator()(const TAccessibleText& V) const
			{
				return MetadataValueText(TMetadataValue{ V });
			}

			std::wstring operator()(const TStringList& V) const
			{
				return std::to_wstring(V.GetCount()) + L" items";
			}

			std::wstring operator()(const TImageListEditValue& V) const
			{
				return std::to_wstring(V.Images.GetCount()) + L" images";
			}

			std::wstring operator()(std::int64_t V) const
			{
				return std::to_wstring(V);
			}

			std::wstring operator()(const TStatusBarPanelCollection& V) const
			{
				return std::to_wstring(V.GetCount()) + L" panels";
			}

			std::wstring operator()(const TListDataEditValue& V) const
			{
				return std::to_wstring(V.Columns.GetCount()) + L" columns; " + std::to_wstring(V.Items.GetCount()) + L" items; " +
					std::to_wstring(V.Groups.GetCount()) + L" groups";
			}

			std::wstring operator()(const TFileDialogFilterEditValue& V) const
			{
				return std::to_wstring(V.Filters.GetCount()) + L" filters; configured " + std::to_wstring(V.FilterIndex);
			}

			std::wstring operator()(const TFontValue& V) const
			{
				return MetadataValueText(TMetadataValue{ V });
			}

			std::wstring operator()(const TColorValue& V) const
			{
				return MetadataValueText(TMetadataValue{ V });
			}
		};
	}

	TPropertyAcceptResult TPropertyGrid::AcceptValue(const TPropertyGridEdit& Edit)
	{
		return Detail::FrameworkCallback(
			[&]() -> TPropertyAcceptResult
			{
				std::vector<TMetadataChoice> Choices;
				const auto* CurrentRow = FindRow(Edit.Key);
				if (CurrentRow && GridChoice(CurrentRow->Editor))
				{
					const auto Expected = HasPendingEdit() ? Grid_->EditingChoices : CurrentRow->Choices;
					Choices = ResolveChoices(Edit.Key);
					if (Choices != Expected)
						return { false, L"The property choices changed; select the property again." };
					if (!Edit.Choice || *Edit.Choice >= Choices.size() || Choices[*Edit.Choice].Token != Edit.Text)
						return { false, L"The selected property choice is unavailable." };
				}
				for (auto& Row : Grid_->Rows)
					if (Row.Key == Edit.Key)
					{
						if (Edit.DialogValue)
						{
							auto Prepared = *Edit.DialogValue;
							auto Text = std::visit(TPropertyValueText{}, Prepared);
							static_assert(std::is_nothrow_move_assignable_v<TPropertyDialogValue>);
							if (const auto* Color = std::get_if<TColorValue>(&Prepared))
							{
								if (!Edit.Choice && !Row.ChoicePreviews.empty())
								{
									const auto Match = std::ranges::find(Row.ChoicePreviews, *Color, &TPropertyChoicePreview::Color);
									if (Match == Row.ChoicePreviews.end())
										Row.ChoiceToken.clear();
									else
										Row.ChoiceToken = Row.Choices[Match - Row.ChoicePreviews.begin()].Token;
								}
								Row.PreviewColor = *Color;
							}
							Row.DialogValue = std::move(Prepared);
							Row.Value.swap(Text);
						}
						else
						{
							auto Text = Edit.Choice ? Choices.at(*Edit.Choice).Label : Edit.Text;
							auto Token = Row.Editor == TPropertyEditorKind::Reference ? Edit.Text : Row.ChoiceToken;
							Row.Value.swap(Text);
							Row.ChoiceToken.swap(Token);
						}
						if (Edit.Choice && !Row.ChoicePreviews.empty())
						{
							const auto& Preview = Row.ChoicePreviews.at(*Edit.Choice);
							Row.PreviewColor = Preview.Color;
							Row.PreviewImage = Preview.Image;
							Row.ChoiceToken = Edit.Text;
							if (Row.Editor == TPropertyEditorKind::Dialog)
								Row.Value = Row.Choices[*Edit.Choice].Label;
						}
						Row.Mixed = false;
						return {};
					}
				return { false, L"The edited property row no longer exists." };
			});
	}

	DCL_BEGIN_COLD_CODE
#include "property_dialog.inc"
	DCL_END_COLD_CODE

	TEvent<>& TPropertyGrid::GetOnSelectionChange() noexcept
	{
		return OnSelectionChange_;
	}

	TEvent<>& TPropertyGrid::GetOnAccepted() noexcept
	{
		return OnAccepted_;
	}

	TEvent<TPropertyGridRowImage&>& TPropertyGrid::GetOnGetRowImage() noexcept
	{
		return OnGetRowImage_;
	}

	TEvent<const TPropertyGridButtonClick&>& TPropertyGrid::GetOnButtonClick() noexcept
	{
		return OnButtonClick_;
	}

	TEvent<>& TPropertyGrid::GetOnError() noexcept
	{
		return OnError_;
	}

	namespace
	{
		using TGridTheme = std::unique_ptr<std::remove_pointer_t<HTHEME>, decltype(&CloseThemeData)>;

		void GridFill(HDC Dc, const RECT& Area, COLORREF Color)
		{
			SetDCBrushColor(Dc, Color);
			FillRect(Dc, &Area, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
		}

		// Members count their non-category ancestors; category rows share the first level.
		unsigned GridDepth(const TPropertyGrid& Grid, const TPropertyGridRow& Row)
		{
			unsigned Depth = 0;
			for (auto ParentKey = std::string_view(Row.Parent); !ParentKey.empty();)
			{
				const auto& Parent = *Grid.FindRow(ParentKey);
				if (!GridCategoryRow(Parent))
					++Depth;
				ParentKey = Parent.Parent;
			}
			return Depth;
		}

		int GridNameIndent(const TPropertyGrid& Grid, const TPropertyGridRow& Row, int Gutter, int Divider)
		{
			if (GridCategoryRow(Row))
				return Gutter;
			return static_cast<int>(std::min<std::int64_t>(static_cast<std::int64_t>(GridDepth(Grid, Row) + 1) * Gutter, Divider));
		}

		// Draws an image into Box, scaled to fit with its aspect ratio kept.
		void GridPaintImage(HDC Dc, const TImageAsset& Image, const RECT& Box)
		{
			const auto& Source = Image.GetVariant(Image.GetVariantCount() - 1);
			const int BoxWidth = Box.right - Box.left;
			const int BoxHeight = Box.bottom - Box.top;
			if (BoxWidth <= 0 || BoxHeight <= 0)
				return;
			const auto Scale = std::min(static_cast<double>(BoxWidth) / Source.GetWidth(), static_cast<double>(BoxHeight) / Source.GetHeight());
			const int Width = std::max(1, static_cast<int>(Source.GetWidth() * Scale));
			const int Height = std::max(1, static_cast<int>(Source.GetHeight() * Scale));
			auto Raster = Detail::ConsumerRaster(Source, TImageColorDepth::Color32, { Width, Height });
			auto& Pixels = Raster.Data.Pixels;
			for (std::size_t Pixel = 0; Pixel + 3 < Pixels.size(); Pixel += 4)
			{
				const auto Alpha = std::to_integer<unsigned>(Pixels[Pixel + 3]);
				for (std::size_t Channel = 0; Channel < 3; ++Channel)
				{
					const auto Value = std::to_integer<unsigned>(Pixels[Pixel + Channel]);
					Pixels[Pixel + Channel] = static_cast<std::byte>((Value * Alpha + 127) / 255);
				}
			}
			const auto Bitmaps = Detail::ImageColorBitmap(Raster.Data);
			const std::unique_ptr<std::remove_pointer_t<HDC>, decltype(&DeleteDC)> Memory(CreateCompatibleDC(Dc), DeleteDC);
			GridRequire(Memory != nullptr, "Grid image preview");
			const auto Previous = SelectObject(Memory.get(), Bitmaps.Bitmap);
			const BLENDFUNCTION Blend{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
			const int X = Box.left + (BoxWidth - Width) / 2;
			const int Y = Box.top + (BoxHeight - Height) / 2;
			GdiAlphaBlend(Dc, X, Y, Width, Height, Memory.get(), 0, 0, Width, Height, Blend);
			SelectObject(Memory.get(), Previous);
		}
	}

	// Rows follow the categorized property sheet look: a one-pixel line above each
	// row, an outline gutter with expand glyphs, the selection on the name cell
	// only, values that differ from their default in bold, swatches before color
	// and image values, and the editor button on the selected row.
	void TPropertyGrid::Paint(HDC Dc, const RECT& Clip)
	{
		const TComponentRef<TPropertyGrid> Self(*this);
		(void)CheckBinding();
		if (!Self)
			return;
		Detail::FrameworkCallback(
			[&]
			{
				auto& S = *Grid_;
				if (!S.Measured)
				{
					Measure();
					Arrange();
				}
				RECT Client{};
				GridRequire(GetClientRect(GetHandle(), &Client) != FALSE, "Grid paint bounds");
				const auto Dpi = GetWindowDpi().value();
				const auto Length = [&](int Value)
				{
					return Detail::GridLengthPixels(Value, Dpi);
				};
				const int Divider = std::clamp(Length(S.Divider), 0, static_cast<int>(Client.right));
				// Text has a known solid fill. Opaque GDI text avoids destination-readback
				// ClearType blending differences between window and memory DCs.
				const auto Content = Detail::TNativeThemeAccess::View(*this);
				const auto Background = Content->Background->GetProjection().Color;
				const auto TextColor = GetEnabled() ? Content->Text->GetProjection().Color : Content->DisabledText->GetProjection().Color;
				SetBkMode(Dc, OPAQUE);
				SetBkColor(Dc, Background);
				if (S.Visible.empty())
				{
					RECT Empty = Client;
					Empty.left += Length(4);
					Empty.top += Length(4);
					const auto Text = GetCaption();
					::SetTextColor(Dc, ::Dcl::SystemColor(COLOR_GRAYTEXT));
					DrawTextW(Dc, Text.data(), static_cast<int>(Text.size()), &Empty, DT_WORDBREAK | DT_NOPREFIX);
					return;
				}
				RECT Paint{};
				if (!IntersectRect(&Paint, &Clip, &Client))
					return;
				const auto Font = Detail::TNativeFontAccess::Select(*this, Dc);
				const auto Regular = GetCurrentObject(Dc, OBJ_FONT);
				LOGFONTW BoldFace{};
				GridRequire(GetObjectW(Regular, sizeof(BoldFace), &BoldFace) != 0, "Grid font face");
				BoldFace.lfWeight = FW_BOLD;
				const std::unique_ptr<std::remove_pointer_t<HFONT>, decltype(&DeleteObject)> Bold(CreateFontIndirectW(&BoldFace), DeleteObject);
				GridRequire(Bold != nullptr, "Grid bold font");
				S.Glyphs.Prepare(Detail::TNativeThemeAccess::Pool(*this), Dpi);
				const TGridTheme Button(::Dcl::Detail::OpenColorThemeForDpi(GetHandle(), L"BUTTON", Dpi.GetValue()), CloseThemeData);
				std::optional<Detail::TNativeThemeLease> ButtonPart, TrackPart;
				const auto Theme = [&](bool Track) -> HTHEME
				{
					auto& Lease = Track ? TrackPart : ButtonPart;
					if (!Lease)
					{
						const bool Dark = Detail::DarkModeEnabled();
						const auto* Name =
							Track ? (Dark ? L"DarkMode_Explorer::Trackbar" : L"Trackbar") : (Dark ? L"DarkMode_Explorer::Button" : L"Button");
						Lease = Detail::TNativeThemeAccess::Pool(*this).Prepare(Dpi, Name, Detail::TNativeThemeLookup::OptionalExact);
					}
					return *Lease ? (*Lease)->GetHandle() : nullptr;
				};
				const auto LineColor = ::Dcl::SystemColor(COLOR_INACTIVEBORDER);
				const auto Focus = GetFocus();
				const bool Focused = Focus && (Focus == GetHandle() || IsChild(GetHandle(), Focus));
				const int Gutter = Length(21);
				const auto Text = [&](std::wstring_view Value, RECT Area, COLORREF Color, COLORREF Fill, bool Strong)
				{
					SelectObject(Dc, Strong ? static_cast<HGDIOBJ>(Bold.get()) : Regular);
					::SetTextColor(Dc, Color);
					SetBkColor(Dc, Fill);
					DrawTextW(Dc, Value.data(), static_cast<int>(Value.size()), &Area, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
				};
				std::optional<TNativeImageView> Images;
				if (const auto Source = GetImages())
					Images.emplace(Source.Get()->AcquireNativeView(Dpi));
				const auto DrawName = [&](const TPropertyGridRow& Row, RECT Area, COLORREF Color, COLORREF Fill, bool Category)
				{
					if (Images)
					{
						const auto Size = Images->GetPixelSize();
						if (Row.ImageIndex >= 0 && Row.ImageIndex < ImageList_GetImageCount(Images->GetHandle()))
						{
							const auto Saved = SaveDC(Dc);
							GridRequire(Saved != 0, "Grid image clip");
							IntersectClipRect(Dc, Area.left, Area.top, Area.right, Area.bottom);
							IMAGELISTDRAWPARAMS Item{ sizeof(Item) };
							Item.himl = Images->GetHandle();
							Item.i = Row.ImageIndex;
							Item.hdcDst = Dc;
							Item.x = Area.left;
							Item.y = (Area.top + Area.bottom - Size.Height) / 2;
							Item.rgbBk = CLR_NONE;
							Item.rgbFg = ::Dcl::SystemColor(COLOR_HIGHLIGHT);
							Item.fStyle = ILD_TRANSPARENT;
							if (!GetEnabled())
								Item.fState = ILS_SATURATE;
							else if (!Category && Focused && Row.Key == S.Selected)
								Item.fStyle |= ILD_SELECTED;
							const auto Drawn = ImageList_DrawIndirect(&Item);
							RestoreDC(Dc, Saved);
							GridRequire(Drawn != FALSE, "Grid row image");
						}
						Area.left += Size.Width + Length(3);
					}
					if (Area.left < Area.right)
						Text(Row.Name, Area, Color, Fill, Category);
				};
				const auto First = static_cast<std::size_t>((std::int64_t{ S.ScrollPixels } + Paint.top) / S.Height);
				const auto End =
					std::min(S.Visible.size(), static_cast<std::size_t>((std::int64_t{ S.ScrollPixels } + Paint.bottom + S.Height - 1) / S.Height));
				for (auto Position = First; Position < End; ++Position)
				{
					const auto& Row = S.Rows[S.Visible[Position]];
					const int Top = static_cast<int>(Position) * S.Height - S.ScrollPixels;
					const int Bottom = Top + S.Height;
					const int ContentTop = Top + 1;
					const bool Category = GridCategoryRow(Row);
					const int Indent = GridNameIndent(*this, Row, Gutter, Divider);
					const auto Id = S.Members->Rows[S.Visible[Position]];
					GridFill(Dc, { 0, Top, Client.right, ContentTop }, Category ? ::Dcl::SystemColor(COLOR_3DFACE) : LineColor);
					GridFill(Dc, { 0, ContentTop, Category ? Client.right : Indent, Bottom }, LineColor);
					if (Row.IsExpandable())
						S.Glyphs.Draw(
							Dc, { Indent - Gutter, ContentTop, Indent, Bottom }, Paint, Row.Expanded, S.Hot.Chevron && S.Hot.Row == Id, TextColor);
					if (Category)
					{
						DrawName(
							Row, { Gutter + Length(3), ContentTop, Client.right, Bottom }, ::Dcl::SystemColor(COLOR_WINDOWTEXT), LineColor, true);
						continue;
					}
					const bool Selected = Row.Key == S.Selected;
					const auto NameFill = !Selected ? Background : Focused ? ::Dcl::SystemColor(COLOR_HIGHLIGHT) : LineColor;
					// A read-only group still opens its members, so only read-only values gray their name.
					const bool GrayName = Row.ReadOnly && Row.Editor != TPropertyEditorKind::Parent;
					const auto NameColor = Selected && Focused ? ::Dcl::SystemColor(COLOR_HIGHLIGHTTEXT)
						: GrayName                             ? ::Dcl::SystemColor(COLOR_GRAYTEXT)
															   : TextColor;
					GridFill(Dc, { Indent, ContentTop, Divider, Bottom }, NameFill);
					GridFill(Dc, { Divider, ContentTop, GridCoordinate(static_cast<std::int64_t>(Divider) + 1, Client.right), Bottom }, LineColor);
					GridFill(
						Dc, { GridCoordinate(static_cast<std::int64_t>(Divider) + 1, Client.right), ContentTop, Client.right, Bottom }, Background);
					DrawName(Row, { Indent + Length(3), ContentTop, Divider - Length(2), Bottom }, NameColor, NameFill, false);
					int ValueLeft = Divider + Length(3);
					int ValueRight = Client.right - Length(2);
					const bool Editing = Row.Key == S.Editing;
					if (Selected && !Editing && !Row.ReadOnly && Row.Presentation != TGridFace::CheckBox &&
						(Row.Presentation != TGridFace::Buttons || Row.Editor == TPropertyEditorKind::Dialog) &&
						(GridChoice(Row.Editor) || Row.HasDialogButton()))
					{
						const RECT Cell{ Divider + 1, ContentTop, Client.right, Bottom };
						RECT Box = Cell;
						Box.left = std::max(Cell.left, Cell.right - (S.Height - 1));
						if (GridChoice(Row.Editor))
						{
							Box = Detail::GridDropButton(GetHandle(), Cell);
							Detail::DrawGridDropButton(GetHandle(), Dc, Box, false);
						}
						else
						{
							if (Button)
								DrawThemeBackground(Button.get(), Dc, BP_PUSHBUTTON, PBS_NORMAL, &Box, nullptr);
							else
							{
								RECT Native = Box;
								DrawFrameControl(Dc, &Native, DFC_BUTTON, DFCS_BUTTONPUSH);
							}
							SetBkMode(Dc, TRANSPARENT);
							RECT Caption = Box;
							SelectObject(Dc, Regular);
							::SetTextColor(Dc, ::Dcl::SystemColor(COLOR_BTNTEXT));
							DrawTextW(Dc, L"...", 3, &Caption, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
							SetBkMode(Dc, OPAQUE);
						}
						ValueRight = Box.left;
						if (Row.Editor == TPropertyEditorKind::Dialog && !Row.ChoicePreviews.empty())
						{
							RECT Pick = Cell;
							Pick.right = Box.left;
							Pick = Detail::GridDropButton(GetHandle(), Pick);
							Detail::DrawGridDropButton(GetHandle(), Dc, Pick, false);
							ValueRight = Pick.left;
						}
					}
					if (Row.Preview != TPropertyPreview::None && !Row.Mixed)
					{
						const RECT Swatch{ Divider + Length(2), ContentTop + 1, Divider + Length(22), Bottom - 1 };
						PaintGridPreview(Dc, Swatch, Row.PreviewColor, Row.PreviewImage);
						ValueLeft = Divider + Length(29);
					}
					if (!Editing && Row.Presentation != TGridFace::Default)
					{
						const bool Disabled = Row.ReadOnly || !GetEnabled();
						for (std::size_t I = 0; I < std::max<std::size_t>(1, Row.Buttons.size()); ++I)
						{
							auto R = GridPartRect(Row, { Divider + 1, ContentTop, Client.right, Bottom }, I, Dpi.GetValue());
							if (IsRectEmpty(&R))
								continue;
							const TGridPart Part{ Id, I };
							const bool Hot = S.Hot == Part, Down = S.Pressed == Part;
							const auto Handle = Theme(Row.Presentation == TGridFace::Slider);
							if (Row.Presentation == TGridFace::CheckBox)
							{
								ValueLeft = R.right + Length(2);
								const auto State = (Row.Mixed                 ? CBS_MIXEDNORMAL
														   : GridBoolean(Row) ? CBS_CHECKEDNORMAL
																			  : CBS_UNCHECKEDNORMAL) +
									(Disabled      ? 3
											: Down ? 2
											: Hot  ? 1
												   : 0);
								SIZE Size{};
								if (!Handle || FAILED(GetThemePartSize(Handle, Dc, BP_CHECKBOX, State, nullptr, TS_DRAW, &Size)))
									Size = { Length(13), Length(13) };
								const LONG Side = std::min({ Size.cx, Size.cy, R.bottom - R.top, R.right - R.left });
								R.left += (R.right - R.left - Side) / 2;
								R.top += (R.bottom - R.top - Side) / 2;
								R.right = R.left + Side;
								R.bottom = R.top + Side;
								if (!Handle || FAILED(DrawThemeBackground(Handle, Dc, BP_CHECKBOX, State, &R, &Paint)))
									DrawFrameControl(Dc, &R, DFC_BUTTON,
										(Row.Mixed ? DFCS_BUTTON3STATE : DFCS_BUTTONCHECK) | ((Row.Mixed || GridBoolean(Row)) ? DFCS_CHECKED : 0) |
											(Disabled ? DFCS_INACTIVE : 0));
							}
							else if (Row.Presentation == TGridFace::Slider)
							{
								ValueLeft = R.right + Length(5);
								const int Mid = (R.top + R.bottom) / 2;
								const LONG Half = std::min<LONG>((R.right - R.left) / 2, Length(5));
								const RECT Track{ R.left + Half, Mid - Length(2), R.right - Half, Mid + Length(2) };
								if (!Handle || FAILED(DrawThemeBackground(Handle, Dc, TKP_TRACK, TRS_NORMAL, &Track, &Paint)))
									GridFill(Dc, Track, LineColor);
								if (!Row.Mixed)
								{
									const double Fraction = (double(*GridInteger(Row.Value)) - Row.Min) / (double(Row.Max) - Row.Min);
									const auto X = Track.left + static_cast<LONG>(std::round(Fraction * (Track.right - Track.left)));
									const auto State = Disabled ? TUS_DISABLED
										: Down                  ? TUS_PRESSED
										: Hot                   ? TUS_HOT
										: Selected && Focused   ? TUS_FOCUSED
																: TUS_NORMAL;
									RECT Thumb{ X - Half, R.top + 1, X + Half, R.bottom - 1 };
									if (!Handle || FAILED(DrawThemeBackground(Handle, Dc, TKP_THUMB, State, &Thumb, &Paint)))
										GridFill(Dc, Thumb, ::Dcl::SystemColor(Disabled ? COLOR_GRAYTEXT : COLOR_HOTLIGHT));
								}
							}
							else
							{
								const auto& B = Row.Buttons[I];
								const bool Checked = B.Bit && !Row.Mixed && (GridBits(Row) & B.Bit);
								if (B.Glyph != TPropertyGridButtonGlyph::None)
								{
									const UINT State = (Checked ? CDIS_CHECKED : 0) | (Hot ? CDIS_HOT : 0) | (Down ? CDIS_SELECTED : 0) |
										(Disabled ? CDIS_DISABLED : 0);
									Detail::DrawPropertyGridButtonGlyph(Dc, R, Dpi, B.Glyph, State);
								}
								else
								{
									const auto Ink = ::Dcl::SystemColor(Disabled ? COLOR_GRAYTEXT : COLOR_BTNTEXT);
									const auto State = Disabled ? PBS_DISABLED : Down || Checked ? PBS_PRESSED : Hot ? PBS_HOT : PBS_NORMAL;
									if (!Handle || FAILED(DrawThemeBackground(Handle, Dc, BP_PUSHBUTTON, State, &R, &Paint)))
										GridFill(Dc, R, ::Dcl::SystemColor(Checked || Down ? COLOR_3DSHADOW : COLOR_BTNFACE));
									RECT Caption = R;
									InflateRect(&Caption, -2, -2);
									if (B.Image)
									{
										RECT Picture = Caption;
										if (!B.Caption.empty())
											Picture.right = std::min(Picture.right, Picture.left + Picture.bottom - Picture.top);
										GridPaintImage(Dc, *B.Image, Picture);
										Caption.left = Picture.right;
									}
									SelectObject(Dc, Regular);
									SetBkMode(Dc, TRANSPARENT);
									::SetTextColor(Dc, Ink);
									DrawTextW(Dc, B.Caption.data(), static_cast<int>(B.Caption.size()), &Caption,
										DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
									SetBkMode(Dc, OPAQUE);
								}
								if (Selected && Focused && (S.Cursor.Row == Id ? S.Cursor.Index : 0) == I)
								{
									InflateRect(&R, -2, -2);
									DrawFocusRect(Dc, &R);
								}
							}
						}
						if (Row.Presentation == TGridFace::Buttons)
							continue;
					}
					const bool ShowValue = !Row.Mixed || Row.Editor == TPropertyEditorKind::Dialog;
					const auto ValueColor = Row.ReadOnly ? ::Dcl::SystemColor(COLOR_GRAYTEXT) : TextColor;
					// Bold marks a value the user set; a read-only value is never set in the inspector.
					const bool BoldValue = Row.NonDefault && !Row.ReadOnly;
					if (!Row.Mixed && !Editing && Row.Value.empty() && ValueLeft < ValueRight)
						Text(Row.CueText, { ValueLeft, ContentTop, ValueRight, Bottom }, ::Dcl::SystemColor(COLOR_GRAYTEXT), Background, false);
					else if (ShowValue && ValueLeft < ValueRight)
						Text(Row.Value, { ValueLeft, ContentTop, ValueRight, Bottom }, ValueColor, Background, BoldValue);
				}
				SelectObject(Dc, Regular);
			});
	}

	void TPropertyGrid::MoveRow(int Index, bool Edit)
	{
		auto& S = *Grid_;
		if (S.Visible.empty())
			return;
		Index = std::clamp(Index, 0, static_cast<int>(S.Visible.size()) - 1);
		const auto Key = S.Rows[S.Visible[static_cast<std::size_t>(Index)]].Key;
		const TComponentRef<TPropertyGrid> Self(*this);
		if (SelectRow(Key) && Self && Edit)
			BeginEdit();
	}

	bool TPropertyGrid::Input(const TCustomInput& V)
	{
		if (GetMode() != TCreationMode::Runtime)
			return false;
		return Detail::FrameworkCallback(
			[&]() -> bool
			{
				const TComponentRef<TPropertyGrid> Self(*this);
				if (!CheckBinding() || !Self)
					return false;
				auto& S = *Grid_;
				using Access = Detail::TPropertyGridAccessibilityAccess;
				const auto PointerDivider = [&](RECT& Client)
				{
					GridRequire(GetClientRect(GetHandle(), &Client) != FALSE, "Grid pointer bounds");
					return std::clamp(Detail::GridLengthPixels(S.Divider, GetWindowDpi().value()), 0, static_cast<int>(Client.right));
				};
				const auto Hit = [&]() -> TGridPart
				{
					if (!S.Height || V.ClientPosition.Y < 0)
						return {};
					const auto Pos = (static_cast<std::int64_t>(V.ClientPosition.Y) + S.ScrollPixels) / S.Height;
					if (Pos < 0 || static_cast<std::size_t>(Pos) >= S.Visible.size())
						return {};
					const auto I = S.Visible[static_cast<std::size_t>(Pos)];
					const auto& Row = S.Rows[I];
					if (Row.IsExpandable())
					{
						const int Gutter = Detail::GridLengthPixels(21, GetWindowDpi().value());
						RECT Client{};
						const int Right = GridNameIndent(*this, Row, Gutter, PointerDivider(Client));
						if (V.ClientPosition.X >= Right - Gutter && V.ClientPosition.X < Right)
							return { S.Members->Rows[I], 0, true };
					}
					if (Row.ReadOnly || Row.Presentation == TGridFace::Default || Row.Key == S.Editing)
						return {};
					for (std::size_t J = 0; J < std::max<std::size_t>(1, Row.Buttons.size()); ++J)
					{
						auto R = Access::PartRect(*this, Row, J);
						if (Row.Presentation == TGridFace::CheckBox)
							R.right = GetRowRect(Row.Key)->Width;
						if (PtInRect(&R, { V.ClientPosition.X, V.ClientPosition.Y }))
							return { S.Members->Rows[I], J };
					}
					return {};
				};
				const auto Slide = [&]()
				{
					const auto* Row = GetSelectedRow();
					if (Row && S.Pressed.Row == Access::Selected(*this) && Row->Presentation == TGridFace::Slider)
					{
						ActivatePart(0, SliderPosition(*Row, Access::PartRect(*this, *Row, 0), V.ClientPosition.X, GetWindowDpi()->GetValue()));
						return true;
					}
					return false;
				};
				if (V.Kind == TCustomInputKind::PointerMove && !S.Drag)
				{
					const auto Part = Hit();
					if (Part != S.Hot)
					{
						S.Hot = Part;
						if (Part.Row)
						{
							TRACKMOUSEEVENT Track{ sizeof(Track), TME_LEAVE, GetHandle() };
							TrackMouseEvent(&Track);
						}
						Invalidate();
					}
					if (S.Pressed.Row)
					{
						Slide();
						return true;
					}
				}
				if (V.Kind == TCustomInputKind::PointerUp && V.Button == TPointerButton::Left && S.Pressed.Row)
				{
					const auto Pressed = S.Pressed;
					const bool Dragged = Slide();
					if (!Self)
						return true;
					S.Pressed = {};
					if (GetCapture() == GetHandle())
						ReleaseCapture();
					if (!Self)
						return true;
					Invalidate();
					if (!Dragged && Hit() == Pressed && Access::Selected(*this) == Pressed.Row)
						ActivatePart(Pressed.Index);
					return true;
				}
				if (V.Kind == TCustomInputKind::Wheel)
				{
					SetScrollOffset(Detail::GridOffset(static_cast<int>(std::clamp<std::int64_t>(static_cast<std::int64_t>(S.ScrollPixels) -
															   static_cast<std::int64_t>(V.WheelDelta) * S.Height * 3 / WHEEL_DELTA,
														   0, INT_MAX)),
						GetWindowDpi().value()));
					return true;
				}
				if (V.Kind == TCustomInputKind::PointerDown && V.Button == TPointerButton::Left)
				{
					RECT Client{};
					const auto Divider = PointerDivider(Client);
					if (std::abs(static_cast<std::int64_t>(V.ClientPosition.X) - Divider) <= Detail::GridLengthPixels(3, GetWindowDpi().value()))
					{
						if (!AcceptEdit(TPropertyAcceptCause::Navigation))
							return true;
						S.Drag = true;
						S.DragStart = S.Divider;
						Detail::CaptureGesture(GetHandle());
						return true;
					}
					const auto I = (static_cast<std::int64_t>(V.ClientPosition.Y) + S.ScrollPixels) / S.Height;
					if (I < 0 || I >= static_cast<std::int64_t>(S.Visible.size()))
						return true;
					const auto Key = S.Rows[S.Visible[static_cast<std::size_t>(I)]].Key;
					if (!SelectRow(Key) || !Self)
						return true;
					auto* Row = GetSelectedRow();
					if (!Row || Row->Key != Key)
						return true;
					// The gutter glyph toggles a row; read-only groups and categories toggle anywhere.
					const auto Indent = GridNameIndent(*this, *Row, Detail::GridLengthPixels(21, GetWindowDpi().value()), Divider);
					const bool Gutter = V.ClientPosition.X < Indent;
					if (Row->IsExpandable() && (Row->ReadOnly || Gutter))
					{
						SetExpanded(Key, !Row->Expanded);
						return true;
					}
					Detail::TFormAccess::Focus(*this, GetHandle());
					if (!Self)
						return true;
					if (V.ClientPosition.X <= Divider)
						return true;
					Row = GetSelectedRow();
					if (!Row || Row->Key != Key || Row->ReadOnly)
						return true;
					const auto Part = Hit();
					if (Part.Row)
					{
						S.Pressed = Part;
						S.Cursor = Part;
						Detail::CaptureGesture(GetHandle());
						if (Self && S.Pressed.Row)
						{
							Invalidate();
							Slide();
						}
						return true;
					}
					if (Row->Editor == TPropertyEditorKind::Dialog && !Row->ChoicePreviews.empty() &&
						V.ClientPosition.X < Client.right - S.Height + 1)
					{
						if (StartEdit(true) && Self && S.Picking)
							S.Choice->SetDroppedDown(true);
						return true;
					}
					if (Row->Path != TPropertyGridPath::None && V.ClientPosition.X >= Client.right - S.Height + 1)
					{
						if (BeginEdit() && Self && HasPendingEdit())
							OpenDialog();
						return true;
					}
					const bool Choice = GridChoice(Row->Editor);
					const bool OnButton = V.ClientPosition.X >= Detail::GridDropButton(GetHandle(), Client).left;
					if (BeginEdit() && Self && Choice && OnButton && HasPendingEdit())
						S.Choice->SetDroppedDown(true);
					return true;
				}
				if (V.Kind == TCustomInputKind::PointerMove && S.Drag)
				{
					RECT R{};
					GridRequire(GetClientRect(GetHandle(), &R) != FALSE, "Grid divider client");
					const int Minimum = S.Height * 2;
					SetDivider(Detail::GridOffset(std::clamp(static_cast<int>(V.ClientPosition.X), std::min(Minimum, static_cast<int>(R.right) / 2),
													  std::max(static_cast<int>(R.right) / 2, static_cast<int>(R.right) - Minimum)),
						GetWindowDpi().value()));
					return true;
				}
				if (V.Kind == TCustomInputKind::PointerUp && S.Drag)
				{
					S.Drag = false;
					if (GetCapture() == GetHandle())
						ReleaseCapture();
					return true;
				}
				if (V.Kind != TCustomInputKind::KeyDown)
					return false;
				const auto At = std::find_if(S.Visible.begin(), S.Visible.end(),
					[&](auto I)
					{
						return S.Rows[I].Key == S.Selected;
					});
				const int Index = At == S.Visible.end() ? 0 : static_cast<int>(At - S.Visible.begin());
				RECT Client{};
				if (GetHandle())
					GridRequire(GetClientRect(GetHandle(), &Client) != FALSE, "Grid navigation client");
				const int Page = std::max(1, static_cast<int>(Client.bottom) / S.Height);
				if (V.Control && !V.Alt && !V.Shift && V.Key == VK_RETURN)
				{
					if (const auto* Row = GetSelectedRow(); Row && Row->IsExpandable())
					{
						SetExpanded(Row->Key, !Row->Expanded);
						return true;
					}
				}
				if (V.Control && (V.Key == VK_LEFT || V.Key == VK_RIGHT))
				{
					SetDivider(static_cast<int>(std::clamp<std::int64_t>(
						static_cast<std::int64_t>(S.Divider) + (V.Key == VK_LEFT ? -1 : 1) * Detail::GridOffset(S.Height / 2, GetWindowDpi().value()),
						0, INT_MAX)));
					return true;
				}
				if (const auto* R = GetSelectedRow(); R && !R->ReadOnly && !HasPendingEdit())
				{
					if (R->Path != TPropertyGridPath::None && (V.Key == VK_F4 || (V.Alt && V.Key == VK_DOWN)))
					{
						if (BeginEdit() && Self && HasPendingEdit())
							OpenDialog();
						return true;
					}
					if (V.Alt && V.Key == VK_DOWN && !R->ChoicePreviews.empty())
					{
						if (StartEdit(R->Editor == TPropertyEditorKind::Dialog) && Self && HasPendingEdit())
							S.Choice->SetDroppedDown(true);
						return true;
					}
					const bool Arrow = V.Key == VK_LEFT || V.Key == VK_RIGHT;
					if (R->Presentation == TGridFace::Slider && Arrow)
					{
						const auto Current = R->Mixed ? R->Min : *GridInteger(R->Value);
						auto Next = Current + (V.Key == VK_LEFT ? -R->Step : R->Step);
						if (Current == R->Max && V.Key == VK_LEFT)
							Next = Current - 1 - (Current - 1 - R->Min) % R->Step;
						ActivatePart(0, static_cast<int>(std::clamp<std::int64_t>(Next, R->Min, R->Max)));
						return true;
					}
					if (R->Presentation == TGridFace::CheckBox && V.Key == VK_SPACE)
					{
						ActivatePart(0);
						return true;
					}
					if (!R->Buttons.empty() && (Arrow || V.Key == VK_SPACE || V.Key == VK_RETURN))
					{
						const auto Id = Access::Selected(*this);
						if (S.Cursor.Row != Id || S.Cursor.Index >= R->Buttons.size())
							S.Cursor = { Id, 0 };
						if (Arrow)
						{
							const auto N = R->Buttons.size();
							S.Cursor.Index = (S.Cursor.Index + (V.Key == VK_LEFT ? N - 1 : 1)) % N;
							Invalidate();
						}
						else
							ActivatePart(S.Cursor.Index);
						return true;
					}
				}
				switch (V.Key)
				{
					case VK_UP:
						MoveRow(Index - 1, false);
						return true;
					case VK_DOWN:
						MoveRow(Index + 1, false);
						return true;
					case VK_HOME:
						MoveRow(0, false);
						return true;
					case VK_END:
						MoveRow(static_cast<int>(S.Visible.size()) - 1, false);
						return true;
					case VK_PRIOR:
						MoveRow(Index - Page, false);
						return true;
					case VK_NEXT:
						MoveRow(Index + Page, false);
						return true;
					case VK_RETURN:
					case VK_F2:
						BeginEdit();
						return true;
					case VK_TAB:
						if (!HasPendingEdit())
							BeginEdit();
						return true;
					case VK_ESCAPE:
						if (S.Drag)
							CancelInteraction();
						else
							CancelEdit();
						return true;
					case VK_LEFT:
					case VK_RIGHT:
						if (const auto* R = GetSelectedRow())
						{
							if (R->IsExpandable())
								SetExpanded(R->Key, V.Key == VK_RIGHT);
							else if (V.Key == VK_LEFT && !R->Parent.empty())
								SelectRow(R->Parent);
						}
						return true;
					default:
						return false;
				}
			});
	}

	LRESULT CALLBACK TPropertyGrid::EditorProcedure(HWND Window, UINT M, WPARAM W, LPARAM L, UINT_PTR Id, DWORD_PTR Data)
	{
		if (M == WM_NCDESTROY)
		{
			::Dcl::Detail::RemoveModalPublicationSubclass<EditorProcedure>(Window, Id);
			return DefSubclassProc(Window, M, W, L);
		}
		auto& C = *reinterpret_cast<TPropertyGrid*>(Data);
		const auto Session = Detail::TPropertyGridAccess::Session(C);
		try
		{
			TDispatchScope Scope(C.GetContext());
			const TComponentRef<TPropertyGrid> Self(C);
			auto& S = *C.Grid_;
			auto& Editor = Window == S.Text->GetHandle() ? static_cast<TWinControl&>(*S.Text) : static_cast<TWinControl&>(*S.Choice);
			if (Detail::WidgetUserInput(M))
			{
				if (!Detail::TFormAccess::PrepareInput(Editor, Window, M, W, L))
					return 0;
				if (!Detail::TPropertyGridAccess::Current(Editor, Window, M, W, L))
					return 0;
				if (!Detail::TFormAccess::Input(Editor))
					return 0;
			}
			if (M == WM_GETDLGCODE)
				return DefSubclassProc(Window, M, W, L) | DLGC_WANTTAB | DLGC_WANTMESSAGE;
			if ((M == WM_KEYDOWN && W == VK_F4) || (M == WM_SYSKEYDOWN && W == VK_DOWN))
			{
				if (const auto* Row = C.FindRow(S.Editing); Row && Row->Path != TPropertyGridPath::None)
				{
					C.OpenDialog();
					return 0;
				}
			}
			const bool Key = M == WM_KEYDOWN || M == WM_CHAR || M == WM_KEYUP;
			if (Key && W == VK_TAB && (GetKeyState(VK_CONTROL) & 0x8000))
				return DefSubclassProc(Window, M, W, L);
			if (Key && (W == VK_TAB || W == VK_RETURN || W == VK_ESCAPE) && (W != VK_TAB || !S.Choice->GetDroppedDown()))
			{
				if (M == WM_KEYDOWN)
				{
					if (W == VK_ESCAPE)
						C.CancelEdit();
					else if (W == VK_RETURN)
						C.AcceptEdit(TPropertyAcceptCause::Enter);
					else
					{
						const auto Selected = S.Selected;
						const bool Previous = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
						if (C.AcceptEdit(TPropertyAcceptCause::Navigation) && Self)
						{
							auto At = std::find_if(S.Visible.begin(), S.Visible.end(),
								[&](auto I)
								{
									return S.Rows[I].Key == Selected;
								});
							auto Index = At == S.Visible.end() ? 0 : static_cast<int>(At - S.Visible.begin());
							Index += Previous ? -1 : 1;
							while (Index >= 0 && Index < static_cast<int>(S.Visible.size()) &&
								(S.Rows[S.Visible[static_cast<std::size_t>(Index)]].ReadOnly ||
									S.Rows[S.Visible[static_cast<std::size_t>(Index)]].Editor == TPropertyEditorKind::Parent))
								Index += Previous ? -1 : 1;
							if (Index >= 0 && Index < static_cast<int>(S.Visible.size()))
								C.MoveRow(Index, true);
							else if (auto* Form = Detail::TFormAccess::Physical(C))
							{
								const auto Next = Detail::TFormAccess::NextTabStop(*Form, C.GetHandle(), Previous, &C);
								if (Next)
									Detail::TFormAccess::Focus(C, Next);
							}
						}
					}
				}
				return 0;
			}
			return DefSubclassProc(Window, M, W, L);
		}
		catch (...)
		{
			Session->Report(std::current_exception());
			return 0;
		}
	}

	void TPropertyGrid::FocusCheck(std::uint64_t Generation)
	{
		// The selected name cell shows whether focus is inside the grid.
		Invalidate();
		auto& S = *Grid_;
		if (Generation != S.Generation || !HasPendingEdit())
			return;
		const auto Focus = GetFocus();
		if (S.DialogLease || S.Accepting)
			return;
		if (Focus == S.Text->GetHandle() || Focus == S.Choice->GetHandle() || Focus == S.Dialog->GetHandle() || S.Choice->GetDroppedDown())
			return;
		const TComponentRef<TPropertyGrid> Self(*this);
		const auto Root = GetAncestor(GetHandle(), GA_ROOT);
		if (!AcceptEdit(TPropertyAcceptCause::Focus) && Self && GetActiveWindow() == Root && GetFocus() && GetAncestor(GetFocus(), GA_ROOT) == Root)
			Detail::TFormAccess::Focus(*this, GetEditControl()->GetHandle());
	}

	bool TPropertyGrid::NativeMessage(UINT M, WPARAM W, LPARAM L, LRESULT& Result)
	{
		auto& S = *Grid_;
		Result = 0;
		if (M == WM_MOUSELEAVE && S.Hot.Row)
		{
			S.Hot = {};
			Invalidate();
		}
		if (M == GridFocusMessage)
		{
			FocusCheck(static_cast<std::uint64_t>(W));
			return true;
		}
		if (M == WM_SETFONT)
		{
			S.Measured = false;
			Measure();
			Arrange();
			if (L)
				Invalidate();
			return true;
		}
		if (M == WM_DPICHANGED_AFTERPARENT)
		{
			Measure();
			Arrange();
			Invalidate();
			return true;
		}
		if (M == WM_SETFOCUS || M == WM_KILLFOCUS)
		{
			Invalidate();
			return false;
		}
		if (M == WM_COMMAND && L && S.Editors)
		{
			const auto Window = reinterpret_cast<HWND>(L);
			const auto Code = HIWORD(W);
			const bool Text = Window == S.Text->GetHandle() && LOWORD(W) == S.Text->GetControlId();
			const bool Choice = Window == S.Choice->GetHandle() && LOWORD(W) == S.Choice->GetControlId();
			if ((Text || Choice) && ::GetParent(Window) == GetHandle() && Code == EN_KILLFOCUS)
			{
				GridRequire(
					PostMessageW(GetHandle(), GridFocusMessage, static_cast<WPARAM>(S.Generation), 0) != FALSE, "Grid focus check publication");
				return true;
			}
		}
		if (M == WM_VSCROLL)
		{
			SCROLLINFO Info{ sizeof(Info), SIF_ALL };
			GridRequire(GetScrollInfo(GetHandle(), SB_VERT, &Info) != FALSE, "Grid scroll readback");
			std::int64_t Position = S.ScrollPixels;
			switch (LOWORD(W))
			{
				case SB_LINEUP:
					Position -= S.Height;
					break;
				case SB_LINEDOWN:
					Position += S.Height;
					break;
				case SB_PAGEUP:
					Position -= static_cast<int>(Info.nPage);
					break;
				case SB_PAGEDOWN:
					Position += static_cast<int>(Info.nPage);
					break;
				case SB_TOP:
					Position = 0;
					break;
				case SB_BOTTOM:
					Position = Info.nMax;
					break;
				case SB_THUMBTRACK:
				case SB_THUMBPOSITION:
					Position = Info.nTrackPos;
					break;
				default:
					return true;
			}
			SetScrollOffset(Detail::GridOffset(static_cast<int>(std::clamp<std::int64_t>(Position, 0, INT_MAX)), GetWindowDpi().value()));
			return true;
		}
		return false;
	}

	UINT TPropertyGrid::GetDialogCode() const
	{
		return DLGC_WANTARROWS | DLGC_WANTCHARS | DLGC_WANTTAB | DLGC_WANTMESSAGE;
	}

	HCURSOR TPropertyGrid::GetClientCursor() const
	{
		if (GetMode() != TCreationMode::Runtime)
			return nullptr;
		POINT P{};
		if (Grid_->Drag)
			return LoadCursorW(nullptr, IDC_SIZEWE);
		RECT Client{};
		if (GetHandle() && GetCursorPos(&P) && ScreenToClient(GetHandle(), &P) && GetClientRect(GetHandle(), &Client) &&
			std::abs(static_cast<std::int64_t>(P.x) -
				std::clamp(Detail::GridLengthPixels(Grid_->Divider, GetWindowDpi().value()), 0, static_cast<int>(Client.right))) <=
				Detail::GridLengthPixels(3, GetWindowDpi().value()))
			return LoadCursorW(nullptr, IDC_SIZEWE);
		return nullptr;
	}

	std::optional<TContentColorDefaults> TPropertyGrid::GetContentColorDefaults() const
	{
		return ColorDefaults_;
	}

	void TPropertyGrid::CancelInteraction()
	{
		if (Grid_->Pressed.Row)
		{
			Grid_->Pressed = {};
			if (GetCapture() == GetHandle())
				ReleaseCapture();
			if (IsApplicationReady())
				Invalidate();
		}
		if (Grid_->Drag)
		{
			Grid_->Drag = false;
			Grid_->Divider = Grid_->DragStart;
			if (IsApplicationReady())
			{
				Arrange();
				Invalidate();
			}
			if (GetCapture() == GetHandle())
				ReleaseCapture();
		}
	}

	void TPropertyGrid::ReleaseInteraction()
	{
		std::visit(
			[](const auto& Ref)
			{
				if (auto* Dialog = Ref.Get())
					Dialog->Abort();
			},
			Grid_->ActiveDialog);
		if (Grid_->Editors)
			for (auto* Editor : std::array<TWinControl*, 3>{ Grid_->Text, Grid_->Choice, Grid_->Dialog })
				Detail::RetireGridEditor(*Editor);
		Grid_->Drag = false;
		Grid_->Measured = false;
		Grid_->Editing.clear();
		Grid_->EditLease.reset();
		++Grid_->Generation;
		++Grid_->Meaning;
		if (Grid_->Editors)
			for (auto* Child : std::array<TWinControl*, 3>{ Grid_->Text, Grid_->Choice, Grid_->Dialog })
				Detail::TPropertyGridAccess::Hide(*Child);
		if (GetCapture() == GetHandle())
			ReleaseCapture();
		if (Grid_->Editors && Grid_->Choice->GetHandle())
			Grid_->Choice->SetDroppedDown(false);
	}

	const Dcl::TClassIdentity& TPropertyGrid::StaticIdentity()
	{
		static const Dcl::TClassIdentity Identity("TPropertyGrid", &TCustomControl::StaticIdentity(),
			[]
			{
				auto Traits = TCustomControl::StaticIdentity().GetTraits();
				Traits.InspectsProperties = true;
				Traits.Construction = Dcl::TClassConstruction::Concrete;
				Traits.Visual = { true, false, false, false, false };
				Traits.Layout = { 63, true, true, true, false };
				Traits.TabStop = true;
				Traits.InputEvents |= Detail::InputClick | Detail::InputDoubleClick;
				return Traits;
			}());
		return Identity;
	}

	const TClassDescriptor& TPropertyGrid::StaticClass()
	{
		static const Dcl::TClassDescriptor Type = []
		{
			const std::array Own{ Detail::BoundImagesProperty<TPropertyGrid, &TGridImages::Prepare>(),
				MakeProperty<TPropertyGrid, std::int64_t, &TPropertyGrid::GetDivider, &TPropertyGrid::SetDivider>("Divider", nullptr,
					TPropertyRole::PersistentValue, Detail::ValidateLayoutMinimum,
					L"Configured name/value divider in logical units (96 DPI); drawing clips its pixel projection to the client width.", {},
					Detail::TCollectionAccess::PrepareGridDivider),
				MakeProperty<TPropertyGrid, TComponentRef<TComponent>, &TPropertyGrid::GetTarget, &TPropertyGrid::SetTarget>("Target",
					&TComponent::StaticIdentity(), TPropertyRole::PersistentValue, nullptr,
					L"Component inspected by this grid. Clear Target to use application-owned rows.", {},
					Detail::TCollectionAccess::PrepareGridTarget)
					.WithCategory(TPropertyCategory::Behavior) };
			auto Properties = Detail::WithLayoutProperties<63>(Own);
			const std::array SortChoices{ TPropertyChoice{ std::int64_t{ 0 }, L"Categorized" }, TPropertyChoice{ std::int64_t{ 1 }, L"Alphabetical" },
				TPropertyChoice{ std::int64_t{ 2 }, L"Unsorted" } };
			Properties.push_back(TPropertyDescriptor(
				"PropertySort", TValueKind::Integer,
				+[](const TComponent& Owner) -> TPropertyValue
				{
					return static_cast<std::int64_t>(Detail::DescriptorReceiver<TPropertyGrid>(Owner).GetPropertySort());
				},
				+[](TComponent& Owner, const TPropertyValue& Value)
				{
					Detail::DescriptorReceiver<TPropertyGrid>(Owner).SetPropertySort(static_cast<TPropertySort>(std::get<std::int64_t>(Value)));
				},
				nullptr, TPropertyRole::PersistentValue, nullptr, nullptr,
				+[](TComponent& Owner)
				{
					(void)Detail::DescriptorReceiver<TPropertyGrid>(Owner);
				},
				L"Groups the properties by category, lists them alphabetically, or keeps their given order.", SortChoices,
				TReferenceLoadPhase::References, nullptr, Detail::TCollectionAccess::PrepareGridSort)
					.WithCategory(TPropertyCategory::Appearance));
			const auto Defaults = Detail::WithLayoutDefaults<63>(std::array{ TPropertyAssignment{ "TabStop", true },
				TPropertyAssignment{ "Divider", std::int64_t{ 120 } }, TPropertyAssignment{ "PropertySort", std::int64_t{ 0 } },
				TPropertyAssignment{ "Images", TComponentRef<TComponent>{} }, TPropertyAssignment{ "Target", TComponentRef<TComponent>{} } });
			const std::array Events{
				MakeEvent<TPropertyGrid, &TPropertyGrid::GetOnSelectionChange>("OnSelectionChange",
					L"When row selection or the active editor view changes. Read GetSelectedRow; replacing rows may clear selection.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<TPropertyGrid, &TPropertyGrid::GetOnAccepted>("OnAccepted",
					L"After an edit is accepted and its editor closes. Sender is the grid; the acceptance callback has already committed the value.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<TPropertyGrid, &TPropertyGrid::GetOnGetRowImage>("OnGetRowImage",
					L"Choose a caption image when a bound property or category row is prepared. Leave ImageIndex at -1 for no image.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<TPropertyGrid, &TPropertyGrid::GetOnButtonClick>(
					"OnButtonClick", L"When an inline action button is invoked. The argument identifies its row and zero-based index.")
					.WithCategory(TPropertyCategory::Behavior),
				MakeEvent<TPropertyGrid, &TPropertyGrid::GetOnError>("OnError",
					L"When an edit is refused or discarded by replacement. Read GetError for the reason; refusal does not commit the draft.")
					.WithCategory(TPropertyCategory::Behavior)
			};

			auto Colors = MakeContentColorMetadata(ColorDefaults_);
			for (const auto& Property : Properties)
				Colors.Properties.push_back(Property);
			Colors.Defaults.insert(Colors.Defaults.end(), Defaults.begin(), Defaults.end());
			return TClassDescriptor(StaticIdentity(), &TCustomControl::StaticClass(), std::move(Colors.Properties),
				Detail::ControlInputEvents<TPropertyGrid, Detail::InputClick | Detail::InputDoubleClick>(Events), Dcl::TClassConstruction::Concrete,
				std::move(Colors.Defaults), std::move(Colors.Groups), TVisualCapabilities{ true, false, false }, nullptr, nullptr, GridTargetGraph,
				{}, Detail::OrdinaryLayout);
		}();
		return Type;
	}

	const TClassIdentity& TPropertyGrid::GetClassIdentity() const
	{
		return StaticIdentity();
	}
}
