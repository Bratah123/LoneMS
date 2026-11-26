--!strict
-- Dimension Invasion run fields (940021000-940024000), out00: leave the run for Stormfront
local dimensionInvasion = require("lib/dimension_invasion")

if user.partyQuest == nil then
	user:warp(dimensionInvasion.field.lobby)
	return
end
user:leaveInstance()
