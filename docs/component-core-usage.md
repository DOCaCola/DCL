# Components, ownership and references

Every DCL object that can be placed on a form is a `TComponent`: forms, controls, actions, timers and your own classes. A component has a name, an owner that deletes it, and a list of components it owns. This guide covers how to create and delete components, how to refer to them safely, how to reach them from another thread and how to write a component class.

Include `dcl/component.hpp`. The core types need the CMake target `Dcl::Core`, which `Dcl::Windows` brings along. Events are described in [Events](typed-events.md), properties and class registration in [Class metadata](metadata-initialization.md).

## Create and delete components

```cpp
#include <dcl/component.hpp>

void Example()
{
	Dcl::TUiContext Context;
	auto Root = Dcl::MakeComponent<Dcl::TComponent>(Dcl::TConstructionContext(Context));
	Root->Name = "Root";

	auto& Child = Root->Create<Dcl::TComponent>();
	Child.Name = "Child";
	Dcl::TComponentRef<Dcl::TComponent> Reference(Child);

	auto Detached = Root->Extract(Child);
	Root->Adopt(std::move(Detached));
	Root->Erase(Child);
	// Reference.Get() is null. Root is alive.
}
```

A `TUiContext` ties components to one UI thread. Create it first and destroy it last: it must outlive its components, their events and any handler tables. A program normally has one.

`MakeComponent<T>` creates a component without an owner and returns a `TComponentPtr<T>`. This smart pointer owns the component and deletes it when it goes out of scope. Use it for main forms and other roots. `Owner.Create<T>()` creates a component that the owner deletes and returns a reference. Both pass extra arguments to the constructor of `T`.

Components cannot be copied, moved, placed on the stack or deleted with `delete`.

| Call | Effect |
| --- | --- |
| `Owner.Create<T>()` | Creates a component as the last child of the owner. |
| `Owner.Adopt(std::move(Pointer))` | Gives a component without an owner to this owner. If the owner refuses it with an exception, the pointer still owns the component. |
| `Owner.Extract(Child)` | Takes a direct child out and returns the owning pointer. The child keeps its name, its own children and all references to it. |
| `Owner.Erase(Child)` | Deletes a direct child with everything it owns. |

An adoption is refused when the component already has an owner, belongs to another context, was created in another mode (runtime or design), would own itself through the new owner, or has a name that a sibling uses. Some classes accept only certain owners, for example an action needs an action list.

A component deletes its children in reverse order of adoption.

Ownership is not the same as the visual parent. The owner decides how long a control lives, `Parent` decides where it appears. A button is usually owned by the form even when it sits in a panel. See [Layout](windows-layout-usage.md).

## Names and lookup

`Name` is empty or an identifier made of ASCII letters, digits and underscores that starts with a letter or an underscore. Anything else throws `std::invalid_argument`. Two children of one owner cannot have the same name, and upper and lower case count as equal. Several children may have an empty name.

`FindComponent(Name)` searches the direct children and returns null when there is no match. An empty name never matches. `GetComponentCount()` and `GetComponent(Index)` list the children in the order they were adopted.

## References

`TComponentRef<T>` refers to a component without keeping it alive. `Get()` returns the component, or null once its deletion has started. Test a reference with `if (Reference)`. A reference may outlive the component and the context.

Keep a `TComponentRef` instead of a pointer or a C++ reference whenever other code can run before you use the component again: across a handler, a modal dialog, a queued callback or `ProcessMessages`.

`GetIdentity()` returns a number that is unique within the context and is never reused. A reference still returns it after the component is gone.

Functions such as `GetName()` return a view into the component. Copy the text if you keep it.

## Delete components in a handler

A handler may delete any component, including the sender and the form it belongs to. All references to the deleted component and its children become null at once. The objects themselves are destroyed when the outermost event or window message has finished, so code that is still running does not lose its object. Do not use a component after you have deleted it, even though its memory still exists.

While a dialog runs in `ShowModal`, components created since the dialog opened are destroyed after each completed message. Components that existed before wait until the code that opened the dialog has returned to the message loop.

Code that calls events and touches components afterwards opens a `TDispatchScope`. Destruction waits until the outermost scope ends:

```cpp
void Emit()
{
	Dcl::TDispatchScope Dispatch(GetContext());
	Changed_.Invoke();
	// The object still exists here. Check a TComponentRef before using other components.
}
```

## Threads

Components belong to the thread that created their context. Using one from another thread throws `std::logic_error`. Deleting a component or a context from another thread terminates the program, as does destroying a context that still has components.

Use the dispatcher to return a result from a worker thread. Get it, and a reference to the component you want to update, on the UI thread and copy both into the worker:

```cpp
auto Dispatcher = Context.GetDispatcher();
auto Owner = Dcl::TComponentRef<Dcl::TForm>(Form);

// In the worker, which captured Dispatcher and Owner by value:
const bool Accepted = Dispatcher.Queue(Owner,
	[Owner, Caption = std::move(Result)]
	{
		Owner.Get()->SetCaption(Caption);
	});
```

`Queue` returns immediately. The message loop runs the callbacks on the UI thread in the order they were queued. A callback that opens a modal dialog does not block the ones behind it, because the dialog's loop runs them.

With an owner, the callback is skipped if the owner no longer exists. `Queue(Callback)` without an owner always runs it. When the context is destroyed, waiting callbacks are dropped and further calls return `false`. An empty callback throws `std::invalid_argument`. Exceptions from a callback are treated like exceptions from any handler, see [Unhandled exceptions](native-controls-usage.md#unhandled-exceptions).

## Write a component class

```cpp
class TDownload final : public Dcl::TComponent
{
public:
	explicit TDownload(Dcl::TConstructionKey Key)
		: TComponent(Key)
	{
	}

	void SetAddress(std::wstring_view Value)
	{
		CheckMutable();
		Address_ = Value;
	}

protected:
	~TDownload() noexcept override = default;

private:
	std::wstring Address_;
};
```

- Only `MakeComponent` and `Create` can make a `TConstructionKey`, so every component is created through them. Pass the key to the base class and do not keep it.
- The constructor may create children. If it throws, they are deleted again.
- Do not hand out `this` during construction. References to the component return null until the constructor has finished.
- Setters call `CheckMutable()` first. It throws when the call comes from the wrong thread or when the component is being deleted.
- Setters that store a reference to another component call `CheckRelationship(Target)`. It checks that both belong to the same context and to the same unfinished load, if one is running.
- Override `PrepareDisposal()` to release windows, timers and other resources. It runs once, while the object is complete but references to it are already null. It must not throw and must not call application code.

To load the class from a form file or edit it in the designer, describe its properties and events as shown in [Class metadata](metadata-initialization.md). To draw or receive input, derive from `TCustomControl` instead, see [Custom controls](custom-controls-usage.md).

### Watch owned children

An owner that keeps extra data about its children, as an action list or a toolbar does, overrides these protected functions:

| Function | When it runs |
| --- | --- |
| `PrepareOwnedComponentAdoption(Child)` | Before a child is added. Throw to refuse it. |
| `OwnedComponentAdded(Child)` | After a child was added. |
| `PrepareOwnedComponentRemoval(Child)` | Before a child is removed. Throw to refuse. |
| `OwnedComponentRemoved(Child)` | After a child was removed. It still exists. |
| `PrepareOwnershipChange(Change)` | Last step before the change. The returned object's `Publish()` runs right after the change and its `Complete()` after that. An exception from `Complete()` does not undo the change. |

Allocate memory and call other code in the `Prepare` functions. `OwnedComponentAdded`, `OwnedComponentRemoved` and `Publish` must not throw.

`EraseOwnedComponents(Children)` deletes several direct children in one step, with `PrepareOwnedComponentsRemoval` and `OwnedComponentsRemoved` called once for the whole group. By default these call the single-child functions for each child. Override them if your prepared data covers the whole group.

`AdoptOwnedComponentAt(Pointer, Position)` inserts a child at a position. `MoveOwnedComponent(Child, Position)` moves a child within its owner or from another owner without deleting it. The old owner must support moves by overriding `PrepareOwnershipChange`. The default version refuses them.

## Runtime, design and loading

A component is created either for use in a program or for display in the designer. `TConstructionContext` selects the mode, runtime by default, and children inherit it from their owner:

```cpp
const Dcl::TConstructionContext Runtime(Context);
const Dcl::TConstructionContext Design(Context, Dcl::TConstructionMode::Design());
auto Preview = Dcl::MakeComponent<Dcl::TForm>(Design);
```

`GetMode()` returns `TCreationMode::Runtime` or `TCreationMode::Design`. The mode never changes. In design mode controls show themselves, but events do not run and timers, processes and similar services stay off.

While a form file is loading, its components exist but are not active. Events raised during that time are dropped and not repeated later. Check the state with these functions:

| Function | True when |
| --- | --- |
| `IsLoading()` | The component belongs to a load that has not finished, or that failed. |
| `IsConstructionComplete()` | The constructor has finished and deletion has not started. |
| `IsApplicationReady()` | The component is complete including its owners, was created for runtime, and its load has finished. Events run only then. |

`Dcl::LoadForm` and generated forms handle loading for you. If you build a group of components that must become active together, use a `TLoadCoordinator`:

```cpp
Dcl::TLoadCoordinator Loading(Context);
auto Pending = Dcl::MakeComponent<Dcl::TComponent>(Loading.GetConstructionContext());
auto& Child = Pending->Create<Dcl::TComponent>();
// Set properties and check the result, then activate everything:
Loading.Commit();
```

`Commit()` works once. Without it, the coordinator's destructor abandons the load, as `Abort()` does. An abandoned group stays inactive and only remains to be deleted. Until the commit, its components can refer only to components of the same load. No windows can be created for them either.
