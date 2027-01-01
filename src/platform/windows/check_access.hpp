#pragma once
#include <dcl/windows_checked_items.hpp>
#include <dcl/component_graph.hpp>
#include "accessibility_native_source.hpp"
#include "native_font_access.hpp"
#include "native_publication.hpp"

namespace Dcl::Detail
{
	class TCheckedItemDraft;

	struct TCheckAccess
	{
		static std::shared_ptr<TRadioGroupState> ChoiceState(const TControl&);
		static TGroupBox* ChoiceGroup(const TControl&);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareCheckedGroup(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static void ApplyCheckedGroup(TCheckGroup&, const TStringList&, const TIndexSet&, const TIndexSet&, int, const TCheckedItemDraft* = nullptr);
		struct TWrite;
		struct TGroupWrite;
		static TRadioButton* RadioMember(const TControl&);
		static bool CheckedControl(const TButtonControl&) noexcept;
		static int LocalState(const TButtonControl&);
		static int EffectiveState(const TButtonControl&, TComponentRef<TAction>);
		static void ValidateState(TCheckBoxState);
		static bool AutoCheck(const TButtonControl&);
		static DWORD ButtonStyle(const TButtonControl&);
		static void ProjectState(TButtonControl&, int, TNativePresentationMode);
		static void ProjectCheckWindow(TWinControl&, HWND, int, TNativePresentationMode = TNativePresentationMode::Strict);
		static std::optional<std::uint64_t> Activate(TButtonControl&, std::optional<bool> RadioValue = {});
		static void WriteState(TButtonControl&, int);
		static void WriteAllowGrayed(TCheckBox&, bool);
		static void WriteAutoCheck(TButtonControl&, bool);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareState(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareAllowGrayed(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareAutoCheck(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		static void ValidateAction(const TButtonControl&, TComponentRef<TAction>);
		static void ValidateActionValue(const TButtonControl&, TAction&, bool, std::span<const TComponentRef<TAction>>);
		static void ValidateParent(const TControl&, TWinControl*);
		static void RefreshParent(TWinControl*);
		static bool HasRadios(const TWinControl&);
		static std::vector<TAccessibleReference> RadioSelection(const TWinControl&);
		static void SelectRadio(TRadioButton&, TAccessibleOperation);
		static void ValidateGraph(const TComponentGraphNode&, const TComponentGraphView&);
		template<bool HiddenOwner>
		static void Arrow(TRadioButton&, bool Previous);
		template<bool HiddenOwner>
		static void Arrow(TGroupBox&, TAccessiblePartId, bool Previous);
		static bool Message(TRadioButton&, HWND, UINT, WPARAM, LPARAM, LRESULT&);
		static bool Message(TGroupBox&, HWND, UINT, WPARAM, LPARAM, LRESULT&);
		static bool SetGroupFont(TGroupBox&, WPARAM, LPARAM, LRESULT&, TNativeFontDelivery);
		static void Created(TWinControl&);
		static void Release(TWinControl&);
		static void Arrange(TGroupBox&, bool Preparing = false);
		static bool Arranging(const TGroupBox&);
		static std::uint64_t ApplyGroup(TRadioGroup&, const TStringList&, std::optional<std::size_t>, int);
		static std::unique_ptr<TPreparedPropertyWrite> PrepareGroup(TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		enum class TGroupInputReason
		{
			Activation,
			Selection
		};
		static void GroupInput(TGroupBox&, std::optional<std::size_t>, TGroupInputReason);
		static void GroupFocus(TGroupBox&, std::size_t);
		static std::vector<TAccessiblePartId> GroupParts(const TGroupBox&);
		static std::shared_ptr<TNativeAccessibleOwnedWindow> GroupWindow(const TGroupBox&, TAccessiblePartId);
		static std::optional<std::size_t> GroupIndex(const TGroupBox&, TAccessiblePartId);
		static TComponentRef<TWinControl> GroupMnemonicTarget(const TGroupBox&, std::span<const TComponentRef<TWinControl>>);
		static std::optional<TAccessiblePartId> MatchMnemonic(const TGroupBox&, wchar_t);
		static void ExecuteMnemonic(TGroupBox&, TAccessiblePartId);
		static void ExecuteControlMnemonic(TButtonControl&);
		static void ValidateGroup(std::span<const TPropertyValue>);
		static void PatchGroup(std::span<const TPropertyValue>, std::span<TPropertyValue>, std::span<const std::string_view>);
		static void EligibilityChanged(TControl&);
		static RECT GroupInsets(const TGroupBox&);
		static RECT ContentRectangle(const TWinControl&, RECT);
		static SIZE ContentMinimum(const TWinControl&, SIZE);
		static LRESULT CALLBACK ItemProcedure(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
	};
}
