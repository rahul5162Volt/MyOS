# Code style

## Layout

`.clang-format` decides: 4 spaces, braces on their own line, 100 columns, always braces.

```
git ls-files '*.c' '*.h' | grep -v font_data.h | xargs clang-format -i
```

Use `/* clang-format off */` only for a table whose shape carries meaning, such as the scancode map.
`gui/font/font_data.h` is generated; don't format or edit it. Assembly is formatted by hand.

## Rules the tool can't check

| Topic | Rule |
| --- | --- |
| Names | `module_verb_noun`; types end in `_t`; constants in `CAPS` |
| Numbers | `uint32_t` and friends for sizes and counts, `int` for yes/no, no unexplained numbers |
| Loops | `for` for counting, not `while` with a counter set up earlier |
| Comments | Say why, not what. One line where one line is enough |
| Repetition | The same block twice becomes a function |
| Headers | `#ifndef` guards and a short comment on what the module does |

Older code does not follow all of these yet. Bring a file up to date when you change it.
