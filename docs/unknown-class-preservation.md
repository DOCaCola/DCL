# Forms with unknown classes

A form can contain components from a [package](component-packages-usage.md) that is not loaded. The designer still opens it, shows a placeholder for each unknown component and saves its data unchanged. You can work on the rest of the form.

## Work in the designer

| While the class is missing | |
| --- | --- |
| Open, save | Possible. Class, properties, events and children of the component stay as they are in the file. |
| Select, rename | Possible. The inspector shows the other values read-only. |
| Edit other components | Possible. |
| Copy, cut, paste, delete, undo | Possible, together with the children. You cannot delete a component that an unknown component refers to. |
| Change values, events, position, owner, parent or order | Refused. |
| Move a known control out of an unknown container | Refused. |
| Place or paste into an unknown container | Refused. |
| Generate bindings or run the form | Refused. All classes must be available. |

The placeholder has a standard size and position in the preview, because only the missing class can interpret the stored ones. A label shows the reason when the preview is not complete. **Limited** means that a reference to an unknown component is left out of the preview. **Blocked** means that a known component cannot be shown because it depends on an unknown one. The form file is not affected.

### Restore the class

1. Enable the package in **Components > Packages**.
2. Save the form and close the designer.
3. Start the designer again and open the form.

The form is then checked completely again. If the class refuses a stored value, the designer reports the component, the class, the property and the reason, and keeps the previous form open.

A form never loads a package. You always choose packages yourself.

## Work with documents in code

The functions that read, check and write forms refuse unknown classes by default. Pass `TFormDocumentPolicy::DesignerPreserveUnknown` to keep them:

```cpp
const auto Policy = Dcl::TFormDocumentPolicy::DesignerPreserveUnknown;
auto Document = Dcl::ReadFormFile(Path, Catalog, {}, Policy);
for (const auto& Node : Document.GetData().Nodes)
	if (Node.Opaque)
		ReportMissingClass(Node.Name, Node.Class);
Dcl::SaveFormFile(Path, Document, Catalog, {}, Policy);
```

`TFormNode::Opaque` holds the data of an unknown component. `GetProperties()`, `GetEvents()` and `GetReferences()` return its entries. `GetJson()` of an entry returns a view of the original text, valid as long as the document or another copy of `Opaque` exists. The data is read-only.

`TFormClassCatalog::Classify` returns `Available`, `Ineligible` for a known class that cannot be used in a form, or `Unknown`. `Unresolved` in the document data lists the checks that could not run because a class is missing. It is not stored.

`LoadForm` and the bindings generator have no such option.

## Checks in your own classes

A component class can check the structure of a form, for example which children it accepts. In the designer such a check can meet a component whose class is unknown. It then has to leave out only the part that depends on this class.

- `TComponentGraphNode::IsClassAvailable()` tells whether the class is known. `GetClassNameUtf8()` always works.
- `RequireClass(Rule)` returns the class and throws `TComponentGraphUnavailable` if it is unknown. `Rule` is a short name for your check, which appears in messages. `GetValue` and `GetReference` take the same name.
- `View.Defer(Node, Rule)` records that a check has to wait for a class. Continue with the other nodes.
- `View.CheckRule(Function)` runs one check and records it as waiting if it needs an unknown class. All other exceptions still mean that the form is invalid.

Do not skip the whole check because one class is missing. Two known siblings that conflict must still be reported.
