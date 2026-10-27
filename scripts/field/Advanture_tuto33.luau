--!strict
-- Hidden Street: On the Sangri-La (4000033), the captain's cabin
-- Quest 32214 needs Mano (9300815) here. Map.wz has no life for it, and
-- scripts cannot spawn mobs yet
local island = require("lib/maple_island")

if user:questState(island.quest.readyToSail) == island.kStarted then
	log(`{user.name} entered the cabin for 32214, but Mano cannot be spawned yet`)
end
