--!strict
-- Tristan's Keepsake (2635), start script, Mu Young (1061014): accepting warps to his storage room
local dualBlade = require("lib/dual_blade")

npc:sayNext("My master's ghost sent you for his Keepsake? He must really like you. It's in my storage room, somewhere...")
if not npc:askAccept("I don't have time to dig through all that junk myself. Go look for it in the #bStorage Room#k. I'll send you there when you accept.") then
	npc:sayOk("Suit yourself. It's not going anywhere.")
	return
end
if not quest:start() then
	npc:sayOk("You cannot go in right now.")
	return
end
user:warp(dualBlade.field.muYoungsStorage)
