--!strict
-- Find the Master Key! (53247) end at the Master Key Container (9270085): the key, then Hectare 2
local tutorial = require("lib/jett_tutorial")

if tutorial.openMasterKey(npc, user) then
	user:warp(tutorial.field.hectare2Entrance)
end
