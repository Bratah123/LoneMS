--!strict
-- Node 0 of 940000100: the sanctum is ransacked, then 25744
local direction = require("lib/direction")
local pantheon = require("lib/kaiser_pantheon")

local player = { playerSpeaks = true, noEsc = true }

user:forcedInput("none")
local westSanctum = user:quest(pantheon.quest.westSanctum)
local me = user:speaker(0)
if westSanctum.state == pantheon.kStarted then
	me:sayNext("#m400020000# has already been ransacked! I've been tricked!", player)
	pantheon.recordClear(user, westSanctum.id)
	pantheon.finish(me, user:quest(westSanctum.id), true)
end
local stolenRelic = user:quest(pantheon.quest.stolenRelic)
local accepted = stolenRelic.state == pantheon.kNotStarted and stolenRelic:canStart() and pantheon.offer(me, stolenRelic, true)
direction.finish(user)
if accepted then
	pantheon.enterInstance(user, stolenRelic.id)
end
user:warp(pantheon.field.westSanctumRansacked)
