--!strict
-- Von (2159002) in Neglected Rocky Mountain (931000000)
local resistance = require("lib/resistance")

resistance.talk(npc, {
	"If Jun's too chicken, let's leave him here. But why's it have to be hide-and-seek? Let's play something cool...",
	{ npc = resistance.npc.jun, text = "That's not what I said...", flip = true },
})
