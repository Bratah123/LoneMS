--!strict
-- Monster Park, Silent Sea: stages 952030000 to 952030500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("silent_sea")
event.partyQuest = monsterPark.partyQuest("silent_sea")
return event
