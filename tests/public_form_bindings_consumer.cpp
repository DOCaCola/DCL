#include "GeneratedExample.hpp"
#include "typed_event_behavior.hpp"
#include "native_range_generated_behavior.hpp"
#include "control_input_generated_behavior.hpp"
#include "painted_controls_generated_behavior.hpp"
#include <cstdio>
static_assert(std::same_as<decltype(DclForm_GeneratedExample::Fields{}.Field_Check), Dcl::TComponentRef<Dcl::TCheckBox>>);
static_assert(std::same_as<decltype(DclForm_GeneratedExample::Fields{}.Field_Frame), Dcl::TComponentRef<Dcl::TGroupBox>>);
static_assert(std::same_as<decltype(DclForm_GeneratedExample::Fields{}.Field_Radio), Dcl::TComponentRef<Dcl::TRadioButton>>);
static_assert(std::same_as<decltype(DclForm_GeneratedExample::Fields{}.Field_Choices), Dcl::TComponentRef<Dcl::TRadioGroup>>);

static_assert(std::same_as<decltype(DclForm_GeneratedExample::Fields{}.Field_ApplicationStatus), Dcl::TComponentRef<Dcl::TStatusBar>>);
static_assert(std::same_as<decltype(DclForm_GeneratedExample::Fields{}.Field_Choice), Dcl::TComponentRef<Dcl::TComboBox>>);
static_assert(std::same_as<decltype(DclForm_GeneratedExample::Fields{}.Field_ListChoice), Dcl::TComponentRef<Dcl::TListBox>>);
static_assert(std::same_as<decltype(DclForm_GeneratedExample::Fields{}.Field_ApplicationActions), Dcl::TComponentRef<Dcl::TActionList>>);
static_assert(std::same_as<decltype(DclForm_GeneratedExample::Fields{}.Field_MainMenu), Dcl::TComponentRef<Dcl::TMainMenu>>);
static_assert(std::same_as<decltype(DclForm_GeneratedExample::Fields{}.Field_CommandsBar), Dcl::TComponentRef<Dcl::TToolBar>>);
static_assert(std::same_as<decltype(DclForm_GeneratedExample::Fields{}.Field_SharedPopup), Dcl::TComponentRef<Dcl::TContextMenu>>);

class TBehavior final : public Dcl::TForm
{
public:
	explicit TBehavior(Dcl::TConstructionKey Key)
		: TForm(Key)
	{
	}

	DclForm_GeneratedExample::Fields FormFields;

	void Handle_OnPopupOpening(Dcl::TComponent&)
	{
	}

	void Handle_OnPopupLocalClick(Dcl::TComponent&)
	{
	}

	void Handle_OnPopupBoundClick(Dcl::TComponent&)
	{
	}

	void Handle_OnStatusBarPanel(Dcl::TComponent&)
	{
	}

	void Handle_OnMenuOpening(Dcl::TComponent&)
	{
	}

	void Handle_OnBoundMenuClick(Dcl::TComponent&)
	{
	}

	void Handle_OnLocalMenuClick(Dcl::TComponent&)
	{
	}

	void Handle_OnLocalToolbarClick(Dcl::TComponent&)
	{
	}

	void Handle_OnBoundToolbarClick(Dcl::TComponent&)
	{
	}

	void Handle_OnBoundButtonClick(Dcl::TComponent&)
	{
	}

	void Handle_OnActionExecute(Dcl::TComponent&)
	{
	}

	void Handle_OnActionUpdate(Dcl::TComponent&)
	{
	}

	void Handle_OnApply(Dcl::TComponent& Sender)
	{
		Sender.SetName("ApplyButton");
	}

	void Handle_OnListSelection(Dcl::TComponent&)
	{
	}

	void Handle_OnTextChange(Dcl::TComponent&)
	{
	}

	void Handle_OnTextAccept(Dcl::TComponent&)
	{
	}

	void Handle_OnComboSelection(Dcl::TComponent&)
	{
	}

	void Handle_OnComboEdit(Dcl::TComponent&)
	{
	}

	void Handle_OnTextCancel(Dcl::TComponent&)
	{
	}
};

int main()
{
	VerifyTypedGeneratedConsumer();
	VerifyNativeRangeGeneratedConsumer();
	VerifyControlInputGeneratedConsumer();
	VerifyPaintedGeneratedConsumer();
	Dcl::TUiContext Context;
	const auto Adapter = DclForm_GeneratedExample::MakeAdapter<TBehavior>();
	static_assert(!std::is_invocable_v<decltype(DclForm_GeneratedExample::Load), Dcl::TUiContext&, const Dcl::TFormLoadOptions&>);
	Dcl::TCompiledFormLoadOptions Options;
	Options.RuntimeAdapter = &Adapter;
	auto Loaded = DclForm_GeneratedExample::Load(Context, Options);
	auto& Root = dynamic_cast<TBehavior&>(Loaded.GetRoot());
	std::printf("PUBLIC_CONSUMER runtime typed=passed ready=%d handle=%d state=%d radio=%d parent=%d index_is_1=%d columns=%d\n",
		Root.IsApplicationReady(), Root.HandleAllocated(), static_cast<int>(Root.FormFields.Field_Check.Get()->GetState()),
		Root.FormFields.Field_Radio.Get()->GetChecked(), Root.FormFields.Field_Radio.Get()->GetParent() == Root.FormFields.Field_Frame.Get(),
		Root.FormFields.Field_Choices.Get()->GetItemIndex() == 1, Root.FormFields.Field_Choices.Get()->GetColumns());
	if (!Root.IsApplicationReady() || Root.HandleAllocated() || Root.FormFields.Field_Check.Get()->GetState() != Dcl::TCheckBoxState::Grayed ||
		!Root.FormFields.Field_Radio.Get()->GetChecked() || Root.FormFields.Field_Radio.Get()->GetParent() != Root.FormFields.Field_Frame.Get() ||
		Root.FormFields.Field_Choices.Get()->GetItemIndex() != 1 || Root.FormFields.Field_Choices.Get()->GetColumns() != 2)
		return 1;
	Options.Mode = Dcl::TConstructionMode::Design();
	auto Design = DclForm_GeneratedExample::Load(Context, Options);
	const auto Check = Design.GetReference<Dcl::TCheckBox>("0000000000000000000000000000001c");
	const auto Radio = Design.GetReference<Dcl::TRadioButton>("0000000000000000000000000000001e");
	const auto Group = Design.GetReference<Dcl::TRadioGroup>("0000000000000000000000000000001f");
	std::printf("PUBLIC_CONSUMER design ready=%d handle=%d state=%d radio=%d index_is_1=%d\n", Design.GetRoot().IsApplicationReady(),
		Design.GetRoot().HandleAllocated(), static_cast<int>(Check.Get()->GetState()), Radio.Get()->GetChecked(), Group.Get()->GetItemIndex() == 1);
	return !Design.GetRoot().IsApplicationReady() && !Design.GetRoot().HandleAllocated() && Check.Get()->GetState() == Dcl::TCheckBoxState::Grayed &&
			Radio.Get()->GetChecked() && Group.Get()->GetItemIndex() == 1
		? 0
		: 1;
}
