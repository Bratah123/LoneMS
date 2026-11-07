--!strict
-- Hidden Street: 2nd Job Advancement (931000100-104), every entry: Schiller steps off the airship in a private copy
local resistance = require("lib/resistance")

local row = resistance.classOf(user.job)
if user.instanceId == resistance.kSharedInstance or row == nil or not resistance.isStarted(user, row.secondJobQuest)
	or user:hasItem(row.report)
then
	return
end
if field:findNpc(resistance.npc.schillerAirField) == 0 and field:mobCount(resistance.mob.schiller) == 0 then
	field:spawnNpc(resistance.npc.schillerAirField, resistance.schillerNpcX, resistance.schillerY)
end
