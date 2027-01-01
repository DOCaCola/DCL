# Class metadata

Form files, the designer and the property grid work with a component class through its metadata: a description of its properties, events and defaults. A class that you only create from C++ needs none. Add metadata when the class should be stored in a form file, edited in the designer or shown in a property grid.

Include `dcl/metadata.hpp`. To put the finished class into a package for the designer, continue with [Component packages](component-packages-usage.md).

## Describe a class

A class provides two static functions. `StaticIdentity()` holds the class name, its base class and the few traits that a running program needs. `StaticClass()` holds the full description.

```cpp
class TSample : public Dcl::TComponent
{
public:
	explicit TSample(Dcl::TConstructionKey Key);
	std::int64_t GetValue() const;
	void SetValue(std::int64_t Value);

	using TIdentityClass = TSample;
	static const Dcl::TClassIdentity& StaticIdentity();
	static const Dcl::TClassDescriptor& StaticClass();
	const Dcl::TClassIdentity& GetClassIdentity() const override;
};

const Dcl::TClassIdentity& TSample::StaticIdentity()
{
	static const Dcl::TClassIdentity Identity("TSample", &Dcl::TComponent::StaticIdentity());
	return Identity;
}

const Dcl::TClassDescriptor& TSample::StaticClass()
{
	static const Dcl::TClassDescriptor Type = []
	{
		std::vector Properties{ Dcl::MakeProperty<TSample, std::int64_t, &TSample::GetValue, &TSample::SetValue>(
			"Value", nullptr, Dcl::TPropertyRole::PersistentValue, nullptr, L"Number shown in the sample.") };
		std::vector Defaults{ Dcl::TPropertyAssignment{ "Value", std::int64_t{ 0 } } };
		return Dcl::TClassDescriptor(
			StaticIdentity(), &Dcl::TComponent::StaticClass(), std::move(Properties), {}, Dcl::TClassConstruction::Concrete, std::move(Defaults));
	}();
	return Type;
}

const Dcl::TClassIdentity& TSample::GetClassIdentity() const
{
	return StaticIdentity();
}
```

Write `StaticClass()` exactly in this form: one static descriptor, initialized by one expression, with all lists as local variables inside it. Do not declare further static variables in the initializer, not even `constexpr` ones. The Microsoft compiler can leave a static array locked for good when its initialization throws, and the next call would then wait forever. The descriptor takes over the lists and copies all names and texts, so nothing else has to stay alive.

`TIdentityClass` names the class that `StaticIdentity()` belongs to. Declare both together. See [Type checks across classes](component-packages-usage.md#runtime-traits-and-inspection) for what this means for derived classes.

## Properties

`MakeProperty<Class, ValueType, &Class::Getter, &Class::Setter>` describes a property that can be read and written, `MakeReadOnlyProperty<Class, ValueType, &Class::Getter>` one that can only be read. Mismatched types are compile errors. The arguments after the name are optional:

| Argument | Meaning |
| --- | --- |
| `ReferenceType` | For references: the identity of the class the target must have. |
| `Role` | `PersistentValue` stores the property in form files. `RuntimeOnly`, the default, keeps it out. `Structural` is reserved for the name, owner and parent. |
| `Validator` | A function that throws when a value is not acceptable. It gets only the value and must not change anything. |
| `Description` | Text the designer shows for the property. |
| `Choices` | The named values of an enumeration. |
| `WritePreparer` | Lets the designer change several properties as one step, see [Prepared property edits](prepared-property-edits.md). |
| `ReferenceDeletion` | What the designer does when it deletes the target of a reference. |

The value type is `std::string`, `std::wstring`, `std::int64_t`, `bool`, `TComponentRef<TComponent>`, `TStringList` or one of the DCL value types such as `TControlGeometry`, `TFontValue`, `TColorValue` and `TImageCollection`. `TPropertyValue` in `dcl/metadata.hpp` lists them all.

Use `std::int64_t` for every integer property and for enumerations. The getter and setter may use any standard integer type. A value that does not fit throws `std::out_of_range` and the setter is not called. Floating point numbers, characters and C++ enumerations are not accepted by an integer property, so give an enumeration a getter and a setter with an integer type.

These functions refine a property. Each returns a changed copy:

| Function | Effect |
| --- | --- |
| `WithCategory` | Group in the categorized inspector view. The default is `Misc`. |
| `WithTextLines(TTextLines::Single)` | Refuses line breaks in a text. |
| `WithSetMembers` | Shows an integer as a set of named flags, or a string list as a choice of names. |
| `WithReferenceLink(TReferenceLink::Exclusive)` | Marks a target that serves only this component. Copying the component in the designer copies the target too. |
| `WithPresentation` | Connects an editor dialog, see [Editors for compound values](component-packages-usage.md#editors-for-compound-values). |
| `WithCompiledRead`, `WithCompiledWrite` | Tell the bindings generator which C++ call reads or writes the property when it is not `Get<Name>` and `Set<Name>`. |

A class inherits the properties and events of its base and cannot declare one with the same name again. To hide a base property that makes no sense for the class, pass its name in `WithheldInheritedProperties`. The C++ functions stay available, but form files and the inspector no longer know the property.

### Enumerations

A choice holds the value, a symbol for the form file and an optional caption for the inspector:

```cpp
const Dcl::TPropertyChoice Choices[]{ { std::int64_t{ 0 }, L"Low", L"Low priority" }, { std::int64_t{ 1 }, L"High", L"High priority" } };
```

Without a caption the inspector shows the symbol. Values, symbols and captions must be distinct within the property. Once a property has choices, every other value is refused. Keep the symbols stable, because stored forms contain them.

### References

A reference property holds a `TComponentRef<TComponent>` and names the required class with `ReferenceType`. Assigning an incompatible, deleted or foreign component through metadata throws. A setter called directly has to check this itself, with `CheckRelationship` and a check of the class.

When the user deletes a component in the designer, `TReferenceDeletion::Refuse` blocks the deletion as long as another component refers to it. This is the default. `TReferenceDeletion::Clear` empties the reference instead. It needs a writable stored reference. `TPageControl.ActivePage`, `TUpDown.Associate` and `TPageScroller.Control` use it.

## Defaults

A form file leaves out properties that have their default value. Every class that can be created must therefore have a default for each stored property, its own or an inherited one. A derived class can replace an inherited default by listing the property again under `Defaults`. The defaults must match the values that the constructor sets. References are always empty by default.

## Events

`MakeEvent<Class, &Class::GetOnChange>("OnChange", L"After the value changed.")` describes an event through its getter. The descriptor knows the exact handler signature, so the designer and the generator can check handlers. [Events](typed-events.md) shows how to declare one.

## Property groups

Some properties are only valid together, such as a minimum and a maximum. A `TPropertyGroupDescriptor` names such properties and supplies a function that checks the combined values and one that applies them in a single call. Loading and designer edits then use the group and skip the single setters. An optional patch function adjusts the other members when the user edits one of them. All members must be stored properties, and a property can belong to one group only.

## Containers and layout

`TVisualCapabilities` says whether the class is visible, accepts child controls, is always a top-level window or draws without its own window. `TLayoutCapabilities` says which alignment, order and minimum size properties it has. Both are inherited unless you pass new values. A derived class cannot turn a visible class into an invisible one. Custom controls get matching values from the helpers in [Custom controls](custom-controls-usage.md).

## Use metadata

`Components.Describe(Item)` returns the description of an object. It starts with the class of the object and goes up to the first base class that is in the set. If none is, it throws `std::invalid_argument`. `GetBuiltinFormComponents()` returns the set of DCL's own classes.

```cpp
#include <dcl/form_components.hpp>

void NameComponent(Dcl::TComponent& Item, const Dcl::TFormComponentSet& Components)
{
	const auto& Type = Components.Describe(Item);
	Type.FindProperty("Name")->Set(Item, std::string("DocumentRoot"));
}
```

Names are case-sensitive. `FindProperty` and `FindEvent` include inherited entries and return null for an unknown name. `Get` and `Set` go through the normal getter and setter, so an exception from the setter reaches the caller.

`PreparePersistentValues` checks a set of values without creating a component and fills in the defaults. `Apply` then sets them on an object:

```cpp
#include <dcl/windows.hpp>

const std::array<Dcl::TPropertyAssignment, 2> Input{ { { "Caption", std::wstring(L"Ready") },
	{ "Geometry", Dcl::TControlGeometry{ Dcl::TChildGeometry{ { 0, 0 }, 240, 100 } } } } };
auto Values = Dcl::TPanel::StaticClass().PreparePersistentValues(Input);
Values.Apply(Panel);
```

Unknown, repeated, read-only or invalid values throw before any setter runs. Properties you did not list are set to their defaults, also on an existing object. If a setter throws during `Apply`, the values set before it stay. `PreparePersistentPatch(Current, Patch)` changes only the listed values of a complete set.

## Create classes by name

`TClassRegistry` maps class names to descriptions and functions that create objects. Register a base class before the classes derived from it. `Create(Name, Construction)` throws `std::invalid_argument` for an unknown class and `std::logic_error` for a class without a factory, which abstract classes never have. `CanCreate(Name)` tells in advance.

You rarely fill a registry yourself. `MakeFormComponentRegistration<T>(CppType, Header)` describes a class for a `TFormComponentSet`, which contains a registry, and `CreateFullFormComponentSet(Additional)` adds your classes to the built-in ones. Creating a component with `MakeComponent` or `Create` needs no registration.
