--!strict
-- Mir (1013000), clicked: the advancement repair, the Unexpected Gifts and his talk
local evan = require("lib/evan")
local story = require("lib/evan_story")

if not evan.isDragonJob(user.job) then
	npc:sayOk("...")
	return
end
if evan.repairAdvancements(npc, user) then
	return
end
if story.offerUnexpectedGift(npc, user) then
	return
end
for id = evan.firstStoryQuest, evan.lastStoryQuest do
	if evan.isStarted(user, id) then
		npc:sayOk(`Master, we still have to finish #b#y{id}##k. Let's go!`)
		return
	end
end

local stage = evan.stageOf(user.job) :: number
-- Evan 2210, the stage where Mir drops the egg shell hat
local grownStage = 3
-- Evan 2216, the stage where Mir learns the Onyx skills
local onyxStage = 9
if stage < grownStage then
	npc:sayOk("Master, I'm hungry... Just kidding! What should we do today? Let's go on an adventure together!")
elseif stage < onyxStage then
	npc:sayOk("Master, let's get stronger together. When you grow, I grow too!")
else
	npc:sayOk("I am an Onyx Dragon, Master. As long as we are together, nothing can stand in our way.")
end
