--!strict
-- Vita (2159007) out of her vat: in 931000013 she follows the player out, elsewhere a line
local resistance = require("lib/resistance")

if user.fieldId ~= resistance.field.brokenVat then
	npc:sayOk("It's been...a really long time since I've been outside the laboratory.")
	return
end
resistance.talk(npc, {
	"Whoa. Wh-what happened? The glass is broken... Did that vibration earlier break it?",
	{ me = "Now, there's nothing stopping you right? Let's get out of here!" },
	"But...",
	{ me = "Do you WANT to stay here or something?" },
	"Of course not!",
	{ me = "Then hurry up! Let's go!" },
})
user:warp(resistance.field.roadOut, "st00")
