--!strict
-- Monkey Direction (912060100): the monkey finds the user in the sea, then Scene out00 moves the client to Shallow Beach
local cannoneer = require("lib/cannoneer")

cannoneer.beginStill(user)
user:showReservedEffect(cannoneer.scene("Scene00"))
if not user:showReservedEffect(cannoneer.scene("out00")) then
	cannoneer.skipTo(user, cannoneer.field.shallowBeach)
end
