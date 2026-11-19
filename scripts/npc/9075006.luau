--!strict
local evolution = require("lib/evolving_system")

evolution.claimWarmUpReward(user)
if user:questState(1805) == 1 or user:questState(1806) == 1 or user:questState(1847) == 1 or (user:questState(1847) == 2 and user:questState(1848) ~= 2) then
	if npc:askYesNo("Resume the warm-up program?") then
		evolution.startTutorial(user)
	end
elseif user:questState(1845) == 1 or user:quest(1845):canStart() then
	if npc:askYesNo("Claudine is calling from the Resistance Secret Plaza. Go there now?") and (user:questState(1845) == 1 or user:quest(1845):start()) then
		user:warp(310010000)
	end
else
	npc:sayOk("ESS is online. Select an available quest to continue system initialization.")
end
