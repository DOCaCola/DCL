#pragma once
#include <dcl/designer_editing.hpp>
#include <dcl/windows_tree.hpp>
#include <dcl/windows_dialogs.hpp>

namespace Dcl::Detail
{
	enum class TProjectionContext;
}

namespace DclDesigner
{
	class TDesignerShell;
	struct TDesignerTestAccess;

	class TTreeItemsEditor final : public Dcl::TForm
	{
	public:
		TTreeItemsEditor(Dcl::TConstructionKey, TDesignerShell&, std::string Tree);

	private:
		friend class TDesignerShell;
		friend struct TDesignerTestAccess;
		~TTreeItemsEditor() noexcept override = default;
		void Resize(Dcl::TPixelSize) override;
		Dcl::TModalResult Execute(int ShowCommand);
		bool Current();
		bool ContextCurrent();
		void Abort();
		void Project();
		void ProjectCore();
		void Populate();
		void Selected();
		void FieldsChanged();
		void ConfiguredChanged();
		void ChooseColor();
		void ChooseImage(bool Selected);
		void ProjectFields();
		void UpdateCommands();
		void UpdateCommands(Dcl::Detail::TProjectionContext);
		void Command(unsigned);
		void Accept();
		void Refuse(std::wstring_view);
		void Publish(Dcl::TDocumentEdit&&, std::string Selection);
		std::vector<std::string> Siblings(const Dcl::TFormDocument&, std::string_view Parent) const;
		void Place(Dcl::TDocumentEdit&, std::string_view Node, std::string_view Parent, std::size_t Position);
		static LRESULT CALLBACK Message(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR) noexcept;
		Dcl::TComponentRef<TDesignerShell> Shell_;
		Dcl::TDocumentSnapshot Snapshot_;
		const std::uint64_t Session_;
		const std::string Target_;
		std::vector<std::string> OriginalSelection_, ConfiguredChoices_;
		Dcl::TComponentRef<Dcl::TTreeView> TargetView_;
		Dcl::TComponentRef<Dcl::TImageList> Source_;
		std::uint64_t SourceRevision_ = 0;
		Dcl::TImageCollection SourceData_;
		Dcl::TPixelSize SourceSize_;
		Dcl::TLogicalSize SourceDisplaySize_;
		Dcl::TImageColorDepth SourceDepth_ = Dcl::TImageColorDepth::Color32;
		std::exception_ptr OperationError_;
		std::optional<Dcl::TDocumentEdit> Draft_;
		std::string Selection_;

		struct TRow
		{
			std::string Id;
			Dcl::TComponentRef<Dcl::TTreeNode> View;
		};

		std::vector<TRow> Rows_;
		Dcl::TTreeView* Tree_ = nullptr;
		Dcl::TToolBar* Tools_ = nullptr;
		Dcl::TActionList* Actions_ = nullptr;
		Dcl::TImageList *CommandImages_ = nullptr, *PreviewImages_ = nullptr;
		std::array<Dcl::TAction*, 8> Commands_{};
		Dcl::TTextEdit *Name_ = nullptr, *Text_ = nullptr, *Image_ = nullptr, *SelectedImage_ = nullptr;
		Dcl::TComboBox *Expanded_ = nullptr, *Configured_ = nullptr, *CheckState_ = nullptr;
		Dcl::TButton* TextColor_ = nullptr;
		std::array<Dcl::TLabel*, 8> Labels_{};
		Dcl::TLabel* Status_ = nullptr;
		Dcl::TButton *Ok_ = nullptr, *Cancel_ = nullptr, *ChooseImage_ = nullptr, *ChooseSelectedImage_ = nullptr;
		bool Projecting_ = false, FieldsValid_ = true, Ready_ = false, Accepting_ = false, Executing_ = false;
		int ShowCommand_ = SW_SHOWNORMAL;
	};
}
