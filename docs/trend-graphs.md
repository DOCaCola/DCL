# Trend graphs

`TTrendGraph` (`dcl/windows_trend_graph.hpp`) draws the recent history of one or more values, for example load or throughput. The samples live in a `TTrendHistory` (`dcl/trend_history.hpp`), which several graphs can share. `TTrendRenderer` draws the same graph into a control of your own.

```cpp
auto samples = std::make_shared<Dcl::TTrendHistory>(2, 120); // two series, 120 samples
Graph.SetHistory(samples);
Graph.Series = { { Dcl::TRgbColor{ 25, 115, 170 } }, { Dcl::TRgbColor{ 170, 80, 25 } } };
Graph.Scale = { Dcl::TTrendScaleMode::Automatic, 0, 10 };
Graph.VisibleSamples = 60;

// On each update, on the UI thread
samples->Push(std::array{ readRate, writeRate });
Graph.HistoryChanged();
```

## Samples

Each `Push` takes one `float` per series. When the history is full, the oldest sample drops out. `Sample(series, 0)` is the oldest sample that is left. A value that is not finite leaves a gap in the line. The history has no locking, so push and draw on the same thread or synchronize it yourself.

`HistoryChanged()` tells the graph to redraw. `VisibleSamples` (default 60) is the number of samples across the width. The newest one is at the right edge, and the left side stays empty until there are enough samples.

## Appearance

Style number *i* in `Series` draws series number *i*. A series without a style is not drawn and does not affect the scale. Each style has a `LineColor`, a `LineStyle`, a `LineWidth` in logical pixels (default 1), and `Filled` with a `FillColor` and a `FillOpacity` from 0 to 100 percent (default 100).

`GridRows` (default 4) divides the height. `GridSpacingSamples` (default 10) is the distance between vertical grid lines in samples. Zero hides the lines. With `ScrollGrid` (default true) the vertical lines move with the samples. `ShowFrame` (default true) draws a border.

`Rendering` is `Antialiased` by default. `Aliased` draws hard edges. In high contrast the graph uses the system colors, keeps the line styles and draws no fills.

## Scale

A `Fixed` scale uses `Minimum` and `Maximum` as they are. An `Automatic` scale keeps `Minimum` and raises the upper end to the next 1, 2 or 5 times a power of ten above the largest visible value. `Maximum` is then the smallest upper end and must be positive. `EffectiveMaximum` is the current upper end, and `OnScaleChange` runs with the new value when it changes. `TrendScaleMaximum(history, style)` calculates the same value without a control.

## Reference line

`ReferenceLine` marks a level, for example a limit.

```cpp
Graph.ReferenceLine = Dcl::TTrendReferenceLine{ .Percent = 80, .Label = L"Limit" };
```

`Percent` (default 50) is a position on the visible scale, so the line stays in place when an automatic scale changes. Only values between 0 and 100 are drawn, without the ends. The label sits above the line at the right edge, or below it when there is no room. `LineColor` and `LabelColor` set the colors. Assign `std::nullopt` to remove the line.

## What the form stores

The form stores the appearance, the scale and the reference line. Samples are data of the running program. Set `AccessibleName` and a short summary in `AccessibleValue` to describe the graph to assistive programs, and update the summary when it matters.

## Drawing graphs in your own control

Keep one `TTrendRenderer` per control and call `Paint(dc, bounds, history, style, dpi)` for each graph. The bounds are device pixels. `Reset()` frees the drawing resources.

To draw several graphs in one paint, open a batch. It is faster because the graphs share one bitmap and only the new part of a scrolled graph is drawn again.

```cpp
auto batch = renderer.Begin(dc, clientBounds, style.Rendering, dpi);
batch.Paint(cpuBounds, cpuHistory, style);
batch.Paint(memoryBounds, memoryHistory, style);
batch.End();
```

All graphs of a batch must lie inside the bounds and use the rendering mode passed to `Begin`. The device context must stay valid until `End()` or the end of the scope. A renderer can have one open batch, and a second `Begin` throws `std::logic_error`. Draw the graphs in the same order each time to get the full benefit. For stand-alone graphs, set the label font in `TTrendStyle::Font`.

### Retained client images

When graphs fill the whole client area of your control, let a `TTrendImage` member hold the finished picture. The control uses `TCustomPaintStyle::Opaque` and `TCustomPaintBuffering::Direct`, see [custom controls](custom-controls-usage.md).

```cpp
const bool resized = image.Resize({ client.right, client.bottom });
if (resized || layoutChanged)
	image.Clear(gapColor);
auto batch = image.Begin(style.Rendering, dpi);
for (const auto& cell : cells)
	batch.Paint(cell.Bounds, *cell.History, style);
batch.End();
image.Present(dc, update);
```

`Resize` takes pixels and returns true when the size changed. The new image is black, so clear it. Also clear it when the cells move or the gap color changes. `Present` copies the part that needs painting. If nothing but the window has to be repainted, call only `Present`. `Clear` and `Present` throw `std::logic_error` while a batch is open.

Use the image only on the thread that paints the control. Call `image.Reset()` in `ReleaseHiddenPaintResources()` to free the memory while the control is hidden, and build the image again in the next paint.
