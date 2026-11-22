--!strict
-- Monster Park Extreme, Secret Laboratory: the one stage of 951000240
local monsterPark = require("lib/monster_park")

local event = monsterPark.extremeEvent("secret_laboratory")
event.partyQuest = monsterPark.extremePartyQuest("secret_laboratory")
return event
