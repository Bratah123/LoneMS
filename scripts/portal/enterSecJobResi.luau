--!strict
-- Edelstein (310000000), portal in02: a private 2nd job air field while the class's report mission is open
local resistance = require("lib/resistance")

local row = resistance.classOf(user.job)
if row ~= nil and user.job == row.firstJob and resistance.isStarted(user, row.secondJobQuest)
	and not user:hasItem(row.report)
then
	user:createInstance(resistance.event.secondJob, resistance.field.secondJob)
end
user:warp(resistance.field.airField, "out00")
