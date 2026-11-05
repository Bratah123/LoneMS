--!strict
-- Strange Dream (22000), end script, Utah (1013101)
local evan = require("lib/evan")

-- The experience Utah gives for the dream
local rewardExp = 20

npc:sayNext("Hey, Evan, wassup? What's with the dark circles under your eyes? Didn't sleep well? Huh? Had a strange dream? Whoa, a dream about a Dragon?")
npc:sayNextPrev(`Muhahahahaha, a Dragon? Are you serious? I don't know how to interpret dreams, but that sounds like a good one! Did you see a dog in your dream too?\r\n\r\n#fUI/UIWindow2.img/QuestIcon/8/0# {rewardExp} exp`)
if quest.state ~= evan.kStarted or not quest:complete() then
	return
end
user:gainExp(rewardExp)
evan.tutorialImage(user, "s21", 2)
