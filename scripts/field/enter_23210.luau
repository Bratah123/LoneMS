--!strict
-- Nearby Edelstein Park Fountain (931050100), every entry: the Strange Monster of 23210 by the fountain
local demon = require("lib/demon")

local monsterX, monsterY = 640, -14

local beast = user:quest(demon.quest.strangeBeast)
if beast.state ~= demon.kStarted or beast:canComplete() or field:mobCount(demon.mob.strangeMonster) > 0 then
	return
end
field:spawnMobs(demon.mob.strangeMonster, monsterX, monsterY)
