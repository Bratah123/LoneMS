--!strict
local evolution = require("lib/evolving_system")

if user.fieldId == evolution.lab and user:questState(1803) == 1 then
	user:quest(1808):setRecord("find")
	user:showNpc(9075105, false)
	user:showNpc(9075006, true)
	npc:sayOk("Power restored. A hologram flickers to life at the main console.")
else
	npc:sayOk("The power control device is idle.")
end
