--!strict
local evolution = require("lib/evolving_system")

local quest = user:quest(1825)
if evolution.isRun(user) and user.fieldId >= evolution.firstSkin and user.fieldId <= evolution.lastSkin and user.level >= 100 then
	if quest.state == 0 and npc:askYesNo("Start the Link 5 system correction program?") then
		quest:forceStart()
	elseif quest.state == 1 then
		evolution.report(npc, user, quest)
	else
		npc:sayOk("The Link 5 training program is complete.")
	end
else
	npc:sayOk("Destroy the corrupted monsters in Link 5 to correct the system error.")
end
