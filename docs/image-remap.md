# Changing an image list and its indexes together

Buttons, tree nodes, list items and actions refer to images by index. When you remove or reorder images in a [`TImageList`](image-sources.md), these indexes must change too. `PrepareImageListEdit` (`dcl/windows_image_edit.hpp`) changes one or more image lists and all indexes that refer to them in one step.

```cpp
Dcl::TImageListEditValue Value(Icons.GetSourceSize(), Icons.GetDisplaySize(), Icons.GetColorDepth(),
	Remaining, { std::nullopt, 0 }); // image 0 is gone, image 1 becomes 0
const Dcl::TImageListEditRequest Request{ Dcl::TComponentRef<Dcl::TImageList>(Icons), Value };
auto Edit = Dcl::PrepareImageListEdit(std::span(&Request, 1));
if (Edit.HasChanges())
	Edit.Apply();
```

## The request

`TImageListEditValue` holds the complete new content of the list, which is its source size, display size, color depth and images. `OriginalToFinal` has one entry for every old image. The entry is the new index, or empty if the image is removed. New indexes must be in range and may appear only once. New images need no entry. The map decides which image is kept, also when two images look the same.

Set `ProfileEditable` to false (default true) to refuse a change of the sizes or the color depth. The call then throws `TImageError` with the code `ProfileReadOnly`.

One call can change several image lists of the same UI thread. Name each list only once.

## What is updated

DCL updates the indexes of actions, toolbar buttons, tree nodes and list items. Menus and buttons that show an action's image follow the action. An index of a removed image becomes -1.

A list view that uses a small and a large image list shares one index per item. When you change one of the lists, change the other one in the same call with the same map. An action used with several image lists needs the same new index in all of them. Otherwise the call throws and changes nothing.

## Applying the edit

`PrepareImageListEdit` checks everything and changes nothing. `Apply` makes the change, once. If a list, a control or an index has changed in between, `IsCurrent()` is false and `Apply` throws. Prepare the edit again in that case.

If an exception leaves `Apply`, look at `WasPublished()`. True means that the lists and indexes have their new values and that something failed afterwards, for example in a change handler. Do not repeat the edit then.

## Indexes in your own classes

A component of yours that stores image indexes takes part through `TImageRemapParticipant`. `Owner` is the component. `Prepare` receives the requests and returns a `TPreparedPropertyWrite`, described in [prepared property edits](prepared-property-edits.md).

- Prepare the new values without changing the component.
- In `Publish`, store the new values. It must not throw, allocate, call Windows or raise events.
- In `Complete`, update the window and raise events. All lists and indexes have their new values by then.

Pass the participants as the second argument of `PrepareImageListEdit`.
