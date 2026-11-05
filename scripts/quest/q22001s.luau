--!strict
-- Feeding Bull Dog (22001), start script, Utah (1013101): the Dog Food for Bull Dog
local evan = require("lib/evan")

npc:sayNext("Haha, I had a good laugh. But enough with that nonsense, feed Bull Dog, would you?")
npc:sayNextPrev("#bWhat? That's your job, Utah!#k", { playerSpeaks = true })
if not npc:askAccept("You little brat! I told you to call me Older Brother! You know how much Bull Dog hates me. He'll bite me if I go near him. You feed him. He likes you.") then
	npc:sayOk("Come on, he'll bite me! Talk to me again when you're ready to feed him.")
	return
end
if not user:canHold(evan.item.dogFood) then
	npc:sayOk("Make some room in your Etc inventory first. I have the dog food right here.")
	return
end
if not quest:start() then
	return
end
user:gainItem(evan.item.dogFood)
npc:sayOk(`Hurry up and head #bleft#k to feed #b#p{evan.npc.bullDog}##k. He's been barking to be fed all morning. Feed him and come back to see me.`)
