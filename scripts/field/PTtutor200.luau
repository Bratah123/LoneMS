--!strict
-- Outside (915000200): the airship's outer deck above Ereve
local phantom = require("lib/phantom")

local me = phantom.me

if not phantom.isNewPhantom(user) then
	return
end
phantom.enterSolo(user, field.id, phantom.event.tutorial)
phantom.setStage(user, field.id)
phantom.sceneOnce(user, "outside", {
	me("Ereve, right below my feet. Not a single cloud between me and the Empress's garden."),
	me("The drop into the Knights' Chamber is at the far end of the deck. Mind the edge, Phantom."),
})
