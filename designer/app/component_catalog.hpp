#pragma once
#include <dcl/designer_host.hpp>
#include <optional>

namespace DclDesigner
{
	struct TDesignerComponentEntry
	{
		const Dcl::TClassDescriptor* Type;
		std::wstring DisplayName, Category;
		std::uint64_t CategoryOrder;
		unsigned IconResource;
		std::string NameSeed;
		std::size_t ImageIndex;
		std::wstring PlacementCaption;
		bool ToolboxPlaceable, TrayItem;
		HINSTANCE ResourceModule;
		std::vector<std::wstring> Tags, Keywords;

		bool IsVisual() const noexcept
		{
			return Type->GetVisualCapabilities().Visual;
		}

		bool IsPlaceable() const noexcept
		{
			return ToolboxPlaceable;
		}
	};

	class TDesignerComponentCatalog
	{
	public:
		TDesignerComponentCatalog(const Dcl::TClassRegistry& Registry, HINSTANCE Module, std::span<const TComponentPresentation> Presentation);
		static std::span<const TComponentPresentation> Builtins();

		std::size_t GetCount() const noexcept
		{
			return Entries_.size();
		}

		const TDesignerComponentEntry& GetEntry(std::size_t Index) const
		{
			return Entries_.at(Index);
		}

		const TDesignerComponentEntry& Find(std::string_view ClassName) const;
		const TDesignerComponentEntry& RequireNodeEntry(const Dcl::TFormNode&, std::string_view Operation) const;
		std::wstring NodeDisplayName(const Dcl::TFormNode&) const;
		std::size_t NodeImageIndex(const Dcl::TFormNode&) const;
		bool IsTrayNode(const Dcl::TFormNode&) const;

		const TDesignerComponentEntry& GetRoot() const
		{
			return Entries_.at(Root_);
		}

		const Dcl::TFormClassCatalog& GetFormCatalog() const
		{
			return *Forms_;
		}

	private:
		std::vector<TDesignerComponentEntry> Entries_ = std::vector<TDesignerComponentEntry>(0);
		std::size_t Root_ = 0;
		std::optional<Dcl::TFormClassCatalog> Forms_;
	};
}
