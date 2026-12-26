# Betterland

**English** · [Türkçe](README.tr.md)

Betterland adds desktop icons, a window switcher and title buttons to Hyprland 0.57.2. Your windows tile automatically, with no application taskbar. The compositor patch is pinned to the exact upstream revision in [BASE](BASE).

| Control | Action |
| --- | --- |
| _ or Super + H | Hide a window and give its space to the remaining tiled windows |
| Super + Tab | Find and restore a window, including minimized windows |
| □ or Super + V | Switch between floating and tiled layout |
| × or Super + C | Ask the app to close |
| Super + left / right drag | Move / resize a window |

Transparent clients keep their tile and lose the compositor frame. If one overlays a window, window shortcuts target the visible opaque client underneath the pointer on that same workspace and monitor. With no eligible target, the shortcut does nothing.

The patch includes monitor overscan support and the Hyprland license in [licenses/Hyprland.txt](licenses/Hyprland.txt). Betterland is an independent customization.
