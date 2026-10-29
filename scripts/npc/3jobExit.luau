--!strict
-- Sparkling Crystal (1061010), Dimensional World, the way back to El Nath
local advancement = require("lib/job_advancement")

if npc:askYesNo("Do you want to leave the Dimensional World?") then
	user:warp(advancement.field.chiefsResidence, 0)
end
