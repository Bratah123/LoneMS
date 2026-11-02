--!strict
-- Robeira (2020009), 3rd job Magician instructor at the Chief's Residence
local advancement = require("lib/job_advancement")

advancement.thirdJobInstructor(npc, user, "Magician", 1434, {
	{ quest = 1435, job = 210, nextJob = 211, name = "Mage" },
	{ quest = 1436, job = 220, nextJob = 221, name = "Mage" },
	{ quest = 1437, job = 230, nextJob = 231, name = "Priest" },
}, { quest = 1452, priest = 2081200 })
