--!strict
-- Monster Park, Mossy Tree Forest: stages 953030000 to 953030500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("mossy_tree")
event.partyQuest = monsterPark.partyQuest("mossy_tree")
return event
