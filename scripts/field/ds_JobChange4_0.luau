--!strict
-- Temple of the past 1 (927000100), every entry: the commander's first form, by the twin record
local demon = require("lib/demon")

local formX, formY = 524, 69

local awakening = user:quest(demon.awakeningQuest(user))
local form = if awakening.id == demon.quest.trueAwakeningTwin then demon.mob.pastSelf1Twin else demon.mob.pastSelf1
if awakening.state ~= demon.kStarted or awakening:canComplete() or field:mobCount(form) > 0 then
	return
end
user:message("Your past self appears. Defeat him to remember your forgotten skills!")
field:spawnMobs(form, formX, formY)
