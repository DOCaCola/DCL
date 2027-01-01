# Save a running form

`CaptureForm` turns a form in memory into a `TFormDocument`, which you can save as a [form file](form-file-usage.md). Use it for forms that your program builds in code, or for a loaded form that your program has changed. An editor that already works with a document can save that document directly and needs no capture.

Include `<dcl/forms.hpp>` and link `Dcl::Forms`.

```cpp
auto Loaded = Dcl::LoadForm(Context, Document, Options);
Loaded.GetRoot().SetCaption(L"New orders");
const auto Captured = Dcl::CaptureForm(Loaded);
Dcl::SaveFormFile(L"Orders.dclForm", Captured.GetDocument(), Options.Components->GetCatalog());
```

## What it captures

Capture reads the components that the form owns, their stored properties, their parents and order, and the names of their event handlers. It reads the values that the program set. What a user typed or selected is a separate value for many controls, see [text and lists](shell-widgets-usage.md) and [trees, combos and pages](native-collections-usage.md). Copy such a value to the property first if you want to save it.

Capture creates no windows, runs no handlers and changes nothing on the form. You can call it from an event handler.

## What to pass

| Call | For |
| --- | --- |
| `CaptureForm(Loaded)` | A form from `LoadForm` or a generated `Load`. |
| `CaptureForm(Previous)` | The same form again. `Previous` is the last `TCapturedForm`. |
| `CaptureForm(Form)` | A form that you created in code. |
| `CaptureForm<TMyForm>(Form)` | The same for a class of your own that is derived from `TForm`. |

The overloads for a `TFrame` capture a frame that was created on its own.

A second argument of type `TFormCaptureOptions` sets `Limits` and `Components`. The first two calls reuse the classes the form was loaded or captured with. For a form created in code, the overload without options uses the built-in classes. If you pass options, set `Components`. For a generated form with classes from a package, pass the set of its header:

```cpp
Dcl::TFormCaptureOptions CaptureOptions;
CaptureOptions.Components = DclForm_Main::MakeComponentSet();
const auto Captured = Dcl::CaptureForm(Loaded, CaptureOptions);
```

Every component has an ID in the document. Capture a changed form from the previous capture, so that components keep their IDs, including those you added after loading. IDs of deleted components are not used again. IDs are not stored in the file.

## Requirements

- Every event is empty or connected with `BindNamed` to a function of the form. A form with other handlers is refused, because the file can store only names. See [Typed events](typed-events.md).
- The form was created in Runtime mode. It has no owner component, no `WindowOwner`, and `UseOwnerCommands` is off.
- References point to components of the same form.
- The class of every component is registered. A component of a derived class that is not registered is refused, except the form itself with `CaptureForm<TMyForm>`.

## Result

`TCapturedForm` can be moved, not copied. `GetDocument()` stays valid after the form is deleted. `GetReference<T>(Id)` returns the live component for an ID and throws `std::logic_error` when it has been deleted.

## Errors

`TFormCaptureError::GetDiagnostic()` returns a `Code` such as `UnsupportedClass`, `InvalidRelationship` or `InvalidBinding`, the `Phase`, the `Path`, the `ComponentId` and the original exception in `Cause`. If the values do not form a valid document, capture throws `TFormError`.
