# Load a form at run time

`LoadForm` creates the components of a form file while the program runs. Use it when the form is not known when you build the program, for example for forms that a user can edit. For the forms of your own program, use the [generated bindings](form-bindings-usage.md). They check the form at build time, give you typed fields and need no form file at run time.

Include `<dcl/forms.hpp>` and link `Dcl::Forms`.

```cpp
#include <dcl/form_files.hpp>
#include <dcl/forms.hpp>

class TCounterForm final : public Dcl::TForm
{
public:
	explicit TCounterForm(Dcl::TConstructionKey Key)
		: TForm(Key)
	{
	}

	void Count(Dcl::TComponent&)
	{
		Status.Get()->SetCaption(L"Button clicks: " + std::to_wstring(++Clicks));
	}

	Dcl::TComponentRef<Dcl::TLabel> Status;
	int Clicks = 0;
};

void RunCounter(Dcl::TUiContext& Context, Dcl::TApplication& App, const std::filesystem::path& Path)
{
	const Dcl::TTypedFormRuntimeAdapter<TCounterForm> Adapter(
		[](TCounterForm&, Dcl::THandlerTable<TCounterForm>& Handlers)
		{
			Handlers.Register<&TCounterForm::Count>("OnButtonClick");
		},
		[](TCounterForm& Form, const Dcl::TFormLookup&)
		{
			Form.Status = Dcl::GetFormComponent<Dcl::TLabel>(Form, "Status");
		});
	Dcl::TFormLoadOptions Options;
	Options.Components = Dcl::GetBuiltinFormComponents();
	Options.RuntimeAdapter = &Adapter;
	const auto Document = Dcl::ReadFormFile(Path, Options.Components->GetCatalog());
	auto Loaded = Dcl::LoadForm(Context, Document, Options);
	Loaded.GetRoot().Show();
	App.Run(Loaded.GetRoot());
}
```

`LoadForm` also accepts the text of a form file or the `TEmbeddedForm` of a generated header. Loading creates the components, sets their properties and connects their events. It shows nothing and creates no windows. Event handlers do not run while the form loads.

`examples/loaded-form.cpp` is a complete program. From `repo/`:

```sh
../build/msvc-x64/Debug/dcl_loaded_form_example.exe examples/loaded-form.dclForm
```

## Options

| `TFormLoadOptions` | Meaning |
| --- | --- |
| `Components` | The classes that the form can use. Required, a null pointer throws `std::invalid_argument`. |
| `RuntimeAdapter` | Creates the form object and connects its handlers and fields. |
| `FrameAdapter` | Returns the adapter for a [frame](form-file-usage.md#frames) file, or null for a frame without its own code. |
| `Mode` | Runtime by default, or `TConstructionMode::Design()`. |
| `Limits` | Limits for files from untrusted sources, see [Form files](form-codec-usage.md#errors). |

The overloads without options use the built-in classes and no adapter. A form that names event handlers needs an adapter that registers all of them. Otherwise loading fails.

A form that uses automatic dragging, docking, a dock tab set or a control bar needs the docking support. The built-in set includes it. For a set of your own, call `EnableDocking()` on it before loading.

## Your form class

`TTypedFormRuntimeAdapter<T>` takes three functions, all optional: one that registers the handlers, one that sets the fields, and one that creates the object. Without the last one, the adapter uses `MakeComponent<T>`.

The constructor of the class runs before the components of the file exist. It must not create components. Set fields and start work in the second function, or in `OnShow`. `IsLoading()` returns true while the form loads.

## The loaded form

`TLoadedForm` owns the form and all its components. It can be moved, not copied. Destroying it deletes the form. The `TUiContext` must live longer.

```cpp
auto Loaded = Dcl::LoadForm(Context, Document, Options);
auto Apply = Dcl::GetFormComponent<Dcl::TButton>(Loaded.GetRoot(), "Apply");
auto Street = Dcl::GetFormComponent<Dcl::TTextEdit>(Loaded.GetRoot(), "Shipping.Street");
Apply.Get()->SetEnabled(false);
```

`GetFormComponent<T>` finds a component by the names of its owners. This is the ownership path, so a button in a panel is still `Apply` when the form owns it. A missing component or a wrong type throws `std::invalid_argument`. The result is a `TComponentRef`, which becomes empty when the component is deleted.

`GetReference<T>(Id)` does the same with an ID from the document. `GetSource()` returns the document the form was loaded from. For a form from generated code it throws `std::logic_error`, as do all these functions when the form has been deleted or the `TLoadedForm` is empty.

Timers, tray icons and application event components start when loading has finished.

## Design mode

`TConstructionMode::Design()` loads a preview. The adapter is not used and events stay empty, so handler names do not matter. You can show a design form, but `Run` refuses it.

## Errors

| Exception | Cause |
| --- | --- |
| `TFormError` | The content of the file is invalid. |
| `TFormLoadError` | A component could not be created, a value was refused, or an adapter function failed. |

`TFormLoadError::GetDiagnostic()` returns the `Phase`, the `Path` in the document, the `ComponentId` and the original exception in `Cause`. After an error, everything that loading had created is deleted.
