--!strict
-- Dark Lord (1052001), Thieves' Hideout. The Npc.wz script name is dualBladeJob
local advancement = require("lib/job_advancement")

if require("lib/luminous_auguries").npcTalk(npc, user) then return end

advancement.jobInstructor(npc, user, {
	greeting = "Train hard. A Thief's skill is earned.",
	firstJobQuest = 1404,
	secondJobQuest = 1421,
	secondJobTests = { 1422, 1423 },
	thirdJobQuest = 1441,
	thirdJobInstructor = 2020011,
	dualBlade = true,
})
