--!strict
-- Steep Hill (240010300), portal newpirate: the core Burke hid for Power Up (53253), then Burke's farewell
local jett = require("lib/jett")

local powerUp = user:quest(jett.quest.powerUp)
if powerUp.state ~= jett.kStarted or user.job ~= jett.job.jett3 or user.level < jett.fourthJobLevel then
	return
end
if powerUp:getEx(jett.coreFoundKey) ~= jett.recordDone then
	powerUp:setEx(jett.coreFoundKey, jett.recordDone)
	user:message("You found the core Burke hid among the rocks.")
end
user:openNpc(jett.npc.burke)
