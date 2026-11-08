--!strict
-- West Pantheon Plains (400020100), mid01: West Sanctum
local pantheon = require("lib/kaiser_pantheon")

local westSanctum = pantheon.quest.westSanctum
if user:questState(westSanctum) == pantheon.kStarted and not pantheon.isDone(user, westSanctum) then
	pantheon.enterInstance(user, westSanctum)
end
user:warp(pantheon.field.westSanctum, "east00")
