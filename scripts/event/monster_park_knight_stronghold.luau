--!strict
-- Monster Park, Knight Stronghold: stages 954050000 to 954050500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("knight_stronghold")
event.partyQuest = monsterPark.partyQuest("knight_stronghold")
return event
