# Example: create, save and reload a form

`examples/form-roundtrip.cpp` shows a complete cycle: a form created in C++ becomes a form file, is changed, saved again and loaded with its handlers. Read it when you write a program that lets users build or change forms.

Build `dcl_form_roundtrip_example` and pass a folder that does not exist yet. Its parent folder must exist. From `repo/`:

```sh
cmake --build --preset msvc-debug --target dcl_form_roundtrip_example
../build/msvc-x64/Debug/dcl_form_roundtrip_example.exe ../scratch/roundtrip-demo
```

The program does the following:

1. It creates a form with a button and a label, [captures](form-capture-usage.md) it and saves `runtime.dclForm`.
2. It changes the title, the button and the label, adds a nonvisual component and captures again. The second capture starts from the first one, so the components keep their IDs.
3. It [saves](form-file-usage.md) over the same file and reads it back.
4. It [loads](form-loading-usage.md) the document with an adapter that registers `OnApply` and sets the fields for the button and the label.
5. It shows the form. Each click on **Apply saved edit** counts up in the label. The counter is a member of the form class and is not saved.

The second file, `design.dclForm`, shows how an editor works. The program changes the document itself, here a caption and the name of a handler that does not exist in the program, and loads it in Design mode for a preview. It then saves the document. A change made only to the preview is not in the file.

Both files stay in the folder when the program ends, so you can open them in the designer or compare them.
