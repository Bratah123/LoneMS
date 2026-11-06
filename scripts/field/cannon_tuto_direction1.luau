--!strict
-- Rocket Launch (912060300): the flight in the cannon ball, then Scene out01 moves the client to Rocket Land
local cannoneer = require("lib/cannoneer")

-- How long each speech balloon over the flying user stays up
local balloonMs = 9000
local balloonGapMs = 1500

cannoneer.beginStill(user)
user:fieldSound("cannonshooter/flying")
for index = 0, 2 do
	if index > 0 then
		user:delay(balloonGapMs)
	end
	user:showDirectionEffect(cannoneer.effect(`balloon/{index}`), balloonMs, 0, 0)
end
cannoneer.face(user, 4)
if not user:showReservedEffect(cannoneer.scene("out01")) then
	cannoneer.skipTo(user, cannoneer.field.rocketLand)
end
