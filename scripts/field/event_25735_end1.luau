--!strict
-- Somewhere Near Pantheon (940000030): a priest walks by, then 25736
local pantheon = require("lib/kaiser_pantheon")

local player = { playerSpeaks = true }
-- On the floor (y 29) east of the arrival point
local priestX, priestY = 1300, 29

if user.instanceId == pantheon.kSharedInstance then
	user:warp(field.forcedReturn)
end
local report = user:quest(pantheon.quest.reportToCartalion)
if report.state == pantheon.kNotStarted and report:canStart() then
	local priest = pantheon.sceneNpc(field, pantheon.npc.nefariousPriest, priestX, priestY)
	local me = user:speaker(0)
	me:sayNext("Hey... Who is that? He looks just like one of them.", player)
	pantheon.offer(me, report)
	field:removeNpc(priest)
end
user:warp(pantheon.field.pantheon)
