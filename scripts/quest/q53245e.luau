--!strict
-- Defeat the Guards! (53245) end at Burke (9270083): the three guards down, then the Key Keeper's Room
local tutorial = require("lib/jett_tutorial")

if tutorial.finishGuards(npc, user) then
	user:warp(tutorial.field.keyKeepersRoom)
end
