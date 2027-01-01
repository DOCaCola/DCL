#pragma once
#include <dcl/designer_editing.hpp>
#include <dcl/windows_tree.hpp>

namespace DclDesigner
{
	class TDesignerShell;
	struct TDesignerTestAccess;

	struct TParentMovePlan
	{
		Dcl::TDocumentSnapshot Snapshot;
		std::unique_ptr<Dcl::TDocumentEdit> Base;
		std::uint64_t Session = 0, Generation = 0;
		std::vector<std::string> Selection, Roots;

		struct TView
		{
			std::string Id;
			Dcl::TComponentRef<Dcl::TControl> Control;
			Dcl::TComponentRef<Dcl::TWinControl> Transport;
			Dcl::TDpi Dpi{ 96 };
			Dcl::TComponentId Parent = 0;
			HWND Window = nullptr;
			std::uint64_t Layout = 0;
			POINT Origin{}, Position{};
		};

		std::vector<TView> Views;

		struct TChoice
		{
			std::string Id, Parent;
			std::wstring Label;
		};

		std::vector<TChoice> Choices;
	};

	class TParentPicker final : public Dcl::TForm
	{
	public:
		TParentPicker(Dcl::TConstructionKey, TDesignerShell&, std::shared_ptr<const TParentMovePlan>);

	private:
		friend class TDesignerShell;
		friend struct TDesignerTestAccess;
		~TParentPicker() noexcept override = default;
		void Resize(Dcl::TPixelSize) override;
		Dcl::TModalResult Execute(int);
		void Selected();
		void Accept();
		static LRESULT CALLBACK Message(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR) noexcept;
		Dcl::TComponentRef<TDesignerShell> Shell_;
		std::shared_ptr<const TParentMovePlan> Plan_;

		struct TRow
		{
			std::string Id;
			Dcl::TComponentRef<Dcl::TTreeNode> Node;
		};

		std::vector<TRow> Rows_;
		Dcl::TTreeView* Tree_ = nullptr;
		Dcl::TLabel *Source_ = nullptr, *Destination_ = nullptr, *Status_ = nullptr;
		Dcl::TButton *Ok_ = nullptr, *Cancel_ = nullptr;
		std::string Choice_;
		std::exception_ptr ActorError_;
	};
}
