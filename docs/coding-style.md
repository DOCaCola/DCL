# C++ coding style

Formatting is defined by `.clang-format` in the repository root and applied with the clang-format that ships with
Visual Studio (`VC/Tools/Llvm/x64/bin/clang-format.exe`). Format every C++ file you change before handing it in;
`clang-format --style=file -i <files>` leaves already formatted code unchanged.

## Layout

- Braces go on their own line for namespaces, types, functions, blocks and lambdas. `else`, `catch` and the `while`
  of a `do` loop start a new line. Blocks, functions, loops and `if` statements are never written on one line.
- One statement per line.
- A short single-statement body of `if`, `else`, `for` or `while` may omit its braces; the statement goes on the next
  line, one indent deeper. Use braces when the body or the condition wraps over several lines, when the body holds
  another control statement, or when one branch of an `if`/`else` chain needs them. clang-format neither adds nor
  removes braces.
- Indent with tabs, tab width 4. Lines are at most 150 columns; wrapped lines continue one indent deeper.
- Namespace contents, `case` labels and case contents are indented. Access specifiers sit at the column of their
  class; members are one indent deeper.
- Constructor initializer lists and base lists break before the colon and before each comma, one entry per line.
- Spaces around binary, assignment and ternary operators, after commas and after `if`, `for`, `while`, `switch`
  and `catch`. No space before a function call's parenthesis or inside parentheses.
- Pointer and reference markers bind to the type: `T* Value`, `const T& Value`.
- Braced initializer lists have spaces inside: `{ 1, 2 }`.
- Function definitions are separated by one empty line.
- Include order, `using` declarations, comments and string literals are kept as written.

## Comments

### Declaration comments

- Declarations are documented in the header, when a header exists. The implementation does not repeat that text.
- A declaration comment tells a user what they need to use the declaration correctly without reading the
  implementation. Start with what it is or does, usually in one or two sentences.
- Leave out how it works. Algorithm steps, formulas and the reasons behind constants belong in the implementation,
  next to the code they explain. A declaration comment is too long when it narrates steps in order, explains a
  formula or describes cases that only matter inside the implementation.
- Functions: say what the function does and returns. Document parameters whose role is not clear from their name and
  type, one short line each: flags, out parameters, units, valid ranges and sentinel values.
- Classes and structs: say what the type represents or is responsible for, and who creates or owns its instances
  when that is not obvious. Do not summarize the members.
- Members: comment a member only when its name and type do not tell enough (units, valid range, sentinel values,
  when it is set, cleared or valid, how it relates to other members). Members that belong together share one comment.
- Enums and constants: say what the enum selects; comment single values only when their name does not explain them.
  Give a constant's purpose and unit.
- Local variables: prefer a clear name over a comment.

### Block comments

- Inside functions, comment only non-obvious logic: complex conditions or loops, multi-step algorithms, edge cases
  and performance choices.
- Explain the reason or intent of the section directly below, usually in one or two sentences. Do not narrate
  individual operations.
- If code is hard to comment clearly, refactor it for readability instead.

## Optional controls

Core window, command, layout and input code does not name optional controls such as toolbars, list views or track
bars. Each optional control installs its own native handler when it is constructed, so a static program contains only
the controls it uses.
