--!strict
local dualBlade = require("lib/dual_blade")
local balrog = require("lib/balrog")

if dualBlade.isStarted(user, dualBlade.quest.tristansKeepsake) and not user:hasItem(dualBlade.item.tristansKeepsake) then
	if npc:askYesNo("You still haven't found my master's Keepsake? Shall I let you into the #bStorage Room#k again?") then
		user:warp(dualBlade.field.muYoungsStorage)
	end
	return
end
balrog.boss:acceptParty(npc, user)
