--!strict
-- Enhancing the Core (53237), start script, Thunderhammer (9270091)
local jett = require("lib/jett")

if user.job ~= jett.job.jett1 or user.level < jett.secondJobLevel or not jett.isCompleted(user, jett.quest.greatBlacksmith) then
	return
end
jett.offerBlueOre(npc, user, quest)
