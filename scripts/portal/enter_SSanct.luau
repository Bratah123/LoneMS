--!strict
-- South Pantheon Plains (400030100), mid00: South Sanctum
local pantheon = require("lib/kaiser_pantheon")

local duty = pantheon.quest.southSanctumDuty
if user:questState(duty) == pantheon.kStarted and not pantheon.isDone(user, duty) then
	pantheon.enterInstance(user, duty)
end
user:warp(pantheon.field.southSanctum, "east00")
