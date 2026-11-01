--!strict
-- Rene (2020010), 3rd job Bowman instructor at the Chief's Residence
local advancement = require("lib/job_advancement")

advancement.thirdJobInstructor(npc, user, "Bowman", 1438, {
	{ quest = 1439, job = 310, nextJob = 311, name = "Ranger" },
	{ quest = 1440, job = 320, nextJob = 321, name = "Sniper" },
}, { quest = 1454, priest = 2081300 })
