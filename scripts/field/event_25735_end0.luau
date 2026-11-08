--!strict
-- Pantheon Vacant Lot (940000020), end of 25735: the priests escape
local pantheon = require("lib/kaiser_pantheon")

local player = { playerSpeaks = true }

if user.instanceId == pantheon.kSharedInstance then
	user:warp(field.forcedReturn)
end
local evilAuras = user:quest(pantheon.quest.evilAuras)
if evilAuras.state == pantheon.kStarted and pantheon.recordClear(user, evilAuras.id) then
	local me = user:speaker(0)
	me:sayNext("They got away... That evil aura came from the Nefarious Priests. They must be after the East Sanctum Relic.", player)
	pantheon.finish(me, evilAuras)
end
user:warp(pantheon.field.nearPantheon)
