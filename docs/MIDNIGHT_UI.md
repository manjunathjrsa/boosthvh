# Midnight menu refresh

V7.1 removes closed-menu mapping work, caches HUD telemetry/text measurement,
uses lighter HUD panels and adds circle-key capture in Settings. The open menu
retains its Midnight glass styling. See [V7.1 details](V7_1_MOVEMENT_PERFORMANCE.md).

V7.0 expands this design to eight scrollable pages, named dropdowns, key capture,
native console setters, movement/weapon overrides, profiles and timing/shift
status. The menu fits its height to the viewport (up to 680 px), retains Home,
arrows and page navigation, and scrolls long pages. See
[V7 implementation](V7_IMPLEMENTATION.md) for current controls and validation.
The description below records the earlier three-page refresh.

The native VGUI menu and HUD share `Menu_Theme.hpp`: midnight surfaces,
translucent panels, layered shadows, rounded corners, subtle edge highlights,
lavender accents, and Segoe UI type roles (12/14/16/24 px). The existing font
is used if the new font cannot be created. This is a lightweight glass
treatment without a framebuffer blur pass or external textures.

`Menu_Render.hpp` renders all three pages with consistent navigation, cards,
toggles, sliders, value fields, preset selectors, action buttons and tint
swatches. Text is measured and shortened to fit its available width. Each
setting has a concise description. Hover and keyboard selection share a
visible focus treatment. HUD watermark and telemetry use the same glass panel,
font and text palette; unknown feedback is labelled unconfirmed.

`Menu.hpp` retains the original setting handlers, input capture, Home toggle,
arrow navigation, Page Up/Down, Enter actions and slider behavior. Mouse hit
regions use the refreshed sidebar/row geometry. The window is 860 by 460 at
normal resolutions and narrows with the viewport. Designed for 640x480 and
larger viewports; very small viewports are not fully supported. Longer pages
increase the computed height. No new combat logic or presets were introduced.

Validation: Release Win32 build completed without warnings. Input/render
coordinates were reviewed together. The live VGUI result, font rendering and
mouse behavior have not been visually verified inside the game.

Build: `Release/Compitator_Ware.cpl`.
