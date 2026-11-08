--!strict
-- Ereve (915000400): the Phantom in a knight's uniform, late for the assembly
local phantom = require("lib/phantom")

local me = phantom.me

if not phantom.isNewPhantom(user) then
	return
end
phantom.enterSolo(user, field.id, phantom.event.tutorial)
phantom.setStage(user, field.id)
phantom.sceneOnce(user, "ereve", {
	me("(Ereve. Still a garden after all these years.)"),
	me("(No time for sightseeing, I'm late! The Grand Pavilion is just ahead.)"),
})
