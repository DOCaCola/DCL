# From the designer to an application

This guide follows a form from the designer into a program. The finished example is in `examples/generated-form`:

| File | Contents |
| --- | --- |
| `MainForm.dclForm` | The form, edited in the designer |
| `behavior.hpp`, `behavior.cpp` | The form class with the event handlers |
| `main.cpp` | Creates the form and runs the program |
| `CMakeLists.txt` | Generates the header from the form |

## 1. Design the form

Open the form in the designer:

```sh
../build/msvc-x64/Debug/dcl_designer.exe --form examples/generated-form/MainForm.dclForm
```

Give every control that your code uses a clear name. On the **Events** page of the inspector, enter a name for each event you want to handle, for example `OnApply` for the `OnClick` event of a button. Then save.

## 2. Generate the header

`dcl_generate_form_header` in `CMakeLists.txt` creates `GeneratedExample.hpp` from the form at each build. The name of the header determines the namespace, here `DclForm_GeneratedExample`. [Form bindings](form-bindings-usage.md) describes the options.

## 3. Write the handlers

The form class has the member `FormFields` with one field per component, and a public function `Handle_<name>` for each handler name:

```cpp
class TOrderForm final : public Dcl::TForm
{
public:
	explicit TOrderForm(Dcl::TConstructionKey Key)
		: TForm(Key)
	{
	}

	DclForm_Order::Fields FormFields;

	void Handle_OnApply(Dcl::TComponent&)
	{
		auto& Choice = *FormFields.Field_Choice.Get();
		SetCaption(L"Choice: " + std::wstring(Choice.GetEditText()));
	}
};
```

If a function is missing or has the wrong parameters, the program does not compile.

## 4. Run the form

`main.cpp` creates a `TUiContext` and a `TApplication`, loads the form with the generated `Load` function, shows it and runs the message loop. It also prints the errors that can occur while loading.

```sh
cmake --build --preset msvc-debug --target run_dcl_generated_form_example
```

The program does not read `MainForm.dclForm`. The form is part of the executable.

## Change the form later

Edit and save the form in the designer, then build again. New components appear as fields. For a new handler name, add the function. After you rename a component or a handler, change the name in your code too. The compiler shows the places.

The example also shows text input, lists, menus, toolbars and shared actions. For forms with classes of your own, see [Component packages](component-packages-usage.md).
