--!strict
-- Monster Park Extreme, Deep Inside the Mossy Tree Forest: the one stage of 951000250
local monsterPark = require("lib/monster_park")

local event = monsterPark.extremeEvent("mossy_tree")
event.partyQuest = monsterPark.extremePartyQuest("mossy_tree")
return event
