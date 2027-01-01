#pragma once
#include <dcl/windows_tree.hpp>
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

	class TMenuEditor final : public Dcl::TForm
	{
	public:
		TMenuEditor(Dcl::TConstructionKey Key, TDesignerShell& Shell, std::uint64_t Session, std::string MainMenu);

	private:
		friend class TDesignerShell;
		friend struct TDesignerTestAccess;
		~TMenuEditor() noexcept override;
		struct TNativeState;

		struct TEntry
		{
			std::string Id;
			Dcl::TComponentRef<Dcl::TTreeNode> Node;
			bool Expanded = true;
		};

		bool Eligible() const;
		bool Contains(const Dcl::TFormDocument& Document, std::string_view Id) const;
		void Sync();
		void Sync(Dcl::Detail::TProjectionContext);
		void Select();
		void Open(int ShowCommand);
		static LRESULT CALLBACK Message(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR) noexcept;
		Dcl::TComponentRef<TDesignerShell> Shell_;
		const std::uint64_t Session_;
		const std::string MenuRoot_;
		std::uint64_t Generation_ = 0;
		bool Projecting_ = false, Ready_ = false, ViewFailed_ = false;
		Dcl::TTreeView* Tree_ = nullptr;
		Dcl::TToolBar* Toolbar_ = nullptr;
		std::vector<TEntry> Entries_ = std::vector<TEntry>(0);
		std::shared_ptr<TNativeState> Native_;
	};
}
