--!strict
-- Hiver (1013203), Frog House (922030000): the way to each of his missions
local story = require("lib/evan_story")

-- The 22582 end demand
local teddyGhost = 4000594
local teddyGhostCount = 100

if story.isStarted(user, story.quest.thirdMission) and not user:hasItem(teddyGhost, teddyGhostCount) then
	if npc:askYesNo(`Where's my #b{teddyGhostCount} #t{teddyGhost}#s#k? The #r#o9001028##k have them. Shall I send you Deep Inside the Clocktower?`) then
		user:warp(story.field.deepInsideTheClocktower)
	end
	npc:sayOk("Don't keep me waiting too long.")
	return
end
if story.isStarted(user, story.quest.freeSpirits) then
	npc:sayOk("The portal on the right leads to the #m922030010#. Climb to the top and open the pouch I gave you.")
	return
end
if story.isStarted(user, story.quest.doorBlocks) then
	npc:sayOk("The portal on the right leads into the safe. Eliminate the #r#o9300390##k while the guard is gone. Be quick!")
	return
end
if story.isStarted(user, story.quest.fifthMission) then
	if not user:hasItem(story.item.gruesomeBone) then
		if not user:gainItem(story.item.gruesomeBone) then
			npc:sayOk("Make room in your Etc inventory. I have something for you.")
			return
		end
		npc:sayNext("You lost the #t4032473#? Here is another one. Don't lose this one.")
	end
	npc:sayOk("The portal on the left leads to Turtle Island. Enter the cave in the center of the island and offer the #t4032473# at the altar.")
	return
end
npc:sayOk("The Black Wings work for the good of Maple World. Wait for my word on your next mission.")
