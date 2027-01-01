#pragma once
#include <dcl/windows_tree.hpp>
#include <dcl/windows_design.hpp>
#include <dcl/windows_bars.hpp>
#include <dcl/designer_editing.hpp>

namespace Dcl::Detail
{
	enum class TProjectionContext;
}

namespace DclDesigner
{
	class TDesignerShell;
	struct TDesignerTestAccess;

	class TToolbarEditor final : public Dcl::TForm
	{
	public:
		TToolbarEditor(Dcl::TConstructionKey Key, TDesignerShell& Shell, std::uint64_t Session, std::string BarId);

	private:
		friend class TDesignerShell;
		friend class TToolbarPreviewPanel;
		friend struct TDesignerTestAccess;
		~TToolbarEditor() noexcept override;
		struct TNativeState;

		struct TEntry
		{
			std::string Id = "";
			Dcl::TComponentRef<Dcl::TTreeNode> Node;
			bool Expanded = true;
		};

		bool Eligible() const;
		bool Contains(const Dcl::TFormDocument& Document, std::string_view Id) const;
		void Sync();
		void Sync(Dcl::Detail::TProjectionContext);
		void Select();
		Dcl::TLoadedForm PreparePreview(const Dcl::TFormDocument&);
		void SelectPreview(Dcl::TComponentRef<Dcl::TToolBarButton>);
		void ResizePreview(Dcl::TPixelSize);
		void Open(int ShowCommand);
		static LRESULT CALLBACK Message(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR) noexcept;
		Dcl::TComponentRef<TDesignerShell> Shell_;
		const std::uint64_t Session_;
		const std::string BarId_;
		std::uint64_t Generation_ = 0;
		bool Projecting_ = false, Ready_ = false, ViewFailed_ = false;
		Dcl::TTreeView* Tree_ = nullptr;
		Dcl::TToolBar* Toolbar_ = nullptr;
		std::vector<TEntry> Entries_ = std::vector<TEntry>(0);
		std::shared_ptr<TNativeState> Native_;
		Dcl::TPanel* PreviewPanel_ = nullptr;
		Dcl::TLoadedForm PreviewGraph_;
		static LRESULT CALLBACK PreviewMessage(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR) noexcept;
	};
}
