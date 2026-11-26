--!strict
-- Hidden Stage Hilla vs Magnus (940023000), every entry: a user in the shared copy goes back to Stormfront
local dimensionInvasion = require("lib/dimension_invasion")

if user.instanceId == dimensionInvasion.kSharedInstance then
	user:message(dimensionInvasion.line.notInRun)
	user:warp(dimensionInvasion.field.lobby)
end
