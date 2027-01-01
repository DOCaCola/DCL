#pragma once
#include <dcl/windows_layout.hpp>
#include <dcl/compiled_forms.hpp>
#include <dcl/windows_widgets.hpp>
#include <dcl/windows_menus.hpp>
#include <dcl/windows_bars.hpp>
#include <dcl/windows_pages.hpp>
#include <dcl/windows_tree.hpp>
#include <map>

namespace Dcl
{
	class TCompiledFrameOrigins;
}

namespace Dcl::Detail
{
	struct TDesignNativeOrigin;

	struct TModuleLinks
	{
		struct TLink
		{
			std::size_t Node;
			std::string_view Property;
			TComponentRef<TComponent> Target;
		};

		std::vector<TLink> Links;
		static TDataModule* Find(TUiContext&, std::string_view);
		static void Publish(TComponent&);
		void Resolve(TLoadedFormStorage&, std::span<const std::string_view>, std::span<const TModuleReference>,
			std::span<const TComponentRef<TDataModule>> DesignModules = {});
		template<class F>
		void Write(TLoadedFormStorage&, const TLink&, F Set) const;
		void Apply(TLoadedFormStorage&, TReferenceLoadPhase) const;
		void Bind(TLoadedFormStorage&, std::size_t, void (*Set)(TComponent&, TComponent&)) const;
		TComponentRef<TComponent> Expected(std::size_t, std::string_view) const;
	};

	struct TLoadedFormStorage
	{
		struct TEntry
		{
			TComponentRef<TComponent> Reference;
			const TClassDescriptor* Type = nullptr;
			const TClassDescriptor* PropertyType = nullptr;
			std::size_t Owner = static_cast<std::size_t>(-1);
			std::string Path;

			TEntry()
				: Path("")
			{
			}

			TEntry(const TEntry&) = default;
		};

		std::shared_ptr<const TFormComponentSet> Components;
		TModuleLinks Modules;
		TComponentPtr<TComponent> Root;
		const std::type_info* RootType = nullptr;
		std::optional<TFormDocument> Source;
		const TCompiledFrameOrigins* CompiledOrigins = nullptr;
		std::vector<TEntry> Entries;
		std::map<std::string_view, std::size_t> Index;
		std::shared_ptr<const TDesignNativeOrigin> NativeOrigin;

		TLoadedFormStorage() = default;

		explicit TLoadedFormStorage(TFormDocument Document)
			: Source(std::move(Document))
			, Entries(Source->GetData().Nodes.size())
		{
			const auto& Data = Source->GetData();
			for (std::size_t Position = 0; Position < Entries.size(); ++Position)
			{
				Index.emplace(Data.Nodes[Position].Id, Position);
			}
		}
	};
}
