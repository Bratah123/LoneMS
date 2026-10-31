--!strict
-- Tylus (2020008), 3rd job Warrior instructor at the Chief's Residence
local advancement = require("lib/job_advancement")

advancement.thirdJobInstructor(npc, user, "Warrior", 1430, {
	{ quest = 1431, job = 110, nextJob = 111, name = "Crusader" },
	{ quest = 1432, job = 120, nextJob = 121, name = "White Knight" },
	{ quest = 1433, job = 130, nextJob = 131, name = "Berserker" },
})
