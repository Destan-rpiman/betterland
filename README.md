# Betterland

**English** · [Türkçe](README.tr.md)

Betterland pairs Hyprland 0.57.2 with a desktop for files, application shortcuts and a searchable window overview. Windows tile automatically. A newly opened window receives keyboard focus even when the pointer stays on the desktop. The compositor keeps the app’s own title controls and adds no extra title bar.

## Controls

| Control | Action |
| --- | --- |
| Super + Q / Super + E | Open Kitty / Dolphin |
| Super + C or Alt + F4 | Ask the focused app to close |
| Super + H | Hide a window and let its neighbors use the space |
| Super + Tab | Browse all workspaces and restore minimized windows |
| Super + V | Toggle floating and tiled layout |
| Super + left / right drag | Move / resize |
| Super + 1…0 | Switch to workspace 1…10 |
| Super + Shift + 1…0 | Send the focused window there |

**Super** is the Windows key. In the overview, type part of a title or app name, use Tab or the arrows to select a window and press Enter. Esc dismisses the overview. Choose a workspace at the top to switch directly. Preview images stay in memory. Windows marked `no_screen_share` show an icon.

When the app sends standard window requests, its **_** hides the window, **□** changes between floating and tiled, and **×** uses the app’s own close behavior. For apps that manage their own buttons or system tray, use the shortcuts above. Closing can still prompt to save work.

Kitty, Konsole, Alacritty and foot retain regular borders and keyboard controls even with a translucent background. For a transparent overlay, window shortcuts and Super-drag target the eligible window underneath the pointer on the same monitor and workspace. With no target they do nothing. Detection uses surface opacity and small alpha samples. Override it by tagging a window `+masa-opaque` or `+masa-transparent` in a window rule.

## Desktop

- Right-click empty space and choose **Add application…** to search installed launchers. An existing file is never replaced by this picker.
- Double-click to open, drag on empty space for a rounded selection rectangle, or drag icons to arrange them. F2 renames, F5 refreshes and Ctrl+H shows hidden files.
- Open **File Manager** to browse your home directory. Drag a desktop item onto **Trash** or press Delete and confirm. Open Trash in Dolphin to restore it.
- Choose **Türkçeye geç** in the desktop menu to switch to Turkish. The choice persists in `~/.config/hypr-masa/yerlesim.ini` along with icon positions. `BETTERLAND_LANG=en` or `tr` provides the initial language. `BETTERLAND_OUTPUT` chooses a preferred monitor for new items.

## Build

Use the [Hyprland 0.57.2 source requirements](https://github.com/hyprwm/Hyprland/blob/v0.57.2/CMakeLists.txt), a C++26-capable toolchain, Git, CMake 3.30+ and Ninja. The desktop also needs Qt 6 Widgets, Network, Concurrent and Wayland, LayerShellQt, KF6 KIO, KF6 Service, pkg-config, wayland-client and wayland-scanner. The desktop uses `hyprctl`, `kioclient`, Dolphin and `notify-send` at runtime. The example uses Kitty, Breeze icons and the black Bibata Modern Classic cursor. Waybar and Dunst are optional.

```sh
./build.sh prepare
./tests/check.sh
JOBS=1 ./build.sh
```

`prepare` checks the exact revision in [BASE](BASE), applies the patch to `build/Hyprland` and obtains the pinned submodules. Git and the dependency fetches need network access on a fresh build. Set `GLAZE_SOURCE_DIR` to a local Glaze v7.2.0 checkout if needed. Build just one part with `./build.sh desktop` or `./build.sh wm`. Outputs are `build/desktop/hypr-masa` and `build/wm/Hyprland`. Building leaves your installed compositor and session untouched.

## Try it and keep a way back

1. Save your existing Hyprland configuration and keep a working session entry available. Use matching Hyprland 0.57.2 runtime components. The patch also supports per-monitor `overscan_t`, `overscan_b`, `overscan_l` and `overscan_r`.
2. Install the desktop with `cmake --install build/desktop --prefix "$HOME/.local"`. Ensure the session can find `~/.local/bin/hypr-masa` and `hyprctl`. Choose the patched `build/wm/Hyprland` binary for a separate test session.
3. Review [betterland.lua](config/betterland.lua), merge any duplicate bindings, copy the file next to `hyprland.lua` and load it with `require("betterland")`. Set the preferred language or monitor in the sample if desired. Start the optional [workspace strip](config/waybar.jsonc) and [notifications](config/dunstrc) once per session. The strip has no task list.
4. Copy the two [launchers](shortcuts) to your XDG desktop directory if desired. Review their contents before making them executable. Both use Dolphin.

```sh
desk=$(xdg-user-dir DESKTOP)
if [ -n "$desk" ] && [ "$desk" != "$HOME" ]; then
    mkdir -p "$desk"
    for f in shortcuts/*.desktop; do
        target="$desk/$(basename "$f")"
        if [ ! -e "$target" ] && [ ! -L "$target" ]; then install -m 700 "$f" "$target"; fi
    done
fi
```

To roll back, select the original session, restore the previous Lua configuration and remove only the launchers and desktop executable you installed. Keep your personal files in the desktop directory.

## Verification and attribution

[Manual checks](tests/README.md) cover focus, tiling, minimize, restore, overlays and language switching. The patch contains additional Hyprtester cases. This is an independent customization. The upstream license is in [licenses/Hyprland.txt](licenses/Hyprland.txt). The Wayland protocol files carry their own notices.
