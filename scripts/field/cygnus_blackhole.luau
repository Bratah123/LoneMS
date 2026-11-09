--!strict
-- A Dark Place (913031000), every entry: the void and Hawkeye's voice, then QR 20891 and back to the wreck
local cygnus = require("lib/cygnus_advancement")
local direction = require("lib/direction")

-- How long the knight walks into the void before the voice
local walkMs = 2000

local darkPlace = user:quest(cygnus.quest.darkPlace)
if darkPlace.state == cygnus.kStarted and darkPlace.record ~= cygnus.darkPlaceRecord then
	direction.begin(user, { lock = false })
	direction.talk(user, {
		{ player = true, text = "Where am I? I almost caught up with that minion..." },
	})
	user:forcedInput("right")
	user:delay(walkMs)
	user:forcedInput("none")
	direction.talk(user, {
		{ player = true, text = "Is anyone there...?" },
		{ player = true, text = "(That voice... It sounds like Hawkeye!)" },
	})
	direction.finish(user)
	darkPlace:setRecord(cygnus.darkPlaceRecord)
end
user:warp(cygnus.field.wreckedShip, cygnus.portal.wreckedShipHawkeye)
