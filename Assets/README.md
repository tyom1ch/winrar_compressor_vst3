# Assets

Everything here is embedded into the plugin with `juce_add_binary_data` (only `Assets/*.png`;
`Assets/source/` is not embedded).

Design coordinates = pixel coordinates of `source/mockup.png` (1608 x 978).
UI scale 100% draws them at half size (804 x 489).

| File | Source | Notes |
|---|---|---|
| tb_open, tb_compress, tb_test, tb_view, tb_delete, tb_find, tb_wizard, tb_info, tb_bypass | cut from mockup toolbar | background removed by border flood fill |
| logo | mockup, left panel | books + "RARLAB WinRAR®" |
| banner | mockup, left panel | sunset, kept rectangular |
| about_banner | mockup, "О программе" group | |
| about_icon | mockup, "О программе" group | belted books, 64 px |
| icon32, icon48 | downscaled about_icon | title bar, preset list, combo |

Regenerate: `python -I tools/extract_assets.py`. Crop boxes are in the script.

Window chrome, buttons, check boxes, combo boxes, scroll bars, group boxes, the transfer
graph, LED meters and the book-stack faders are drawn in code (`XpLookAndFeel`, `XpWidgets`).

WinRAR, RARLAB and their logos are trademarks of win.rar GmbH. Personal use only.
