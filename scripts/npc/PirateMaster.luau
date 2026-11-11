--!strict
-- Kyrin (1090000), The Nautilus
local advancement = require("lib/job_advancement")
local jett = require("lib/jett")

advancement.jobInstructor(npc, user, {
	greeting = "Train hard. A Pirate's courage is earned.",
	firstJobQuest = 1405,
	secondJobQuest = 1424,
	secondJobTests = { 1425, 1426 },
	thirdJobQuest = 1444,
	thirdJobInstructor = 2020013,
	cannoneer = {
		firstJobQuest = 2570,
		secondJobQuest = 1427,
		secondJobTests = { 1428 },
	},
	jett = jett.atKyrin,
})
