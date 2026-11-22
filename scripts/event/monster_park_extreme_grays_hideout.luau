--!strict
-- Monster Park Extreme, Gray's Hideout: the one stage of 951000230
local monsterPark = require("lib/monster_park")

local event = monsterPark.extremeEvent("grays_hideout")
event.partyQuest = monsterPark.extremePartyQuest("grays_hideout")
return event
