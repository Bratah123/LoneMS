--!strict
-- Near South Sanctum (940000040), exit00: back to South Sanctum
local pantheon = require("lib/kaiser_pantheon")

local player = { playerSpeaks = true }

local duty = pantheon.quest.southSanctumDuty
if user:questState(duty) == pantheon.kStarted and not pantheon.isDone(user, duty) then
	if not user:speaker(0):askYesNo("The Nefarious Priests are still here. Leave anyway?\r\n#b(You can come back through South Sanctum.)#k", player) then
		return
	end
end
user:warp(pantheon.field.southSanctum)
