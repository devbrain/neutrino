# Test fonts

| File | What | Licence |
|------|------|---------|
| `NotoSans-Regular-Latin1.ttf` | Noto Sans Regular 2.015 (hinted), cut down to U+0020–U+007E, U+00A0–U+00FF, U+2014, U+2026 and U+20AC | SIL Open Font License 1.1, `NotoSans-OFL.txt` |

Noto Sans comes from <https://github.com/notofonts/notofonts.github.io>
(`fonts/NotoSans/hinted/ttf/NotoSans-Regular.ttf`). The licence reserves no font name, so the cut-down
copy keeps it. It was made with fontTools 4.46:

```
pyftsubset NotoSans-Regular.ttf --unicodes="U+0020-007E,U+00A0-00FF,U+2014,U+2026,U+20AC" \
    --notdef-outline --name-IDs='*' --name-legacy --name-languages='*' \
    --output-file=NotoSans-Regular-Latin1.ttf
```
