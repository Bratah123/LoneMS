--!strict
-- Innerscape (924020020), every entry: the Demon Avenger's Inner Rage for 23221, in the user's own copy
local demon = require("lib/demon")

local rageX, rageY = 245, 95

local storm = user:quest(demon.quest.calmBeforeTheStorm)
if storm.state ~= demon.kStarted or storm:canComplete() then
	return
end
demon.enterSolo(user, field.id, demon.event.innerRage)
if field:mobCount(demon.mob.innerRage) > 0 then
	return
end
field:spawnMobs(demon.mob.innerRage, rageX, rageY)
