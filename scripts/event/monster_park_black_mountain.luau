--!strict
-- Monster Park, Black Mountain Hill: stages 953000000 to 953000500 and the vault
local monsterPark = require("lib/monster_park")

local event = monsterPark.event("black_mountain")
event.partyQuest = monsterPark.partyQuest("black_mountain")
return event
