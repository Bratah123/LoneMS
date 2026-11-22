--!strict
-- Monster Park Extreme, Hunting House: the one stage of 951000220
local monsterPark = require("lib/monster_park")

local event = monsterPark.extremeEvent("hunting_house")
event.partyQuest = monsterPark.extremePartyQuest("hunting_house")
return event
