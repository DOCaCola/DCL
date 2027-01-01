# Images and image lists

`TImageList` (`dcl/windows_images.hpp`) holds the images for buttons, menus, toolbars, trees, lists and page tabs. Each image can contain several sizes, and DCL picks the best one for the DPI of the window. `TImage` shows a single picture and uses the same picture values.

```cpp
auto& Icons = Form.Create<Dcl::TImageList>();
Icons.AddIconResource(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_OPEN));
Icons.AddPng(PngBytes);
ToolBar.Images = Dcl::TComponentRef<Dcl::TImageList>(Icons);
```

## Images with several sizes

A `TImageEntry` is one picture in one size. A `TImageAsset` groups the sizes of one image. All sizes need the same aspect ratio, and each size may appear once. A `TImageCollection` is a list of assets. All three are values that never change, and copies share their data.

```cpp
Icons.AddAsset(Dcl::TImageAsset(std::array{ Open16, Open24, Open32 }));
```

DCL uses the exact size if there is one, otherwise the smallest size that is large enough, otherwise the largest. The picture is then scaled smoothly.

## Sizes of the list

`SourceSize` is in pixels, `DisplaySize` in logical units at 96 DPI. Both default to 16 x 16 and need the same aspect ratio. Every image in the list must contain the source size. The images appear at the display size multiplied by the DPI scale. To show large pictures as thumbnails, keep the large source and set a smaller display size.

`ColorDepth` defaults to `Color32`, which keeps soft transparency. `Color16` and `Color24` have only fully transparent and fully opaque pixels, with the border at half transparency. Changing the depth does not change the stored images.

## Adding images

| Method | Source |
| --- | --- |
| `AddPng`, `ReplacePng` | The bytes of a PNG file with 8 bits per channel, RGB or RGBA. Grayscale, palette and animated files are refused. |
| `AddIcon`, `AddIconResource` | A Windows icon. |
| `AddBitmap`, `AddBitmapResource` | A bitmap, with an optional mask. State the transparency as `Opaque`, `Straight` or `Premultiplied`. The last two need a 32-bit bitmap. |
| `AddImage`, `ReplaceImage` | A `TImageEntry` in the source size of the list. |
| `AddAsset`, `ReplaceAsset` | An image with all its sizes. |

`Replace` always replaces the image with all its sizes. DCL copies icons and bitmaps, so you keep your handles and can delete them after the call. A bitmap must not be selected into a device context during the call.

`Remove` and `Move` change the list and leave the indexes stored in buttons, nodes and items as they are. Use [`PrepareImageListEdit`](image-remap.md) to change both. Removing an image is refused while a control uses an index that would no longer exist.

Icons that invert the background show those pixels transparent.

## Where images appear

Set `Images` on the control and `ImageIndex` on the item. An index of -1 shows no image.

- Actions take their image from the `Images` of the action list, and buttons, menus and toolbars linked to the action show it.
- `TMainMenu.Images` and `TContextMenu.Images` serve menu items without an action, including submenu headings. A checked item shows a frame around its image, or the check mark if it has no image. Disabled items are gray.
- `TPageControl.Images` serves the tabs through `TTabSheet.ImageIndex`.

Changing the image list updates all controls that use it.

## Using the Windows image list

`AcquireNativeView(Dpi)` returns a `TNativeImageView` with the `HIMAGELIST` for a DPI. Keep the view for as long as you use the handle, and do not change the native list. The view stays valid when the image list changes or is destroyed. Use and release it on the UI thread that created it.

## Reading picture data

`TImageEntry::GetSource()` returns one of these views. The spans belong to the entry, so keep the entry while you use them.

| View | Data |
| --- | --- |
| `TPngImageView` | The original PNG file |
| `TColorIconView` | Color pixels in BGR or BGRA and a transparency mask |
| `TMonochromeIconView` | The AND and the XOR mask |
| `TBitmapImageView` | Color pixels in BGR or BGRA and an optional mask |

Pixel rows run from top to bottom without padding. Mask rows have one bit per pixel, start with the highest bit and are filled up to whole bytes.

## Image list editor

The inspector opens the image list editor for `TImageList` and for pictures. It adds, replaces and removes images and sizes, imports PNG, ICO and BMP files, and previews the images at 100, 125, 150 and 200 percent. An ICO file becomes one image with all its sizes. If the file contains a size more than once, a second window asks which one to use. OK stores all changes as one undo step.

Applications can show the same editor through `TImageListDialogOptions` in `dcl/windows_dialogs.hpp`. `ProfileEditable` defaults to false there, which locks the sizes and the color depth.

## Errors

Unusable image data throws `TImageError`, and `GetCode()` tells the reason, for example `UnsupportedPngProfile`, `SizeMismatch` or `DecodeFailed`. The image list and the controls keep their previous state. Picture sizes are limited by Windows and the available memory.

## In form files

A picture is stored as an object with a `variants` array, and an image list is an array of these objects. PNG images are stored as the original file in Base64.

| Variant | Fields |
| --- | --- |
| PNG | `png` |
| Color icon | `kind`: `colorIcon`, `width`, `height`, `format` (`bgr24` or `bgra32`), `pixels`, `and` |
| Monochrome icon | `kind`: `monoIcon`, `width`, `height`, `and`, `xor` |
| Bitmap | `kind`: `bitmap`, `width`, `height`, `alpha` (`opaque`, `straight` or `premultiplied`), `pixels`, optional `mask` |

Unknown or missing fields and data with the wrong length are refused when the form loads.
