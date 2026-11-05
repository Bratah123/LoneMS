--!strict
-- Potter (2092101), Pirate Treasure Vault (925110000): the kidnapped Potter of 22408 lets the user carry him out
local story = require("lib/evan_story")

if not story.isStarted(user, story.quest.unbreakablePorcelain) or user:hasItem(story.item.potter) then
	npc:sayOk("Hurry, take me back to #m251000000# before those pirates come back!")
	return
end
npc:sayNext("You came to rescue me? #p2092001# sent you? Thank goodness! These pirates locked me up so I would make pottery for them.")
if not npc:askYesNo("I'm as light as a feather, so you can carry me out of here. Shall we go?") then
	npc:sayOk("Please don't leave me here for long...")
	return
end
if not user:canHold(story.item.potter) then
	npc:sayOk("Your Etc inventory is full. Make some room so you can carry me.")
	return
end
user:gainItem(story.item.potter)
npc:sayNext("Now, take me to #b#p2092001##k in #b#m251000000##k.")
user:warp(story.field.redNosePirateDen3)
