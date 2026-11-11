--!strict
-- The Great Blacksmith (53236), start script, Kyrin (1090000)
local jett = require("lib/jett")

if user.job ~= jett.job.jett1 or user.level < jett.secondJobLevel then
	return
end
jett.offerGreatBlacksmith(npc, user, quest)
