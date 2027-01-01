#include <dcl/designer_editing.hpp>
#include "editing_graph_document.hpp"
#ifdef _WINDOWS_
#error DesignerCore consumer must not acquire Windows headers.
#endif
int main()
{
	Dcl::TEditingSession Session(GraphFixture::Graph(), GraphFixture::Classes());
	auto Edit = Session.BeginEdit("public link consumer");
	Edit.Rename(EditingFixture::First, "ApplyButton");
	return Session.Commit(std::move(Edit)) && Session.Undo() && Session.Redo() ? 0 : 1;
}
