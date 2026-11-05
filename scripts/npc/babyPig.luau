--!strict
-- Piglet (1013200), Lush Forest (900020100, 900020110): the Piglet of Rescuing the Piglet (22005)
local evan = require("lib/evan")

if not evan.isStarted(user, evan.quest.rescuingThePiglet) or user:hasItem(evan.item.piglet) then
	npc:sayOk("Oink oink!")
	return
end
if not user:gainItem(evan.item.piglet) then
	npc:sayOk("#b(The Piglet is ready to go home, but you have no room for it in your Etc inventory.)#k", { playerSpeaks = true })
	return
end
user:quest(evan.quest.pigletRescued):forceComplete()
npc:sayOk("#b(You pick up the Piglet. Time to take it back to Dad at the Farm Center.)#k", { playerSpeaks = true })
