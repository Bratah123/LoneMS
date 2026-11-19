--!strict
local evolution = require("lib/evolving_system")

local run = user.partyQuest
if run ~= nil and evolution.isRun(user) then
	if evolution.isTutorial(user) and user:questState(1847) == 2 and user:questState(1848) == 0 then
		if npc:askYesNo("Begin the enhanced warm-up in Link 1?") and user:quest(1848):start() then
			user:warp(evolution.links[1])
		end
	elseif npc:askYesNo("End the simulation and return everyone to the Evolution Lab?") then
		run:signal("leave")
	end
elseif npc:askYesNo("Return to the Evolution Lab?") then
	user:warp(evolution.lab)
end
