#pragma once
#include <dcl/designer_editing.hpp>
#include <dcl/windows_list_data_dialog.hpp>

namespace DclDesigner
{
	class TDocumentListDraft final : public Dcl::TListDataDraft
	{
	public:
		TDocumentListDraft(Dcl::TDocumentEdit, std::string);

		const Dcl::TListDataEditValue& GetValue() const noexcept override
		{
			return Value_;
		}

		const Dcl::TFormDocument& GetDocument() const
		{
			return Edit_.GetDocument();
		}

	private:
		Dcl::TListDataDraftPreparation DoPrepare(const Dcl::TListDataEditValue&) const override;
		Dcl::TDocumentEdit Edit_;
		std::string Target_;
		Dcl::TListDataEditValue Value_;
	};
}
