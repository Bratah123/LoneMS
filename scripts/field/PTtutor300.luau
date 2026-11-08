--!strict
-- Knights' Chamber (915000300): the guards on every floor, Ghostwalk and Chump Change on their keys, the tutorial pages
local phantom = require("lib/phantom")
local tutorial = require("lib/phantom_tutorial")

if not phantom.isNewPhantom(user) then
	return
end
phantom.enterSolo(user, field.id, phantom.event.tutorial)
phantom.setStage(user, field.id)
user:screenEffect(phantom.effect.knightsChamber)
tutorial.spawnGuards(field)
phantom.bindTutorialKeys(user)
if phantom.firstTime(user, "chamberPages") then
	local guide = user:speaker(phantom.npc.gastonAirship)
	for _, page in phantom.tutorialImages do
		guide:sayImage(page)
	end
end
