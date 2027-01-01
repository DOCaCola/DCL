# Application clipboard

`App.Clipboard` reads and writes the Windows clipboard. Use it on the application's UI thread.

```cpp
App.Clipboard.SetText(Details);

if (App.Clipboard.ContainsText())
	Search.Text = App.Clipboard.GetText();
```

`GetText()` returns an empty string when the clipboard holds no text. `ContainsText()` tells the difference between no text and an empty text. `Clear()` empties the clipboard. The text must not contain a null character, otherwise `SetText` throws `std::invalid_argument`.

## Your own formats

Register the same name in the program that copies and the program that pastes. You define what the bytes mean.

```cpp
const UINT Format = App.Clipboard.RegisterFormat(L"Example.ReportSelection");
App.Clipboard.SetData(Format, SelectionBytes);
```

`GetData(Format)` returns the bytes, or `std::nullopt` if the clipboard does not hold the format. `ContainsFormat(Format)` checks without reading. `SetData` needs at least one byte. `GetData` and `SetData` accept only registered formats and throw `std::invalid_argument` for standard Windows formats.

Each `SetText` and `SetData` replaces the whole clipboard.

## Errors

Another program can hold the clipboard for a moment. DCL tries again for a short time and then throws `std::system_error` with the Windows error code.
