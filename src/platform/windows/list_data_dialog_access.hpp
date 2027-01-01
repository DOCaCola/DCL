#pragma once
#include <dcl/windows_list_data_dialog.hpp>

namespace Dcl::Detail
{
	struct TListDataDialogAccess
	{
		DCL_API static void Opened(void (*)(TListDataDialog&));
		DCL_API static void Visibility(int);
		DCL_API static int Visibility();
		DCL_API static void Hooks(TListDataDialog&, std::function<void(TForm&)>, std::function<void(TListDataDialog&)>, std::function<void(TForm&)>,
			std::function<void(std::exception_ptr)>);

		static const TListDataDraft& Draft(TListDataDialog& E)
		{
			return *E.Draft_;
		}

		static TListView& Rows(TListDataDialog& E)
		{
			return *E.Rows_;
		}

		static TToolBar& Tools(TListDataDialog& E)
		{
			return *E.Tools_;
		}

		static TListDataEditorKind Kind(TListDataDialog& E)
		{
			return E.Kind_;
		}

		static bool Ready(TListDataDialog& E)
		{
			return E.Ready_;
		}

		static std::exception_ptr Error(TListDataDialog& E)
		{
			return E.OperationError_;
		}

		static bool FieldsValid(TListDataDialog& E)
		{
			return E.FieldsValid_;
		}

		static bool Current(TListDataDialog& E)
		{
			return E.Current();
		}

		static std::optional<std::size_t> Selection(TListDataDialog& E)
		{
			return E.Selection_;
		}

		static bool Accepted(TListDataDialog& E)
		{
			return E.Accepted_.has_value();
		}

		static bool Accepting(TListDataDialog& E)
		{
			return E.Accepting_;
		}

		static std::wstring_view Status(TListDataDialog& E)
		{
			return E.Status_->GetCaption();
		}

		static void Accept(TListDataDialog& E)
		{
			E.Accept();
		}

		static void Project(TListDataDialog& E)
		{
			E.Project();
		}

		static void Abort(TListDataDialog& E)
		{
			E.Abort();
		}
	};
}
