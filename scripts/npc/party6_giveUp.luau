--!strict
-- Ellin Forest Milepost (2133002) in the maze: leave the run early
local poisonHaze = require("lib/poison_haze")

if not npc:askYesNo("Do you want to leave the forest? Your items will be taken.") then
	return
end
local run = user.partyQuest
if run ~= nil then
	run:signal("giveUp")
else
	user:warp(poisonHaze.field.guestHouse)
end
