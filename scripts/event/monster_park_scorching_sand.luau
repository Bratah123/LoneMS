--!strict
-- Monster Park, Scorching Sand Desert: stages 952050000 to 952050500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("scorching_sand")
event.partyQuest = monsterPark.partyQuest("scorching_sand")
return event
