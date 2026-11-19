--!strict
local evolution = require("lib/evolving_system")

if user.fieldId == evolution.lab and npc:askAccept("Connect to the Evolution System?") and quest:start() then
	evolution.startTutorial(user)
end
