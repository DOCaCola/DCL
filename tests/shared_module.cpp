#include "Shared.hpp"

namespace
{
	class TSharedModule final : public Dcl::TDataModule
	{
	public:
		using TDataModule::TDataModule;
		DclForm_Shared::Fields FormFields;
		bool Called = false;

		void Handle_ApplyChanges(Dcl::TComponent& Sender)
		{
			Called = FormFields.Field_Commands.Get()->GetAction(0).GetIdentity() == Sender.GetIdentity();
		}

		void Handle_Pulse(Dcl::TComponent& Sender)
		{
			Called = FormFields.Field_Clock.Get() == &Sender && FormFields.Field_Icons.Get()->GetCount() == 1 && FormFields.Field_Open;
		}
	};
}

Dcl::TLoadedForm LoadShared(Dcl::TUiContext& Ui, bool Compiled)
{
	const auto Adapter = DclForm_Shared::MakeAdapter<TSharedModule>();
	Dcl::TLoadedForm Module;
	if (Compiled)
	{
		Dcl::TCompiledFormLoadOptions Options;
		Options.RuntimeAdapter = &Adapter;
		Module = DclForm_Shared::Load(Ui, Options);
	}
	else
	{
		Dcl::TFormLoadOptions Options;
		Options.Components = DclForm_Shared::MakeComponentSet();
		Options.RuntimeAdapter = &Adapter;
		Module = Dcl::LoadForm(Ui, DclForm_Shared::GetSource(), Options);
	}
	auto& Shared = static_cast<TSharedModule&>(Module.GetModuleRoot());
	Shared.FormFields.Field_Clock.Get()->GetOnTimer().Invoke();
	if (!Shared.Called)
		throw std::logic_error("Data module handler or fields missing.");
	Shared.Called = false;
	if (!Shared.FormFields.Field_Commands.Get()->GetAction(0).Execute() || !Shared.Called)
		throw std::logic_error("Data module command handler missing.");
	return Module;
}
