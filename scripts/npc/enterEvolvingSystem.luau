--!strict
local evolution = require("lib/evolving_system")

if user:questState(1807) == 2 then
	evolution.open(npc, user)
elseif user.fieldId == evolution.lab and (user:questState(1847) == 1 or user:questState(1848) == 1 or (user:questState(1847) == 2 and user:questState(1848) == 0)) then
	if npc:askYesNo("Reconnect to the warm-up program?") then
		evolution.startTutorial(user)
	end
else
	evolution.open(npc, user)
end
