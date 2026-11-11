--!strict
-- Enhancing the Broken Core (53238), start script, Thunderhammer (9270091): the 2nd job advancement
local jett = require("lib/jett")

if user.job ~= jett.job.jett1 or user.level < jett.secondJobLevel or not jett.isCompleted(user, jett.quest.enhancingCore) then
	return
end
jett.enhanceBrokenCore(npc, user, quest)
