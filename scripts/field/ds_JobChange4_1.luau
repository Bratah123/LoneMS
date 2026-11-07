--!strict
-- Temple of the past 2 (927000110), every entry: the commander speaks, then his true form
local demon = require("lib/demon")

local npcX, npcY = 377, 69
local formX, formY = 524, 69

local awakening = user:quest(demon.awakeningQuest(user))
local form = if awakening.id == demon.quest.trueAwakeningTwin then demon.mob.pastSelf2Twin else demon.mob.pastSelf2
if awakening.state ~= demon.kStarted or awakening:canComplete() or field:mobCount(form) > 0 then
	return
end
demon.spawnNpc(field, demon.npc.pastSelf, npcX, npcY)
local pastSelf = user:speaker(demon.npc.pastSelf)
pastSelf:sayNext("Who are you? You look like me...but weaker. Much weaker.", { noEsc = true })
pastSelf:sayNextPrev("I am you, from the future. I have come to take back the power I lost.", { noEsc = true, playerSpeaks = true })
pastSelf:sayNextPrev("Then take it, if you can. I will not hold back.", { noEsc = true })
demon.removeNpc(field, demon.npc.pastSelf)
field:spawnMobs(form, formX, formY)
