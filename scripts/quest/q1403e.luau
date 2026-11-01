--!strict
-- Bowmen of Henesys (1403), end script, Athena Pierce (1012100). Makes a
-- Beginner an Archer, moves the AP into DEX and gives the bow and arrows
local advancement = require("lib/job_advancement")

advancement.finishFirstJob(npc, user, quest)
