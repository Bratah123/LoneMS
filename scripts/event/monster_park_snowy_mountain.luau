--!strict
-- Monster Park, Snowy Mountain Area: stages 952020000 to 952020500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("snowy_mountain")
event.partyQuest = monsterPark.partyQuest("snowy_mountain")
return event
