--!strict
-- Monster Park, Forbidden Time: stages 953050000 to 953050500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("forbidden_time")
event.partyQuest = monsterPark.partyQuest("forbidden_time")
return event
