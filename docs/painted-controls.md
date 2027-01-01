# Painted controls

`TPaintBox`, `TShape`, `TBevel` and `TImage` in `<dcl/windows_graphics.hpp>` draw on their parent and have no window of their own. Use them for drawings, lines, shapes and pictures. They need few resources, so a form can have many of them.

- They cannot take the focus, receive keys or contain other controls. If you need that, write a [custom control](custom-controls-usage.md).
- They have the mouse events, hints and a context menu like other controls. Mouse positions are pixels relative to the control.
- They lie below all controls with a window in the same parent. Among themselves, the order of the children decides.

```cpp
auto& Box = Form.Create<Dcl::TPaintBox>();
Box.Parent = &Form;
Box.SetGeometry(Dcl::TChildGeometry{ { 16, 16 }, 200, 100 });
Box.GetOnPaint().BindRuntime(Form,
	[](Dcl::TComponent&, Dcl::TPaintEventArgs& Args)
	{
		const Dcl::TPenValue Pen{ .Color = Dcl::TSystemColor::Highlight, .Width = 2 };
		const auto Bounds = Args.Canvas.GetBounds();
		Args.Canvas.Rectangle(Bounds, Pen, Dcl::TBrushValue{ .Color = Dcl::TSystemColor::Window });
		Args.Canvas.Line({ 0, Bounds.Height }, { Bounds.Width, 0 }, Pen);
	});
```

## Paint box

`TPaintBox` has no content of its own. Everything is drawn in `OnPaint`. Its standard size is 105 × 105. Without a `BackgroundColor` the parent shows through. In the designer it appears as an outline.

`Args.Canvas` has these functions. All coordinates are logical units and start at the top left corner of the control:

| Function | Draws |
| --- | --- |
| `Line(From, To, Pen)` | A line |
| `Rectangle(Bounds, Pen, Brush)` | A filled rectangle |
| `RoundRectangle(Bounds, Radius, Pen, Brush)` | A rectangle with rounded corners |
| `Ellipse(Bounds, Pen, Brush)` | A filled ellipse |
| `Text(Bounds, Text, Font, Color)` | Text |
| `Image(Bounds, Images, Index, Transparent)` | An image of an image list |

`GetBounds()` is the area of the control, `GetUpdateBounds()` the part that needs painting and `GetDpi()` the current resolution.

Call `Invalidate()` on the control when its content has changed. The canvas is valid only during the event, so do not keep a reference to it. Do not move, resize or delete the control in the handler. Further drawing calls then throw.

`TShape` and `TBevel` have `OnPaint` as well. It runs after they have drawn themselves.

## Pen and brush

`TPenValue` and `TBrushValue` describe lines and fills. They are plain values that you can copy and compare.

| Value | Default | Settings |
| --- | --- | --- |
| `TPenValue` | Black, width 1, solid | `Color`, `Width`, `Style` (`Solid`, `Dash`, `Dot`, `DashDot`, `DashDotDot`, `Clear`, `InsideFrame`), `Mode` |
| `TBrushValue` | White, solid | `Color`, `Style` (`Solid`, `Clear`, `Horizontal`, `Vertical`, `FDiagonal`, `BDiagonal`, `Cross`, `DiagCross`) |

The width is in logical units. A width of 0 always draws one pixel. `Mode` combines the line with the colors below it, for example `Not` or `ExclusiveOr`. The default `Copy` simply draws it. `Clear` draws nothing.

System colors such as `TSystemColor::Highlight` follow the light and dark mode. In the inspector, `Pen` and `Brush` can be expanded or edited in a dialog.

## Shape

`TShape` draws the figure in `Shape` with `Pen` and `Brush`. Its standard size is 65 × 65.

The figures are `Rectangle`, `Square`, `RoundRect`, `RoundSquare`, `Ellipse`, `Circle`, `Diamond`, `SquaredDiamond`, `Triangle`, `TriangleLeft`, `TriangleRight`, `TriangleDown`, `Star`, `StarDown` and `Polygon`. Squares, circles and the squared diamond use the smaller side and are centered. Rounded corners have a quarter of the smaller side as their size.

For `Polygon`, supply the points in `OnShapePoints`:

```cpp
Shape.Shape = Dcl::TShapeKind::Polygon;
Shape.GetOnShapePoints().BindRuntime(Form,
	[](Dcl::TComponent&, Dcl::TShapePoints& Args)
	{
		const auto [Left, Top, Width, Height] = Args.Bounds;
		Args.Points = { { Left, Top }, { Left + Width, Top + Height / 2 }, { Left, Top + Height } };
	});
```

The points are logical units, and a polygon needs at least three. `Winding` also fills the inner areas of figures that cross themselves. The event runs for `Polygon` only, each time the outline is needed. The designer shows a polygon as a rectangle.

`OnClick` runs for a click anywhere in the rectangle of the control, `OnShapeClick` only for a click on the figure. `PtInShape(Point)` tests a pixel position.

## Bevel

`TBevel` draws a line or a frame that separates areas of a form. `Shape` is `Box` (default), `Frame`, `TopLine`, `BottomLine`, `LeftLine`, `RightLine` or `Spacer`. `Style` is `Lowered` (default) or `Raised`. A `Spacer` is invisible in the running program and only takes up room. The standard size is 50 × 50.

## Image

`TImage` shows one picture. `Picture` is a `TImageCollection` with no image or one image, which can have several sizes, see [Images](image-sources.md). The standard size is 105 × 105.

| Property | Default | Effect |
| --- | --- | --- |
| `AutoSize` | false | The control takes the size of the picture. Has no effect on an aligned control. |
| `Stretch` | false | The picture fills the control. |
| `Proportional` | false | Keeps the ratio of width and height. Without `Stretch`, only pictures larger than the control are made smaller. |
| `Center` | false | Centers the picture in the control. |
| `Transparent` | false | Makes the background color of bitmaps transparent. The transparency of PNG images and icons always applies. |

The smallest size of the image is its size at 100 percent. DCL draws the size that fits the current display scale best.

The picture is decoded when it is first painted, so an error in the image data can appear only then. A decoded picture needs about 4 bytes per pixel. If a large picture is shown in one small size, only the small version stays in memory. The picture editor in the inspector opens with the button on the `Picture` row.

## Write your own

Derive from `TGraphicControl`, pass the accessibility role to its constructor and override `Paint(TPaintCanvas&)`:

```cpp
class TCrossMark : public Dcl::TGraphicControl
{
public:
	explicit TCrossMark(Dcl::TConstructionKey Key)
		: TGraphicControl(Key, Dcl::TAccessibleRole::Image)
	{
		SetGeometry(Dcl::TChildGeometry{ { 0, 0 }, 24, 24 });
	}

protected:
	void Paint(Dcl::TPaintCanvas& Canvas) override
	{
		const auto Bounds = Canvas.GetBounds();
		const Dcl::TPenValue Pen{ .Color = Dcl::TSystemColor::WindowText, .Width = 2 };
		Canvas.Line({ 0, 0 }, { Bounds.Width, Bounds.Height }, Pen);
		Canvas.Line({ Bounds.Width, 0 }, { 0, Bounds.Height }, Pen);
	}
};
```

`PointerStateChanged()` is called when the mouse enters or leaves the control or a button is pressed or released on it.

## Accessibility

A paint box or a shape is announced as a pane, a bevel as a separator and an image as an image. If a drawing or a picture carries information, give it an `AccessibleName`, see [Accessible names, descriptions and roles](accessibility-values.md). Set `AccessibleView` to `Raw` for pure decoration.
