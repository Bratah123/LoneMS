--!strict
-- Monster Park Extreme fields (951000200-951000270), portal out00: back to the lobby
local monsterPark = require("lib/monster_park")

if user.instanceId ~= 0 then
	user:leaveInstance()
end
user:warp(monsterPark.field.lobby)
