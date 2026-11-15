--!strict
-- Athena Pierce (1012100), Bowman Instructional School: the bowman instructor, the Shade's Maple World, the Hayato 57123-57131
local advancement = require("lib/job_advancement")
local hayatoStory = require("lib/hayato_story")
local mercedesStory = require("lib/mercedes_story")

if require("lib/shade_maple").npcTalk(npc, user) then
	return
end
if require("lib/shade_advancement").npcTalk(npc, user) then
	return
end
if mercedesStory.npcTalk(npc, user) then
	return
end

if hayatoStory.npcTalk(npc, user) then
	return
end
advancement.jobInstructor(npc, user, {
	greeting = "Train hard. A Bowman's aim is earned.",
	firstJobQuest = 1403,
	secondJobQuest = 1418,
	secondJobTests = { 1419, 1420 },
	thirdJobQuest = 1438,
	thirdJobInstructor = 2020010,
})
