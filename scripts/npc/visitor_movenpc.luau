--!strict
-- Hidden NPC 9390011 beside out00 in the Alien Visitors run fields: whether the way forward is open
local alienVisitors = require("lib/alien_visitors")

local run = alienVisitors.runOf(user)
if run == nil then
	npc:sayOk("The dimensional crack hums quietly.")
	return
end
npc:sayOk(alienVisitors.statusLine(run, user.fieldId))
