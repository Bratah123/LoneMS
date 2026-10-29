--!strict
-- Hidden Street: On the Sangri-La (4000033), the captain's cabin
-- Quest 32214 needs Mano (9300815) here, and Map.wz has no life for it
local island = require("lib/maple_island")

local mano = 9300815

if user:questState(island.quest.readyToSail) == island.kStarted and field:mobCount(mano) == 0 then
	field:spawnMobs(mano, -152, 150)
end