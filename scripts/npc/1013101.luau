--!strict
-- Utah (1013101), Front Yard (100030102): Evan's brother, and more Dog Food for Feeding Bull Dog (22001)
local evan = require("lib/evan")

if evan.isStarted(user, evan.quest.feedingBullDog) and not user:hasItem(evan.item.dogFood) then
	npc:sayNext("You lost the dog food? Geez, you're so clumsy!")
	if not user:gainItem(evan.item.dogFood) then
		npc:sayOk("Make some room in your Etc inventory first, then I'll give you more.")
		return
	end
	npc:sayOk(`Well, here, take some more. Make sure not to lose it! If you don't feed #p{evan.npc.bullDog}# soon, he might try to eat a person!`)
	return
end
if evan.isDragonJob(user.job) then
	npc:sayOk("Hey, Evan! Is that little lizard following you around again? Hahaha, just kidding. He's kind of cool.")
	return
end
npc:sayOk("Hey, Evan. Call me Older Brother, will ya? Come on, just once!")
