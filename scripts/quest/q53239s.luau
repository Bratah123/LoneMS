--!strict
-- Cracked Core (53239), start script, Thunderhammer (9270091)
local jett = require("lib/jett")

if user.job ~= jett.job.jett2 or user.level < jett.thirdJobLevel or not jett.isCompleted(user, jett.quest.enhancingBrokenCore) then
	return
end
jett.offerFireOre(npc, user, quest)
