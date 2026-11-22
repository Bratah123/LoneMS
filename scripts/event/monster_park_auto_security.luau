--!strict
-- Monster Park, Auto Security Area: stages 953020000 to 953020500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("auto_security")
event.partyQuest = monsterPark.partyQuest("auto_security")
return event
