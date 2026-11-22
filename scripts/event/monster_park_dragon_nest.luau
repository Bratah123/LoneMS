--!strict
-- Monster Park, Dragon Nest: stages 954030000 to 954030500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("dragon_nest")
event.partyQuest = monsterPark.partyQuest("dragon_nest")
return event
