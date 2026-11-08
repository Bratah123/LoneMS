--!strict
-- Knights' Chamber (915000300), portal sec00: the bottom floor, past the guards
local phantom = require("lib/phantom")

local me = phantom.me

if not phantom.isNewPhantom(user) then
	return
end
phantom.sceneOnce(user, "chamberFloor", {
	me("(Past every last guard, and not a hair out of place. I still have it.)"),
	me("(The way to the Grand Pavilion is through that door on the far side. Someone is standing watch in front of it, though.)"),
})
