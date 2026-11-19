--!strict
local evolution = require("lib/evolving_system")

if user.fieldId == evolution.lab and npc:askAccept("Connect to the upgraded Evolution System for a warm-up session?") and quest:start() then
	evolution.startTutorial(user)
end
