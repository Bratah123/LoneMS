--!strict
-- Monster Park Extreme, Altar of Darkness: the one stage of 951000210
local monsterPark = require("lib/monster_park")

local event = monsterPark.extremeEvent("altar_of_darkness")
event.partyQuest = monsterPark.extremePartyQuest("altar_of_darkness")
return event
