#pragma once
#include <dcl/forms.hpp>

namespace DclDesigner
{
	enum class TPreviewKind
	{
		Actual,
		Unavailable,
		Blocked
	};

	struct TPreviewEntry
	{
		std::string OriginalId = "", ProjectionId = "", Reason = "";
		TPreviewKind Kind = TPreviewKind::Actual;
		std::vector<std::string> OmittedReferences = std::vector<std::string>(0);
	};

	struct TDesignerPreviewPlan
	{
		Dcl::TFormDocument Document;
		std::shared_ptr<const Dcl::TFormComponentSet> Components;
		std::vector<TPreviewEntry> Entries = std::vector<TPreviewEntry>(0);
	};

	class TDesignerPreviewFactoryScope final
	{
	public:
		explicit TDesignerPreviewFactoryScope(std::shared_ptr<const Dcl::TFormComponentSet>);
		~TDesignerPreviewFactoryScope() noexcept;
		TDesignerPreviewFactoryScope(const TDesignerPreviewFactoryScope&) = delete;
		TDesignerPreviewFactoryScope& operator=(const TDesignerPreviewFactoryScope&) = delete;
		static const Dcl::TClassDescriptor& CurrentDescriptor();

	private:
		std::shared_ptr<const Dcl::TFormComponentSet> Components_;
		const Dcl::TClassDescriptor* Previous_;
	};

	const TPreviewEntry& PreviewEntry(std::span<const TPreviewEntry>, std::string_view OriginalId);
	TDesignerPreviewPlan PrepareDesignerPreview(
		const Dcl::TFormDocument&, const Dcl::TFormClassCatalog&, std::shared_ptr<const Dcl::TFormComponentSet>);
}
