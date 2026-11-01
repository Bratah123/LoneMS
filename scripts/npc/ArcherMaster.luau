--!strict
-- Athena Pierce (1012100), Bowman Instructional School
local advancement = require("lib/job_advancement")

advancement.jobInstructor(npc, user, {
	greeting = "Train hard. A Bowman's aim is earned.",
	firstJobQuest = 1403,
	secondJobQuest = 1418,
	secondJobTests = { 1419, 1420 },
	thirdJobQuest = 1438,
	thirdJobInstructor = 2020010,
})
