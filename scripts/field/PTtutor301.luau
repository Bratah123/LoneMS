--!strict
-- Knights' Chamber (915000301): the chamber again in the borrowed uniform, on the way back from Ereve
local phantom = require("lib/phantom")
local tutorial = require("lib/phantom_tutorial")

if not phantom.isNewPhantom(user) then
	return
end
phantom.enterSolo(user, field.id, phantom.event.tutorial)
phantom.setStage(user, field.id)
tutorial.spawnGuards(field)
phantom.bindTutorialKeys(user)
