# Events

An event calls one handler when something happens to a component. The handler gets the component that raised the event as its first argument, followed by the arguments of that event. This guide covers connecting handlers, declaring events in your own classes and handlers in form files. Events for the whole program, such as `OnIdle` and `OnException`, are in [Application events and services](application-events-usage.md).

Include `dcl/events.hpp`.

## Connect a handler

```cpp
Button.GetOnClick().BindRuntime(Form,
	[&](Dcl::TComponent& Sender)
	{
		Save();
	});
```

Each event has a getter named `GetOn...`. An event holds one handler, and connecting another replaces it.

| Call | Effect |
| --- | --- |
| `Bind<&TMainForm::SaveClicked>(Form)` | Calls a member function of a component. |
| `BindRuntime(Receiver, Callback)` | Calls a lambda, function object or function pointer. |
| `BindNamed(Table, "Save")` | Calls a function registered under a name, as form files do. |
| `Clear()` | Removes the handler. |

The receiver is the component the handler belongs to, usually the form. When it is deleted, the event stops calling the handler. Other objects that a lambda captures by reference are your responsibility: they must live as long as the receiver or the connection.

The parameter list must match the event exactly, for example `void(TComponent&, const TMouseEventArgs&)` for `OnMouseDown`. Other parameter types, `auto&` parameters and overloaded functions do not compile, and handlers return `void`. A callback must be copyable. An empty function pointer or `std::function` throws `std::invalid_argument`.

If connecting fails with an exception, the previous handler stays connected.

## In a handler

Handlers run on the UI thread. An event is ignored when the sender or the receiver is being deleted, is still loading, or was created for the designer. Ignored events are not repeated later.

A handler may replace or clear its own event, and may delete the sender, the receiver or the whole form. The running handler still finishes. See [Delete components in a handler](component-core-usage.md#delete-components-in-a-handler).

An argument passed as a non-const reference returns a value to the caller, such as `bool& Handled` or `bool& Allow`. References are valid only during the call, so copy what you want to keep.

An exception leaves the handler and reaches the code that raised the event. If that was the message loop, the program shows an error message, see [Unhandled exceptions](native-controls-usage.md#unhandled-exceptions).

Most `OnChange` and `OnSelectionChange` events report changes by the user and stay quiet when the program sets the value. The guide of each control says which events also follow program changes.

## Declare an event

`TEvent<Arguments...>` is a member of the component that raises it. `TEvent<>` has only the sender.

```cpp
class TThermometer final : public Dcl::TComponent
{
public:
	explicit TThermometer(Dcl::TConstructionKey Key)
		: TComponent(Key)
		, OnReading_(*this)
	{
	}

	Dcl::TEvent<int>& GetOnReading()
	{
		return OnReading_;
	}

	void Report(int Degrees)
	{
		Dcl::TDispatchScope Dispatch(GetContext());
		OnReading_.Invoke(Degrees);
	}

protected:
	~TThermometer() noexcept override = default;

private:
	Dcl::TEvent<int> OnReading_;
};
```

Pass simple values such as numbers and enumerations directly. Pass strings and larger types as `const T&`, and results the handler may change as `T&`. The compiler refuses rvalue references, `volatile` types and by-value types that need a copy constructor.

The `TDispatchScope` keeps the component in memory until `Report` has returned, even if a handler deletes it. After `Invoke`, check other components through a `TComponentRef` before you use them.

To make the event available in form files and the designer, add `MakeEvent<TThermometer, &TThermometer::GetOnReading>("OnReading", L"Description")` to the [class metadata](metadata-initialization.md).

## Handlers in form files

A form file stores an event as a name, for example `"OnClick": "Save"`. The [generated header](form-bindings-usage.md) connects it to the public function `Handle_Save` of your form class and checks its parameters at compile time. Several events may use the same name if their parameters are the same.

Without a generated header, register the functions yourself:

```cpp
class TMainForm : public Dcl::TForm
{
public:
	explicit TMainForm(Dcl::TConstructionKey Key)
		: TForm(Key)
	{
	}

	void SaveClicked(Dcl::TComponent& Sender);
};

void Connect(TMainForm& Form, Dcl::TButton& Button)
{
	Dcl::THandlerTable<TMainForm> Handlers(Form);
	Handlers.Register<&TMainForm::SaveClicked>("Save");
	Button.GetOnClick().BindNamed(Handlers, "Save");
}
```

The connection keeps working after the table is gone. A name can be registered once per parameter list. An unknown name or one with other parameters throws `std::invalid_argument`.

`GetBindingKind()` returns `Empty`, `Runtime` or `Named`. `GetSymbol()` returns the name of a named handler. Only named handlers can be saved in a form file. [Form capture](form-capture-usage.md) refuses a form that has handlers without a name.

### Your own argument types

For the generator to write a handler declaration, it needs the C++ name and header of each argument type. The DCL types, numbers and `std::wstring` are known. For your own type, add this next to its declaration:

```cpp
namespace App
{
	struct TCloseArgs
	{
		bool Save;
	};
}

namespace Dcl
{
	template<>
	struct TEventCppType<App::TCloseArgs>
	{
		static constexpr std::string_view Name = "App::TCloseArgs";
		static constexpr std::string_view Header = "app/close_args.hpp";
	};
}
```

It must be visible before the first use of `TEvent` with this type. Without it the event works in C++, but the generator reports an error when a form uses it.
