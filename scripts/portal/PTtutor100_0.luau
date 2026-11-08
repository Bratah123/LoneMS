--!strict
-- Waist Deck (915000100), portal out00: down to the airship's outer deck once Gaston gave A Proper Introduction (25000)
local phantom = require("lib/phantom")

if user:questState(phantom.quest.properIntroduction) == phantom.kNotStarted then
	user:message("I should hear Gaston out before I leave the deck.")
	return
end
user:warp(phantom.field.outside, phantom.portal.outsideIn)
