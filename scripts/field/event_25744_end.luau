--!strict
-- Near West Sanctum (940000090), end of 25744: no relic on them
local pantheon = require("lib/kaiser_pantheon")

local player = { playerSpeaks = true }

if user.instanceId == pantheon.kSharedInstance then
	user:warp(field.forcedReturn)
end
local stolenRelic = user:quest(pantheon.quest.stolenRelic)
if stolenRelic.state == pantheon.kStarted and pantheon.recordClear(user, stolenRelic.id) then
	local me = user:speaker(0)
	me:sayNext("I caught up to the Nefarious Priests, but they didn't have the relic! What now?", player)
	me:sayOk("I'd better tell #b#p3000000##k about this.", player)
end
user:warp(pantheon.field.pantheon)
