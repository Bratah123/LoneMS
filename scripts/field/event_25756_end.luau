--!strict
-- South Pantheon Border (940000170), end of 25756: Magnus appears
local pantheon = require("lib/kaiser_pantheon")

local player = { playerSpeaks = true }
-- On the floor (y 29) east of the arrival point
local magnusX, magnusY = 2300, 29

if user.instanceId == pantheon.kSharedInstance then
	user:warp(field.forcedReturn)
end
local counterattack = user:quest(pantheon.quest.counterattack)
if counterattack.state == pantheon.kStarted and pantheon.recordClear(user, counterattack.id) then
	local magnus = pantheon.sceneNpc(field, pantheon.npc.magnus, magnusX, magnusY, true)
	local me = user:speaker(0)
	me:sayNext("Wait... Is that Magnus?! He came to Pantheon himself!", player)
	me:sayNext("And that sword...it has to be the Kaiserium.", player)
	me:sayOk("Ugh... Even under the Protective Shield, he is too strong. I have to get back to #b#p3000000##k.", player)
	field:removeNpc(magnus)
end
user:warp(pantheon.field.pantheon)
