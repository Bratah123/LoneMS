--!strict
-- Monster Park Extreme, Forbidden Time: the one stage of 951000270
local monsterPark = require("lib/monster_park")

local event = monsterPark.extremeEvent("forbidden_time")
event.partyQuest = monsterPark.extremePartyQuest("forbidden_time")
return event
