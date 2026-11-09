--!strict
-- Kiriko (1102001, Npc.wz script outSecondDH), Second Drill Hall (913001000-913001002): the way out
local cygnus = require("lib/cygnus_advancement")

if not npc:askYesNo("Are you done with the Knighthood Exam? Should I let you out?") then
	npc:sayOk("Okay, good luck hunting.")
	return
end
user:warp(cygnus.field.drillHallEntrance, cygnus.portal.secondDrillHall)
