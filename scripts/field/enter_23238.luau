--!strict
-- Training Room Storage (931050200), every entry: the Black Wing Spy waits for the Demon on 23238
local demon = require("lib/demon")

-- On the Map.wz foothold of the Hangar floor, away from the deck_enterance portal
local spyX, spyY = 400, 0

local spy = user:quest(demon.quest.blackWingSpy)
if spy.state ~= demon.kStarted or spy:canComplete() or field:mobCount(demon.mob.blackWingSpy) > 0 then
	return
end
field:spawnMobs(demon.mob.blackWingSpy, spyX, spyY)
user:message("You sense dark energy. The Black Wing Spy is hiding here!")
