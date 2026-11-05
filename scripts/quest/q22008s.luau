--!strict
-- Chasing away the Foxes (22008), start script, Utah (1013101): the Treacherous Foxes of the Back Yard
local evan = require("lib/evan")

if not npc:askAccept("How odd. Have you noticed that the chickens aren't laying as many Eggs as they used to? I wonder if the recent increase of foxes has scared the chickens. If that's the case, we really need to take care of this quickly. Don't you agree?") then
	npc:sayOk("What? You'd let the foxes scare our chickens?")
	return
end
if not quest:start() then
	return
end
npc:sayOk("Right? Let's go and defeat those Foxes. Go on ahead and defeat #r10 #o9300385#es#k in the #b#m100030103##k first. I'll follow you and take care of what's left behind. It's to the #bright#k, now hurry!")
evan.tutorialImage(user, "s28", 10)
