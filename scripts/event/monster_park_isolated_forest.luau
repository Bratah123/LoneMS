--!strict
-- Monster Park, Dangerously Isolated Forest: stages 953080000 to 953080500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("isolated_forest")
event.partyQuest = monsterPark.partyQuest("isolated_forest")
return event
