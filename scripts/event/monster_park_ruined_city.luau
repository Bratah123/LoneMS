--!strict
-- Monster Park, Ruined City: stages 954000000 to 954000500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("ruined_city")
event.partyQuest = monsterPark.partyQuest("ruined_city")
return event
