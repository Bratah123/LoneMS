--!strict
-- Frog House (922030001), every entry: Rage (22596) brings out Hiver to fight
local story = require("lib/evan_story")

-- A spot on the room's floor, foothold y 31
local hiverX = 250
local hiverY = 31

if not story.isStarted(user, story.quest.rage) or field:mobCount(story.mob.gentleman) > 0 then
	return
end
field:spawnMobs(story.mob.gentleman, hiverX, hiverY)
