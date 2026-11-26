--!strict
-- Crimson Sky stages, portals next00 / boss00: the run's declared exit answers first, this only while it is closed
local dragonRider = require("lib/dragon_rider")

if user.partyQuest == nil then
	user:warp(dragonRider.field.dock)
	return
end
user:message("The way on is not open yet. Clear this stage first.")
