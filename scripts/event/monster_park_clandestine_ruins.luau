--!strict
-- Monster Park, Clandestine Ruins: stages 953090000 to 953090500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("clandestine_ruins")
event.partyQuest = monsterPark.partyQuest("clandestine_ruins")
return event
