--!strict
-- Hen (1013104), Front Yard (100030102): the Egg of Collecting Eggs (22007)
local evan = require("lib/evan")

if not evan.isStarted(user, evan.quest.collectingEggs) or user:hasItem(evan.item.egg) then
	npc:sayOk("Cluck cluck...")
	return
end
if not user:gainItem(evan.item.egg) then
	npc:sayOk("#b(The Hen has laid an Egg, but you have no room for it in your Etc inventory.)#k", { playerSpeaks = true })
	return
end
npc:sayOk("#b(You carefully take an Egg from the Hen. Take it to Utah.)#k", { playerSpeaks = true })
