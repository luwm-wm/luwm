-- luwm config
-- reload: on save or super+shift+r. on error the previous config stays active.

luwm.border = 3
luwm.focus = "#9aa0bf"
luwm.unfocus = "#2d303d"

local terminal = "foot"
local menu = "dmenu_run"

luwm.autostart("setwall")

luwm.key("super+Return", luwm.spawn(terminal))
luwm.key("super+d", luwm.spawn(menu))
luwm.key("super+q", luwm.close)
luwm.key("super+f", luwm.fullscreen)
luwm.key("super+space", luwm.tile)
luwm.key("super+Tab", luwm.raise)
luwm.key("super+grave", luwm.lower)
luwm.key("super+shift+r", luwm.reload)
luwm.key("super+shift+q", luwm.quit)

for i = 1, 4 do
	luwm.key("super+" .. i, function() luwm.workspace(i) end)
	luwm.key("super+shift+" .. i, function() luwm.send(i) end)
end

luwm.key("XF86AudioRaiseVolume", luwm.spawn("amixer -q set Master 5%+ unmute"))
luwm.key("XF86AudioLowerVolume", luwm.spawn("amixer -q set Master 5%-"))
luwm.key("XF86AudioMute", luwm.spawn("amixer -q set Master toggle"))

-- your own keys, for example
-- luwm.key("super+w", luwm.spawn("firefox"))
