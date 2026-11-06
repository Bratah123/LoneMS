--!strict
-- Cutter (1096005), Survivor's Hut (3000200). His quests 2562-2568 and 2574 come from the client's bulb
local cannoneer = require("lib/cannoneer")

local quests = cannoneer.quest
local items = cannoneer.item

-- The Quest.wz Say reminder of each running quest whose end Cutter waits for
local reminders = {
	{ id = quests.stranded1, text = `Right side of the island! Starfish! Whack them! Bring me #b3 #t{items.yellowStarfishLeg}#s#k.` },
	{ id = quests.stranded2, text = "Take the portal on the top right of the cannon and whack the #bOak Barrels#k with your Regular Attack. Just mash Ctrl a bunch!" },
	{ id = quests.replacementPart, text = `The #b#t{items.ignitionDevice}##k is on the small island! To the right!` },
}

if cannoneer.isStarted(user, quests.greatEscape) then
	if npc:askYesNo("The Ignition Device is all hooked up. Ready to hop in the cannon?") then
		cannoneer.launchCannon(user)
	end
	npc:sayOk("Take your time. The cannon's not going anywhere. Neither am I, apparently.")
	return
end
for _, reminder in reminders do
	if cannoneer.isStarted(user, reminder.id) then
		npc:sayOk(reminder.text)
		return
	end
end
npc:sayOk("Been too long since I blew something up...")
