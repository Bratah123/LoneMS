--!strict
local evolution = require("lib/evolving_system")

local quest = user:quest(1845)
if user.fieldId == evolution.lab and (quest.state == 1 or quest:canStart()) then
	if npc:askYesNo("Urgent transmission from Claudine. Go to the Resistance Secret Plaza?") and (quest.state == 1 or quest:start()) then
		user:warp(310010000)
	end
else
	npc:sayOk("No incoming transmission.")
end
