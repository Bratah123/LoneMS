--!strict
-- Pedro (2020013), 3rd job Pirate instructor at the Chief's Residence
local advancement = require("lib/job_advancement")

advancement.thirdJobInstructor(npc, user, "Pirate", 1444, {
	{ quest = 1445, job = 510, nextJob = 511, name = "Marauder" },
	{ quest = 1446, job = 520, nextJob = 521, name = "Outlaw" },
	{ quest = 1448, job = 530, nextJob = 531, name = "Cannon Trooper" },
}, { quest = 1458, priest = 2081500 })
