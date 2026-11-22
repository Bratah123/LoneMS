--!strict
-- Monster Park, Watchman's Tower: stages 954020000 to 954020500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("watchmans_tower")
event.partyQuest = monsterPark.partyQuest("watchmans_tower")
return event
