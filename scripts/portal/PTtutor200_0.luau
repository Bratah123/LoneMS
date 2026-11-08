--!strict
-- Outside (915000200), portal out00: the jump into Ereve's Knights' Chamber during A Proper Introduction (25000)
local phantom = require("lib/phantom")

local me = phantom.me

if user:questState(phantom.quest.properIntroduction) == phantom.kNotStarted then
	user:message("I should hear Gaston out before I jump.")
	return
end
phantom.scene(user, { me("Curtain up. Here we go!") })
user:warp(phantom.field.knightsChamber, phantom.portal.knightsChamberTop)
