namespace Detail
{
	TForm* ParentForm(const TWinControl&);
	DCL_API TForm* ComponentCommandRoot(const TControl&, const TControl* Override = nullptr, TWinControl* Parent = nullptr);
	DCL_API TForm* ComponentCommandRoot(const TComponent&, const TControl* Visual, const TControl* Override, TWinControl* Parent);
	bool ModuleCommand(const TComponent& Component);
	const TControl* CommandDocument(const TComponent& Component);
	TForm* FrameCommandRoot(const TActionList& List, const TControl* Moving = nullptr, TWinControl* Parent = nullptr);
	bool IncludesActionList(const TForm& Root, const TActionList* FormActions, const TActionList* List);
	bool ValidControlAction(const TControl& Control, const TAction& Action);
}
