--!strict
-- Fixing the Fence (22004), end script, Gustav (1013103): the branches for the Strong Wooden Chair
local evan = require("lib/evan")

-- The experience Gustav gives with the chair
local rewardExp = 210

local trade = { [evan.item.thickBranch] = -evan.thickBranchCount, [evan.item.strongWoodenChair] = 1 }
if not user:canExchange(trade) then
	npc:sayOk("Ah, you brought the branches! I have a reward for you, but your Set-up inventory is full. Make some room first.")
	return
end
npc:sayNext(`Ah, did you bring all the Thick Branches? That's my kid! What shall I give you as a reward?... Let's see... Oh, right!\r\n\r\n#fUI/UIWindow2.img/QuestIcon/4/0#\r\n#v{evan.item.strongWoodenChair}# #t{evan.item.strongWoodenChair}#\r\n#fUI/UIWindow2.img/QuestIcon/8/0# {rewardExp} exp`)
if quest.state ~= evan.kStarted or not quest:complete() then
	return
end
user:exchange(trade)
user:gainExp(rewardExp)
evan.tutorialImage(user, "s26", 7)
