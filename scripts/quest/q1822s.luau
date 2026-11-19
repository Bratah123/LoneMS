--!strict
local evolution = require("lib/evolving_system")

if evolution.isRun(user) and user.fieldId == evolution.links[2] and npc:askAccept("Activate the disguise and reach the Link 2 Control Device in one minute?") and quest:start() then
	evolution.applyDisguise(user)
end
