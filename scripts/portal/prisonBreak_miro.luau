--!strict
-- Dark Tower 1-6 (921160300-921160350), portals miro0-miro3: the run decides where each maze door leads
local escape = require("lib/escape")

local run = user.partyQuest
local door = escape.doorOf(portal.name)
if run == nil or door == nil then
	return
end
run:signal("door", user.fieldId, door)
