--!strict
-- Monster Park Extreme, Witch's Snowfield: the one stage of 951000200
local monsterPark = require("lib/monster_park")

local event = monsterPark.extremeEvent("witch_snowfield")
event.partyQuest = monsterPark.extremePartyQuest("witch_snowfield")
return event
