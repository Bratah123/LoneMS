--!strict
-- Monster Park, Sky Forest Training Center: stages 953040000 to 953040500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("sky_forest")
event.partyQuest = monsterPark.partyQuest("sky_forest")
return event
