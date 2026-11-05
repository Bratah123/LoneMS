--!strict
-- Fixing the Fence (22004), start script, Gustav (1013103): the Thick Branches from the Stumps
local evan = require("lib/evan")

npc:sayNext("The pigs at the farm have been acting strange these past couple of days. They've been angry and irritable for no reason. I was worried so I came out to the farm early this morning, and sure enough, it seems like a few of these Pigs got past the fence.")
if not npc:askAccept(`Before I go and find the Pigs, I should mend the broken fence. Luckily, it wasn't damaged too badly. I just need a few Thick Branches to fix it right up. Will you bring me #b{evan.thickBranchCount} #t{evan.item.thickBranch}#es#k, Evan?`) then
	npc:sayOk("Hmm. Utah would have volunteered to do it even before I asked.")
	return
end
if not quest:start() then
	return
end
npc:sayOk(`Oh, that's very nice of you. You'll find the #b#t{evan.item.thickBranch}#es#k on the nearby #rStumps#k. They're not too strong, but use your skills and items when you find yourself in danger.`)
evan.tutorialImage(user, "s25", 6)
