--!strict
-- Burke (9270083) in Space Station Hectare 1 and 2, spawned by the tutorial field scripts
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) or user.fieldId ~= tutorial.field.hectare1 then
	npc:sayOk("Hurry!")
	return
end
if tutorial.isCompleted(user, tutorial.quest.defeatTheGuards) then
	npc:sayOk(tutorial.keyKeeperLine)
	return
end
tutorial.finishGuards(npc, user)
