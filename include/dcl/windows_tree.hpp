#pragma once
#include <dcl/api.hpp>
#include <dcl/windows_images.hpp>
#include <optional>

namespace Dcl
{
	namespace Detail
	{
		struct TTreeState;
		struct TPreparedTree;
		struct TPreparedTreeMembership;
		struct TTreeAccessibilityAccess;
	}
	enum class TNodeCheckState
	{
		None,
		Unchecked,
		Checked,
		Partial,
		Dimmed,
		Exclusion
	};
	enum class TTreeCheckStyles : unsigned
	{
		None = 0,
		Partial = 1,
		Dimmed = 2,
		Exclusion = 4
	};

	constexpr TTreeCheckStyles operator|(TTreeCheckStyles A, TTreeCheckStyles B) noexcept
	{
		return static_cast<TTreeCheckStyles>(static_cast<unsigned>(A) | static_cast<unsigned>(B));
	}

	class TTreeNode : public TComponent
	{
	public:
		DCL_API TAccessibleText GetAccessibleName() const;
		DCL_API void SetAccessibleName(const TAccessibleText& Value);
		DCL_API TAccessibleText GetAccessibleDescription() const;
		DCL_API void SetAccessibleDescription(const TAccessibleText& Value);
		DCL_API TAccessibleRole GetAccessibleRole() const;
		DCL_API void SetAccessibleRole(TAccessibleRole Value);
		__declspec(property(get = GetAccessibleName, put = SetAccessibleName)) TAccessibleText AccessibleName;
		__declspec(property(get = GetAccessibleDescription, put = SetAccessibleDescription)) TAccessibleText AccessibleDescription;
		__declspec(property(get = GetAccessibleRole, put = SetAccessibleRole)) TAccessibleRole AccessibleRole;

		DCL_API explicit TTreeNode(TConstructionKey Key);
		DCL_API std::wstring_view GetText() const;
		DCL_API void SetText(std::wstring_view Value);
		DCL_API TComponentRef<TTreeNode> GetParentNode() const;
		DCL_API TComponentRef<TTreeView> GetTreeView() const;
		DCL_API void SetParentNode(TComponentRef<TTreeNode> Value);
		DCL_API int GetNodeOrder() const;
		DCL_API void SetNodeOrder(int Value);
		DCL_API bool GetHasChildren() const;
		DCL_API bool GetConfiguredHasChildren() const;
		DCL_API void SetHasChildren(bool Value);
		__declspec(property(get = GetHasChildren, put = SetHasChildren)) bool HasChildren;
		DCL_API std::size_t GetChildCount() const;
		DCL_API TTreeNode& GetChild(std::size_t Index) const;
		DCL_API bool GetChecked() const;
		DCL_API void SetChecked(bool Value);
		DCL_API TNodeCheckState GetCheckState() const;
		DCL_API void SetCheckState(TNodeCheckState Value);
		DCL_API TColorValue GetTextColor() const;
		DCL_API void SetTextColor(const TColorValue& Value);
		DCL_API void MakeVisible();
		__declspec(property(get = GetChecked, put = SetChecked)) bool Checked;
		__declspec(property(get = GetCheckState, put = SetCheckState)) TNodeCheckState CheckState;
		__declspec(property(get = GetTextColor, put = SetTextColor)) TColorValue TextColor;
		DCL_API bool GetExpanded() const;
		DCL_API void SetExpanded(bool Value);
		__declspec(property(get = GetExpanded, put = SetExpanded)) bool Expanded;
		DCL_API bool GetConfiguredExpanded() const;
		DCL_API void SetConfiguredExpanded(bool Value);
		DCL_API std::optional<std::size_t> GetImageIndex() const;
		DCL_API void SetImageIndex(std::optional<std::size_t> Value);
		DCL_API std::optional<std::size_t> GetSelectedImageIndex() const;
		DCL_API void SetSelectedImageIndex(std::optional<std::size_t> Value);
		DCL_API TEvent<>& GetOnExpandedChange() noexcept;
		using TIdentityClass = TTreeNode;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API const Detail::TAuthoredAccessibility* GetAuthoredAccessibility() const override;
		DCL_API ~TTreeNode() noexcept override;
		DCL_API void PrepareDisposal() noexcept override;

	private:
		friend struct Detail::TTreeAccessibilityAccess;
		friend struct Detail::TNativeAccessibilityTestAccess;
		TAccessiblePartId AccessiblePart_ = 0;
		friend struct Detail::TAuthoredAccessibilityAccess;
		Detail::TAuthoredAccessibility Accessibility_;
		friend class TTreeView;
		friend struct Detail::TCollectionAccess;
		std::weak_ptr<Detail::TTreeState> Tree_;
		TComponentRef<TTreeNode> ParentNode_;
		std::vector<TComponentRef<TTreeNode>> Children_ = std::vector<TComponentRef<TTreeNode>>(0);
		std::wstring Text_ = L"";
		bool HasChildren_ = false, Expanded_ = false, ConfiguredExpanded_ = false, FirstAdoption_ = true;
		struct TCheckWrite;
		struct TColorWrite;
		TNodeCheckState CheckState_ = TNodeCheckState::Unchecked;
		TColorValue TextColor_ = TParentColor{};
		int NodeOrder_ = 0;
		std::optional<std::size_t> Image_, SelectedImage_;
		TEvent<> OnExpandedChange_;
	};

	// Transient presentation, independent of the native caret and authored selection.
	// Marks expire when their node leaves the tree; they are never persisted.
	struct TTreeViewMark
	{
		TComponentRef<TTreeNode> Node;
	};

	struct TTreeExpansion
	{
		TComponentRef<TTreeNode> Node;
		bool Allow = true;
	};

	template<>
	struct TEventCppType<TTreeExpansion>
	{
		static constexpr std::string_view Name = "Dcl::TTreeExpansion";
		static constexpr std::string_view Header = "dcl/windows_tree.hpp";
	};

	struct TTreeLabelEdit
	{
		TComponentRef<TTreeNode> Node;
		std::wstring Text;
		bool Allow = true;
	};

	template<>
	struct TEventCppType<TTreeLabelEdit>
	{
		static constexpr std::string_view Name = "Dcl::TTreeLabelEdit";
		static constexpr std::string_view Header = "dcl/windows_tree.hpp";
	};

	struct TTreeCheckChange
	{
		TComponentRef<TTreeNode> Node;
		TNodeCheckState OldState, NewState;
	};

	template<>
	struct TEventCppType<TTreeCheckChange>
	{
		static constexpr std::string_view Name = "Dcl::TTreeCheckChange", Header = "dcl/windows_tree.hpp";
	};

	class TTreeView : public TWinControl
	{
		friend struct TCompiledFormWrites;

	public:
		TBorderStyle GetBorderStyle() const
		{
			return GetClientBorderStyle();
		}

		void SetBorderStyle(TBorderStyle Value)
		{
			SetClientBorderStyle(Value);
		}

		__declspec(property(get = GetBorderStyle, put = SetBorderStyle)) TBorderStyle BorderStyle;
		using Dcl::TWinControl::GetOnEnter;
		using Dcl::TWinControl::GetOnExit;
		using Dcl::TWinControl::GetOnKeyDown;
		using Dcl::TWinControl::GetOnKeyPress;
		using Dcl::TWinControl::GetOnKeyUp;

		using Dcl::TControl::GetOnClick;
		using Dcl::TControl::GetOnDblClick;
		using Dcl::TControl::GetOnMouseDown;
		using Dcl::TControl::GetOnMouseEnter;
		using Dcl::TControl::GetOnMouseLeave;
		using Dcl::TControl::GetOnMouseMove;
		using Dcl::TControl::GetOnMouseUp;
		using TControl::GetBackgroundColor;
		using TControl::SetBackgroundColor;
		using TControl::GetTextColor;
		using TControl::SetTextColor;
		using TControl::BackgroundColor;
		using TControl::TextColor;
		DCL_API explicit TTreeView(TConstructionKey Key);
		DCL_API TTreeNode& AddNode(TComponentRef<TTreeNode> Parent, std::wstring_view Text);
		DCL_API bool GetShowButtons() const;
		DCL_API void SetShowButtons(bool Value);
		__declspec(property(get = GetShowButtons, put = SetShowButtons)) bool ShowButtons;
		DCL_API bool GetShowLines() const;
		DCL_API void SetShowLines(bool Value);
		__declspec(property(get = GetShowLines, put = SetShowLines)) bool ShowLines;
		DCL_API bool GetShowRoot() const;
		DCL_API void SetShowRoot(bool Value);
		__declspec(property(get = GetShowRoot, put = SetShowRoot)) bool ShowRoot;
		DCL_API bool GetCheckBoxes() const;
		DCL_API void SetCheckBoxes(bool Value);
		__declspec(property(get = GetCheckBoxes, put = SetCheckBoxes)) bool CheckBoxes;
		DCL_API TTreeCheckStyles GetCheckStyles() const;
		DCL_API void SetCheckStyles(TTreeCheckStyles Value);
		__declspec(property(get = GetCheckStyles, put = SetCheckStyles)) TTreeCheckStyles CheckStyles;

		TEvent<const TTreeCheckChange&, bool&>& GetOnCheckStateChanging() noexcept
		{
			return OnCheckStateChanging_;
		}

		TEvent<const TTreeCheckChange&>& GetOnCheckStateChanged() noexcept
		{
			return OnCheckStateChanged_;
		}

		DCL_API bool GetReadOnly() const;
		DCL_API void SetReadOnly(bool Value);
		__declspec(property(get = GetReadOnly, put = SetReadOnly)) bool ReadOnly;
		DCL_API bool BeginLabelEdit(TTreeNode& Node);
		DCL_API void EndLabelEdit(bool Cancel);

		TEvent<TTreeExpansion&>& GetOnExpanding() noexcept
		{
			return OnExpanding_;
		}

		TEvent<TTreeLabelEdit&>& GetOnEditing() noexcept
		{
			return OnEditing_;
		}

		TEvent<TTreeLabelEdit&>& GetOnEdited() noexcept
		{
			return OnEdited_;
		}

		DCL_API void ClearNodes();
		DCL_API void EraseNode(TTreeNode& Node);
		DCL_API void MoveNode(TTreeNode& Node, TComponentRef<TTreeNode> Parent, std::size_t Position);
		DCL_API std::size_t GetRootCount() const;
		DCL_API TTreeNode& GetRoot(std::size_t Index) const;
		DCL_API TComponentRef<TTreeNode> GetSelectedNode() const;
		DCL_API TComponentRef<TTreeNode> GetActivatedNode() const;
		DCL_API void SetSelectedNode(TComponentRef<TTreeNode> Node);
		DCL_API TComponentRef<TTreeNode> GetConfiguredSelectedNode() const;
		DCL_API void SetConfiguredSelectedNode(TComponentRef<TTreeNode> Node);
		DCL_API std::vector<TTreeViewMark> GetViewMarks() const;
		DCL_API void SetViewMarks(std::span<const TTreeViewMark> Marks);
		DCL_API TComponentRef<TImageList> GetImages() const;
		DCL_API void SetImages(TComponentRef<TImageList> Value);
		DCL_API void BeginUpdate();
		DCL_API void EndUpdate();
		DCL_API TEvent<>& GetOnSelectionChange() noexcept;
		DCL_API TEvent<>& GetOnActivate() noexcept;
		using TIdentityClass = TTreeView;
		DCL_API static const TClassIdentity& StaticIdentity();
		DCL_API static const TClassDescriptor& StaticClass();
		DCL_API const TClassIdentity& GetClassIdentity() const override;

	protected:
		DCL_API bool ReflectedMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API bool NativeMessage(UINT Message, WPARAM WParam, LPARAM LParam, LRESULT& Result) override;
		DCL_API LRESULT DispatchWindowMessage(Detail::TWindowMessage& Event) override;
		DCL_API std::unique_ptr<TAccessiblePeer> CreateAccessibilityPeer() override;
		DCL_API std::optional<TContentColorDefaults> GetContentColorDefaults() const override;
		DCL_API void PresentationChanged(const TPresentationChange&) override;
		DCL_API ~TTreeView() noexcept override;
		DCL_API const wchar_t* NativeCreationText() const override;
		DCL_API void ApplyCaption(const std::wstring&) override;
		DCL_API void PrepareOwnedComponentAdoption(TComponent& Component) override;
		DCL_API void OwnedComponentAdded(TComponent& Component) noexcept override;
		DCL_API void PrepareOwnedComponentRemoval(TComponent& Component) override;
		DCL_API void OwnedComponentRemoved(TComponent& Component) noexcept override;
		DCL_API void PrepareOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>>) override;
		DCL_API void OwnedComponentsRemoved(std::span<const TComponentRef<TComponent>>) noexcept override;
		DCL_API void ValidatePreparedOwnedComponentAdoption(const TComponent&) const override;
		DCL_API void ValidatePreparedOwnedComponentRemoval(const TComponent&) const override;
		DCL_API void ValidatePreparedOwnedComponentsRemoval(std::span<const TComponentRef<TComponent>>) const override;

	private:
		DCL_API bool FilterDesignInput(const Detail::TDesignInputQuery& Query) const override;
		friend struct Detail::TTreeAccessibilityAccess;
		DCL_API std::shared_ptr<Detail::TPreparedImageClient> PrepareImageSourceChange(Detail::TImageSourceChange&) override;
		static constexpr std::optional<TContentColorDefaults> ColorDefaults_ =
			TContentColorDefaults{ TSystemColor::Window, TSystemColor::WindowText };
		DCL_API void ApplyNativeContentColors(const Detail::TNativeContentColors&) override;
		DCL_API bool HasNativePresentationWork() const noexcept override;
		DCL_API std::shared_ptr<Detail::TPreparedControlPresentation> PrepareNativePresentation(TDpi) override;
		friend struct Detail::TCollectionAccess;
		std::shared_ptr<Detail::TTreeState> Tree_;
		std::shared_ptr<Detail::TPreparedTreeMembership> PreparedMembership_;
		struct TReadOnlyWrite;
		bool EditLabelEvent(TComponentRef<TTreeNode> Node, bool Starting, std::wstring_view Text);
		void ApplyLabelEditStyle();
		template<bool TTreeView::* Slot>
		static std::unique_ptr<TPreparedPropertyWrite> PrepareBranchStyle(
			TComponent&, std::span<const TPropertyValue>, std::span<const TPropertyValue>);
		void ApplyBranchStyle();
		struct TChecksWrite;
		void ApplyTreeTheme(bool HighContrast);
		bool ClassicTheme_ = false;
		bool ShowButtons_ = true;
		bool ShowLines_ = true;
		bool ShowRoot_ = true;
		bool CheckBoxes_ = false;
		TTreeCheckStyles CheckStyles_ = TTreeCheckStyles::None;
		TEvent<const TTreeCheckChange&, bool&> OnCheckStateChanging_;
		TEvent<const TTreeCheckChange&> OnCheckStateChanged_;
		bool ReadOnly_ = false;
		TEvent<TTreeExpansion&> OnExpanding_;
		TEvent<TTreeLabelEdit&> OnEditing_, OnEdited_;
		TEvent<> OnSelectionChange_, OnActivate_;
	};
}
