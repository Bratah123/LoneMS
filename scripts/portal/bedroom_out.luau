--!strict
-- Bedroom (912060500) out00 (up key): the way to Kyrin, open from Job Advancement to Cannoneer (2570) on
local cannoneer = require("lib/cannoneer")

if user:questState(cannoneer.quest.jobAdvancement) == cannoneer.kNotStarted then
	user:speaker(cannoneer.npc.engineerCutter):sayOk("Hey, where do you think you're going? We're not done talking yet!")
	return
end
user:warp(cannoneer.field.navigationRoom, cannoneer.navigationRoomPortal)
