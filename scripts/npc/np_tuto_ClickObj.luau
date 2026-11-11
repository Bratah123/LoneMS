--!strict
-- Burnt Remains (9270087) and Broken Wooden Box (9270082) in Wrecked Airship 1 (552000030)
local tutorial = require("lib/jett_tutorial")

-- String.wz Npc.img d0 of each object
local descriptions = {
	[tutorial.npc.burntRemains] = "There's nothing but ashes left.",
	[tutorial.npc.brokenWoodenBox] = "It's a box. It's made of wood. It's broken. That's about it.",
}

npc:sayOk(descriptions[npc.id] or "There's nothing here.", { playerSpeaks = true })
