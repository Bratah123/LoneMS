--!strict
-- Monster Park, Secret Pirate Hideout: stages 953060000 to 953060500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("pirate_hideout")
event.partyQuest = monsterPark.partyQuest("pirate_hideout")
return event
