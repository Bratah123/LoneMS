--!strict
-- Alternate Edelstein Park (931050120), every entry: Mastema's copy for 23214, or its twin for 23218
local demon = require("lib/demon")

local copyX, copyY = 987, -14

local questId = demon.sparringQuest(user)
local copy = if questId == demon.quest.sparringTwin then demon.mob.mastemaTwin else demon.mob.mastema
local spar = user:quest(questId)
if spar.state ~= demon.kStarted or spar:canComplete() or field:mobCount(copy) > 0 then
	return
end
field:spawnMobs(copy, copyX, copyY)
