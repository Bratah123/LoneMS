--!strict
-- Monkey (1096003), Shallow Beach (3000100). His quests 2561, 2560, 2562, 2567 and 2574 come from the client's bulb
local cannoneer = require("lib/cannoneer")

local apple = cannoneer.item.apple

if cannoneer.isStarted(user, cannoneer.quest.restAndRecover) and user:hasItem(apple) then
	npc:sayOk(`Ook ook! Om nom nom! (The monkey mimes eating the #t{apple}# again. Open your Inventory with the #bI#k key and double-click the apple to eat it.)`)
	return
end
npc:sayOk("Ooook! Oo... Ook!")
