--!strict
-- Tracking Down the Sender (53251), start script, Eurek the Alchemist (2040050)
local jett = require("lib/jett")

if user.job ~= jett.job.jett3 or user.level < jett.fourthJobLevel or not jett.isCompleted(user, jett.quest.suspiciousLetter) then
	return
end
jett.offerTrackingSender(npc, user, quest)
