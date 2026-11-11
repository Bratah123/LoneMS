--!strict
-- Suspicious Letter (53249), end script, Bart (1094000)
local jett = require("lib/jett")

if user.job ~= jett.job.jett3 or user.level < jett.fourthJobLevel then
	return
end
jett.finishSuspiciousLetter(npc, user, quest)
