--!strict
-- Monster Park, Otherworld Battleground: stages 953070000 to 953070500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("otherworld")
event.partyQuest = monsterPark.partyQuest("otherworld")
return event
