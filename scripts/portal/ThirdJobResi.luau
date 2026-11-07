--!strict
-- Power Plant Security (310050100), portal in00: a private Power Room while the class's device mission is open
local resistance = require("lib/resistance")

local row = resistance.classOf(user.job)
if row == nil or user.job ~= row.secondJob or not resistance.isStarted(user, row.thirdJobQuest) then
	user:message("The Power Room is sealed. Only those on a Resistance mission would dare to enter.")
	return
end
user:createInstance(resistance.event.thirdJob, resistance.field.thirdJob)
