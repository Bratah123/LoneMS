--!strict
-- Orbis Treasure Vault Entrance (915010000): the record of 25100, and the Lock (9001045) of That's So Raven (25101)
local advancement = require("lib/phantom_advancement")
local phantom = require("lib/phantom")

if not advancement.enterEntrance(user, field.id, advancement.vaults.orbis) then
	return
end
advancement.spawnGuard(user, phantom.quest.thatsSoRaven, phantom.mob.lock, phantom.lockX)
