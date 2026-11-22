--!strict
-- Monster Park Extreme, Fog-Covered Path: the one stage of 951000260
local monsterPark = require("lib/monster_park")

local event = monsterPark.extremeEvent("fog_path")
event.partyQuest = monsterPark.extremePartyQuest("fog_path")
return event
