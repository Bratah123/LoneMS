--!strict
-- Arec (2020011), 3rd job Thief instructor at the Chief's Residence
local advancement = require("lib/job_advancement")

advancement.thirdJobInstructor(npc, user, "Thief", 1441, {
	{ quest = 1442, job = 410, nextJob = 411, name = "Hermit" },
	{ quest = 1443, job = 420, nextJob = 421, name = "Chief Bandit" },
	{ quest = 1447, job = 432, nextJob = 433, name = "Blade Lord" },
}, { quest = 1456, priest = 2081400 })
