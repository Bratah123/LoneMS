--!strict
-- Monster Park, Spirit Valley: stages 954060000 to 954060500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("spirit_valley")
event.partyQuest = monsterPark.partyQuest("spirit_valley")
return event
