# Application events and services

Some things concern the whole program: messages before they reach a control, idle time, shortcuts, the active state, errors and help requests. `TApplicationEvents` reports them. `TApplicationProperties` adds the settings that a main form can store. This guide also covers timers, `ProcessMessages`, notification popups, help pages and child processes.

All of these are nonvisual components. In the designer, place them on the form and they appear in the component tray.

## Application events

Create a `TApplicationEvents` on any form, from `dcl/windows_application_events.hpp`, and connect the events you need. The sender is this component.

```cpp
auto& Events = Form.Create<Dcl::TApplicationEvents>();
Events.GetOnIdle().BindRuntime(Form,
	[&](Dcl::TComponent&, bool& Done)
	{
		Done = !CheckNextParagraph();
	});
```

| Event | When |
| --- | --- |
| `OnMessage(const MSG&, bool& Handled)` | A queued message for a window of the program was taken from the queue. Messages that Windows sends directly to a window do not appear here. |
| `OnShortCut(const TShortcut&, bool& Handled)` | A key combination was pressed that the focused control did not use itself. Runs before menu and action shortcuts. |
| `OnActionUpdate(TAction&, bool& Handled)` | An action is about to update. |
| `OnActionExecute(TAction&, bool& Handled)` | An enabled action is about to execute, also when it has no handler of its own. |
| `OnIdle(bool& Done)` | The message queue has become empty. Set `Done` to false to be called again after waiting messages. |
| `OnActivate`, `OnDeactivate` | The program became active or inactive. |
| `OnMinimize`, `OnRestore` | The main form was minimized or left that state. Other windows do not raise them. Starting minimized raises `OnMinimize` once. |
| `OnModalBegin`, `OnModalEnd` | A modal form was opened or closed. |
| `OnTitleChange` | `Application.Title` changed. |
| `OnSettingChange(UINT Flag, const std::wstring& Section)` | Windows reported a changed setting. The section is empty if Windows names none. |
| `OnHint`, `OnShowHint` | See [Cursors and hints](control-input-events.md#cursors-and-hints). |
| `OnHelp(const std::wstring& Keyword, bool& Handled)` | Help was requested, see [Help pages](#help-pages). |
| `OnException(const std::exception_ptr&)` | A handler threw an exception. Replaces the error message, see below. |

Several components can listen at the same time. The one created last is called first, and `Activate()` moves a component to the front. Setting `Handled` ends the round and stops the normal processing. `CancelDispatch()` only ends the round, and normal processing continues.

### Errors

When a handler throws, DCL normally shows a message with Continue and Close program. A connected `OnException` handler replaces it. Return from the handler to continue, or call `Application.Terminate()` to end the program. Another error during the handler does not call it again, and if the handler itself throws, the program ends with the original error. [Unhandled exceptions](native-controls-usage.md#unhandled-exceptions) describes the message and `StopOnException`.

With `StopOnException` on, `OnException` still receives the first error before `Run` returns 1.

## Settings stored in the main form

`TApplicationProperties` has all events of `TApplicationEvents` and stores settings that take effect when its form starts the program. It must be owned directly by a form.

| Property | Default | Meaning |
| --- | --- | --- |
| `Title` | empty | Initial `Application.Title`. When empty, the title stays as it is, which is the program's file name without extension at first. It is independent of the form's `Caption`. |
| `ShowMainForm` | true | False starts the program with the main form hidden, for example behind a tray icon. The form's `Visible` property keeps its value, and `Show()` shows it later. |
| `StopOnException` | false | End the program at the first unhandled error. |
| `HintShortCuts` | true | Show an action's shortcut in hints. |
| `HintPause`, `HintShortPause`, `HintHidePause` | 500, 0, 2500 | Hint delays in milliseconds. |
| `HelpDatabase` | none | Help pages of the form. |

Only the form passed to `TApplication::Run` decides `ShowMainForm`. Changing it while the program runs affects the next start of the message loop. If the form's window already exists before `Run`, it stays shown or hidden as it is. At run time, change the other settings on `TApplication`.

## Timers

`TTimer` from `dcl/windows_timer.hpp` raises `OnTimer` on the UI thread every `Interval` milliseconds, 1000 by default. It runs while `Enabled` is true, which is the default, and a handler is connected. An interval of zero stops it. Ticks are not queued up while the UI thread is busy.

`TIdleTimer` from `dcl/windows_idle_timer.hpp` can depend on what the user does. With `AutoEnabled` off, the default, it works like `TTimer`. With `AutoEnabled` on, it starts at `AutoStartEvent` and stops at `AutoEndEvent`: `OnIdle` when the program becomes idle, `OnIdleEnd` when it gets work again, `OnUserInput` when the user types or uses the mouse. By default it starts on idle and stops on user input. `OnStartTimer` and `OnStopTimer` report both.

For long work in small steps, set `AutoEnabled` and `FireOnIdle` to true. `OnTimer` then runs once each time the program is idle, after the `OnIdle` handlers, and lets waiting messages through between the calls. Set `Interval` to zero if you want only these calls. Set `FireOnIdle` to false when the work is done. User input also resets it, so set it again to continue. `FireOnIdle` is not stored in the form.

## Process waiting messages

`Application.ProcessMessages()` handles all messages that are waiting and returns when the queue is empty. It treats keys, shortcuts and modal dialogs as the main loop does. It does not wait for new messages and does not run idle work.

Use it sparingly, for example to repaint during a long operation. Every handler can run during the call, including the one that is still active, and a form may be closed. Check your components with a `TComponentRef` afterwards. For work in the background, a worker thread with [`Queue`](component-core-usage.md#threads) is usually the better choice.

The call ends early when the main form or the current modal dialog closes, or when the program is asked to quit.

## Notification popups

`TPopupNotifier` from `dcl/windows_popup_notifier.hpp` shows a small window with a title, text and an optional icon that does not take the focus.

```cpp
auto& Notifier = Form.Create<Dcl::TPopupNotifier>();
Notifier.Title = L"Export finished";
Notifier.Text = L"214 pictures were written.";
Notifier.Show();
```

`Show()` places the popup at the bottom right of the work area of the form's monitor. `ShowAtPos(Point)` takes a position in screen pixels. The popup appears only while its form is visible: it waits for a hidden form and disappears while the form is hidden. Changing a property updates the open popup. `Visible` reads or sets the same request and can be stored in the form.

`Hide()` closes the popup quietly. When the user closes it, `OnClose` runs. The handler may show it again.

`Icon` takes one image, which may have several sizes. `Color` is the system's information background by default. `TextFont` and `TitleFont` use the system message font, the title in bold. An explicit title font uses the weight you give it.

## Help pages

Help requests open an HTML page in the browser. Put a `THTMLHelpDatabase` and a `THTMLBrowserHelpViewer` from `dcl/windows_html_help.hpp` on the form, set the database's `Viewer` and set the `HelpDatabase` of the form's `TApplicationProperties`.

`BaseURL` is an `https` address or an absolute folder on a drive. `Application.RequestHelp(Keyword)` removes `KeywordPrefix` from the keyword and opens the page with that name. With the address `https://docs.example.test/manual/` and the prefix `app:`, the keyword `app:Printing` opens `https://docs.example.test/manual/Printing.html`. The part after the prefix may contain ASCII letters, digits, hyphens and underscores. An empty keyword opens `index.html`. F1 requests help with an empty keyword.

`OnHelp` runs first and can handle the request itself. `RequestHelp` returns true when a handler or the browser took the request, and false when the settings are missing or the keyword does not fit. The settings come from the active form, or from the open dialog or main form if none is active. If Windows cannot open the page, it throws `std::system_error`.

## Child processes

`TAsyncProcess` from `dcl/windows_async_process.hpp` starts a program, waits for it without blocking the window and can read its output.

```cpp
auto& Process = Form.Create<Dcl::TAsyncProcess>();
Process.Executable = L"C:\\Tools\\convert.exe";
Process.Arguments = Dcl::TStringList(std::array<std::wstring_view, 2>{ L"--input", L"photo one.png" });
Process.OutputCapture = Dcl::TProcessOutputCapture::Merged;
Process.GetOnReadData().BindRuntime(Form,
	[&](Dcl::TComponent&)
	{
		std::array<std::byte, 4096> Bytes;
		while (const auto Count = Process.ReadAvailable(Dcl::TProcessOutputStream::StandardOutput, Bytes))
			AppendOutput(std::span(Bytes).first(Count));
	});
Process.GetOnTerminate().BindRuntime(Form,
	[&](Dcl::TComponent&)
	{
		ShowResult(Process.ExitCode.value());
	});
Process.Execute();
```

`Executable` is a full path. Each entry of `Arguments` is one argument, and DCL adds the quotes. `WorkingDirectory` defaults to the current directory. Loading a form never starts the process.

`Execute()` throws `std::system_error` when Windows cannot start the program, and `std::logic_error` while a process is still running. Console programs run without a console window. Changes to the settings while the process runs apply to the next start.

`OnTerminate` runs when the process has ended, all captured output has arrived and the last `OnReadData` handler has returned. `Running` is false and `ExitCode` is set by then. The handler may start the next run. If the process leaves its own child processes behind that still hold the output open, `OnTerminate` waits for them.

`Cancel()` ends the process with exit code 1223. `OnTerminate` still follows. Child processes of the process keep running. Deleting the component or closing the program does not end the process, so call `Cancel()` first if it should not continue.

### Read the output

| `OutputCapture` | Result |
| --- | --- |
| `None` (default) | No output is captured. |
| `StandardOutput`, `StandardError` | Only this stream is captured. The other one is discarded. |
| `Separate` | Both streams, each read on its own. |
| `Merged` | Both streams together, read as `StandardOutput`. |

`OnReadData` runs when bytes have arrived. `GetNumBytesAvailable(Stream)` returns their number and `ReadAvailable(Stream, Buffer)` copies up to the size of the buffer and returns the count, without waiting. The bytes keep the encoding and line endings of the program.

Each stream buffers up to 64 KiB. When the buffer is full, the process waits at its next write, so read both streams regularly. If you read only a part, the event comes again. Unread bytes stay available after the process has ended, until the next start.

### Send input

Set `PipeInput` to true before `Execute()` to write to the standard input of the process. `WriteInput(Bytes)` queues a copy and returns immediately. `CloseInput()` closes the input after everything was written, which tells the program that no more data follows. `WriteInput` throws `std::logic_error` when no process is running or the input is closed. With captured output and no `PipeInput`, the program finds its input empty.
