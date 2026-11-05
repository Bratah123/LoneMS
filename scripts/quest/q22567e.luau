--!strict
-- Secret Organization's First Mission (22567), end script, Hidden Brick (2012034): the accelerant goes behind the brick
local story = require("lib/evan_story")

local accelerant = story.item.rapidGrowthAccelerant

if not user:hasItem(accelerant) or not quest:canComplete() then
	npc:sayNext("#b(You pulled the piece of paper out of the brick again.)#k")
	npc:sayOk("Collect #bGrowth Accelerant#k in the #b#m103000000# Swamp Region#k and put them in the bricks.\r\nThis monster has the highest probability to have the Growth Accelerant.\r\n#b#o2230114##k")
	return
end
if not quest:complete() then
	return
end
user:removeItem(accelerant, 1)
npc:sayOk("#b(You put the #t4034070# behind the brick and slide it back into place.)#k")
