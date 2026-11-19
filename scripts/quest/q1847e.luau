--!strict
local evolution = require("lib/evolving_system")

if evolution.isTutorial(user) and user.fieldId == evolution.control then
	npc:sayNext("The enhanced training program is online. Your first course is in Link 1.")
	quest:complete()
end
