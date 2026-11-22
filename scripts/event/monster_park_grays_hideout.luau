--!strict
-- Monster Park, Gray's Hideout: stages 953010000 to 953010500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("grays_hideout")
event.partyQuest = monsterPark.partyQuest("grays_hideout")
return event
