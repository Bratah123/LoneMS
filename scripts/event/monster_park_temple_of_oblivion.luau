--!strict
-- Monster Park, Temple of Oblivion: stages 954040000 to 954040500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("temple_of_oblivion")
event.partyQuest = monsterPark.partyQuest("temple_of_oblivion")
return event
