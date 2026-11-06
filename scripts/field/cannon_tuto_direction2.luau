--!strict
-- Rocket Land (912060400): the crash landing on the Nautilus, then Scene out02 moves the client to the Bedroom
local cannoneer = require("lib/cannoneer")

cannoneer.beginStill(user)
user:fieldSound("cannonshooter/bang")
user:showReservedEffect(cannoneer.scene("Scene01"))
if not user:showReservedEffect(cannoneer.scene("out02")) then
	cannoneer.skipTo(user, cannoneer.field.bedroom)
end
