--!strict
-- Mu Young (1061014), Bottom of the Temple (105100100): the way back into his storage room during 2635
local dualBlade = require("lib/dual_blade")

if dualBlade.isStarted(user, dualBlade.quest.tristansKeepsake) and not user:hasItem(dualBlade.item.tristansKeepsake) then
	if npc:askYesNo("You still haven't found my master's Keepsake? Shall I let you into the #bStorage Room#k again?") then
		user:warp(dualBlade.field.muYoungsStorage)
	end
	return
end
npc:sayOk("Never thought I'd run into another person in a place like this! I'm Mu Young. The revival of Balrog must be stopped at all costs.")
