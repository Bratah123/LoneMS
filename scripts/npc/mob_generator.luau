--!strict
local evolution = require("lib/evolving_system")

local run = user.partyQuest
if run ~= nil and evolution.isRun(user) and npc:askYesNo("Restart the Monster Generator for this Link?") then
	run:signal("generator", user.fieldId)
end
