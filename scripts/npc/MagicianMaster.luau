--!strict
-- Grendel the Really Old (1032001), Magic Library: the magician instructor, the end of the Hayato 57128
local advancement = require("lib/job_advancement")
local hayatoStory = require("lib/hayato_story")

if require("lib/shade_maple").npcTalk(npc, user) then
	return
end
if require("lib/luminous_story").npcTalk(npc, user) then
	return
end
if hayatoStory.npcTalk(npc, user) then
	return
end
advancement.jobInstructor(npc, user, {
	greeting = "Study hard. A Magician's power is earned.",
	firstJobQuest = 1402,
	secondJobQuest = 1414,
	secondJobTests = { 1415, 1416, 1417 },
	thirdJobQuest = 1434,
	thirdJobInstructor = 2020009,
})
