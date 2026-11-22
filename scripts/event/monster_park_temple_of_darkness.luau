--!strict
-- Monster Park, Temple of Darkness: stages 952040000 to 952040500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("temple_of_darkness")
event.partyQuest = monsterPark.partyQuest("temple_of_darkness")
return event
