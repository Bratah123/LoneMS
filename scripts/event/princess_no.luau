--!strict
local princessNo = require("lib/princess_no")

local event = princessNo.boss:event(princessNo.mode.expedition)
event.partyQuest = princessNo.partyQuest
event.grantSkills = { [1] = 80011083, [2] = 80011084, [3] = 80011087, [4] = 80011086, [5] = 80011085 }
event.grantSkillsQuest = princessNo.quest.willOfTheFivePlanets
return event
