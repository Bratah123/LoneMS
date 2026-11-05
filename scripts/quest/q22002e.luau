--!strict
-- Sandwich for Breakfast (22002), end script, Anna (1013100): the Straw Hat
local evan = require("lib/evan")

-- The experience Anna gives with the Straw Hat
local rewardExp = 60

local reward = { [evan.item.strawHat] = 1 }
if not user:canExchange(reward) then
	npc:sayOk("Did you eat your breakfast, Evan? I have something for you, but your Equip inventory is full. Make some room first.")
	return
end
npc:sayNext(`Did you eat your breakfast, Evan? Here, wear this so the sun doesn't get to you.\r\n\r\n#fUI/UIWindow2.img/QuestIcon/4/0#\r\n#v{evan.item.strawHat}# #t{evan.item.strawHat}#\r\n#fUI/UIWindow2.img/QuestIcon/8/0# {rewardExp} exp`)
if quest.state ~= evan.kStarted or not quest:complete() then
	return
end
user:exchange(reward)
user:gainExp(rewardExp)
evan.tutorialImage(user, "s23", 4)
