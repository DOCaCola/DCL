#include <dcl/forms.hpp>

namespace Dcl
{
	TLoadedForm LoadForm(TUiContext& Context, const TFormDocument& Document)
	{
		TFormLoadOptions Options;
		Options.Components = GetBuiltinFormComponents();
		return LoadForm(Context, Document, Options);
	}

	TLoadedForm LoadForm(TUiContext& Context, const TEmbeddedForm& Source)
	{
		TFormLoadOptions Options;
		Options.Components = GetBuiltinFormComponents();
		return LoadForm(Context, Source, Options);
	}

	TLoadedForm LoadForm(TUiContext& Context, std::string_view Utf8)
	{
		TFormLoadOptions Options;
		Options.Components = GetBuiltinFormComponents();
		return LoadForm(Context, Utf8, Options);
	}

	TCapturedForm Detail::CaptureTypedFullForm(TComponent& Root, const std::type_info& Type)
	{
		TFormCaptureOptions Options;
		Options.Components = GetBuiltinFormComponents();
		return CaptureTypedForm(Root, Type, Options);
	}

	TCapturedForm CaptureForm(TDataModule& Root)
	{
		return CaptureForm<TDataModule>(Root);
	}

	TCapturedForm CaptureForm(TFrame& Root)
	{
		return CaptureForm<TFrame>(Root);
	}

	TCapturedForm CaptureForm(TForm& Root)
	{
		return CaptureForm<TForm>(Root);
	}
}
