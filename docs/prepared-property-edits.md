# Prepared property edits

A prepared edit checks new property values first and sets them later in one step. The property grid and the designer use this, so an invalid input changes nothing. Use it in your own editors, and support it in your own classes if their properties should be editable in a [property grid](property-grid-usage.md).

To set values in ordinary code, call the setter.

## Edit an object

```cpp
const std::array Patch{ Dcl::TPropertyAssignment{ "Caption", std::wstring(L"Save all") } };
auto Result = Dcl::TButton::StaticClass().TryPrepareEdit(Button, Patch);
if (Result.Refusal)
	ShowError(Result.Refusal->Message);
else if (Result.Edit->HasChanges())
	Result.Edit->Apply();
```

`PrepareEdit` throws when a value is not allowed. `TryPrepareEdit` returns this as a `Refusal` with the property and the message instead. Other errors, such as an unknown property name, throw in both.

- The object must be a running component that has finished loading. In the designer, the document is edited instead.
- An edit covers one stored property, or several properties of one [property group](metadata-initialization.md#property-groups), such as a minimum and a maximum. Members you leave out keep their values.
- Unknown, repeated, read-only and unrelated properties are refused.

`Apply()` sets the values and then raises the events. It works once. If the object has changed in the meantime so that the check no longer holds, `Apply()` throws and sets nothing. `IsCurrent()` tells in advance.

An event handler can throw after the values were set. `WasPublished()` is true in this case, and the new values stay.

## Support prepared edits in your class

Pass a function as the `WritePreparer` of `MakeProperty`, or to the `TPropertyGroupDescriptor` for a group. Without it, a bound property grid shows the property read-only. The designer and form files do not need it. In this example, both parts are members of `TMeter`, so they can use its private field `Level_`.

```cpp
#include <dcl/metadata.hpp>

struct TPreparedLevel final : Dcl::TPreparedPropertyWrite
{
	Dcl::TComponentRef<TMeter> Target;
	std::int64_t Before, Value;

	TPreparedLevel(TMeter& Meter, std::int64_t Level)
		: Target(Meter)
		, Before(Meter.Level_)
		, Value(Level)
	{
	}

	bool IsCurrent() const override
	{
		return Target && Target.Get()->Level_ == Before;
	}

	void Publish() noexcept override
	{
		Target.Get()->Level_ = Value;
	}

	void Complete() override
	{
		if (Target && Before != Value)
			Target.Get()->LevelChanged();
	}
};

std::unique_ptr<Dcl::TPreparedPropertyWrite> PrepareLevel(
	Dcl::TComponent& Component, std::span<const Dcl::TPropertyValue> Current, std::span<const Dcl::TPropertyValue> Values)
{
	return std::make_unique<TPreparedLevel>(dynamic_cast<TMeter&>(Component), std::get<std::int64_t>(Values[0]));
}
```

The function receives the current and the new values. For a single property there is one of each, for a group one per member in the order of the group. Check the values here and throw `std::invalid_argument` or `std::out_of_range` if they do not fit. Create everything that can fail here as well, for example fonts or bitmaps.

| Function | Task |
| --- | --- |
| `IsCurrent()` | Whether the object still has the state that was checked |
| `Publish()` | Assigns the values. It must not fail, raise events or call window functions. |
| `Complete()` | Does what the setter does after the assignment: updates the window, calls `Invalidate()` and raises the event. Check the reference first, because a handler could have deleted the object. |

Let the setter use the same steps, so both ways behave alike. `examples/custom-meter/meter.cpp` shows this for two properties.
