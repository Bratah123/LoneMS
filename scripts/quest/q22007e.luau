--!strict
-- Collecting Eggs (22007), end script, Utah (1013101): the Egg for the Incubator
local evan = require("lib/evan")

-- The experience Utah gives with the Incubator
local rewardExp = 360

npc:sayNext("Oh, did you bring the Egg? Here, give it to me, and I'll give you the Incubator.")
if not npc:askYesNo(`Alright, here you go. I have no idea how to use it, but it's yours.\r\n\r\n#fUI/UIWindow2.img/QuestIcon/8/0# {rewardExp} exp`) then
	npc:sayOk("Changed your mind? The Incubator's not going anywhere.")
	return
end
if quest.state ~= evan.kStarted or not quest:complete() then
	return
end
user:exchange({ [evan.item.egg] = -1 })
user:gainExp(rewardExp)
evan.tutorialImage(user, "s27", 9)
