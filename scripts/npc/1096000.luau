--!strict
-- Skipper (1096000), Towards Maple Island (3000600) and the ship: The New Adventure Begins (2573) without the bulb
local cannoneer = require("lib/cannoneer")

if user.fieldId ~= cannoneer.field.towardsMapleIsland or not cannoneer.isTutorialBeginner(user) then
	npc:sayOk("We've got a good headwind. Perfect weather for sailing.")
	return
end
if user:questState(cannoneer.quest.newAdventure) == cannoneer.kCompleted then
	npc:sayNext("You look like you've been through a storm. Let me row you to the island.")
	user:warp(cannoneer.field.shallowBeach)
end
cannoneer.boardShip(npc, user)
