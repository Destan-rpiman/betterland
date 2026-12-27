-- Load with require("betterland") from hyprland.lua. Merge duplicate bindings first.
-- The desktop follows the system locale until a language is chosen in its menu.
-- hl.env("BETTERLAND_LANG", "tr")
-- hl.env("BETTERLAND_OUTPUT", "HDMI-A-1")
hl.env("XCURSOR_THEME", "Bibata-Modern-Classic")
hl.env("XCURSOR_SIZE", "24")
hl.config({
    cursor = { enable_hyprcursor = false },
    binds = { drag_threshold = 4 },
    input = { follow_mouse = 1, mouse_refocus = false, follow_mouse_threshold = 5 },
    general = {
        layout = "dwindle", gaps_in = 5, gaps_out = 15, border_size = 2, resize_on_border = true,
        col = {
            active_border = { colors = {"rgba(36baffff)", "rgba(527dffff)", "rgba(865affff)", "rgba(b352ffff)"}, angle = 45 },
            inactive_border = { colors = {"rgba(284974aa)", "rgba(563576aa)"}, angle = 45 },
        },
    },
    dwindle = { preserve_split = true },
    decoration = { rounding = 13, rounding_power = 2 },
})

hl.on("hyprland.start", function()
    hl.exec_cmd("hypr-masa")
    -- Optional if your session does not already start these services
    -- hl.exec_cmd("waybar -c ~/.config/hypr/waybar.jsonc -s ~/.config/hypr/waybar.css")
    -- hl.exec_cmd("dunst -config ~/.config/hypr/dunstrc")
end)

hl.curve("betterlandSlide", { type = "bezier", points = { {0.23, 1}, {0.32, 1} } })
hl.animation({ leaf = "layersIn", enabled = true, speed = 4, bezier = "betterlandSlide", style = "fade" })
hl.animation({ leaf = "layersOut", enabled = true, speed = 2.5, bezier = "betterlandSlide", style = "fade" })
hl.layer_rule({ name = "masa-notifications", match = { namespace = "^notifications$" }, animation = "slide top" })
hl.layer_rule({ name = "masa-desktop", match = { namespace = "^masa-desktop$" }, no_anim = true })
hl.layer_rule({ name = "masa-overview", match = { namespace = "^masa-overview$" }, animation = "fade" })
hl.window_rule({ name = "masa-kitty-tiled", match = { class = "^kitty$" }, float = false, suppress_event = "maximize" })
hl.window_rule({ name = "masa-dialogs", match = { class = "^hypr-masa$" }, float = true, center = true, suppress_event = "maximize" })

hl.bind("SUPER + Tab", hl.dsp.exec_cmd("hypr-masa --overview"))
hl.bind("SUPER + Q", hl.dsp.exec_cmd("kitty"))
hl.bind("SUPER + E", hl.dsp.exec_cmd("dolphin"))
hl.bind("SUPER + C", hl.dsp.window.close())
hl.bind("ALT + F4", hl.dsp.window.close())
if hl.dsp.window.minimize then
    hl.bind("SUPER + H", hl.dsp.window.minimize())
end
hl.bind("SUPER + V", hl.dsp.window.float({ action = "toggle" }))
hl.bind("SUPER + mouse:272", hl.dsp.window.drag(), { mouse = true })
hl.bind("SUPER + mouse:273", hl.dsp.window.resize(), { mouse = true })
for i = 1, 10 do
    local key = i % 10
    hl.bind("SUPER + " .. key, hl.dsp.focus({ workspace = i }))
    hl.bind("SUPER + SHIFT + " .. key, hl.dsp.window.move({ workspace = i }))
end
