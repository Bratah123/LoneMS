--!strict
-- Monster Park, Dead Tree Forest: stages 954010000 to 954010500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("dead_tree")
event.partyQuest = monsterPark.partyQuest("dead_tree")
return event
