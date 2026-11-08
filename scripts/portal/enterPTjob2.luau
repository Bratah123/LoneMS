--!strict
-- Orbis Treasure Vault Entrance (915010000), portal in00: into the vault once the Lock (9001045) is broken
local advancement = require("lib/phantom_advancement")
local phantom = require("lib/phantom")

local raven = phantom.quest.thatsSoRaven
if advancement.spawnGuard(user, raven, phantom.mob.lock, phantom.lockX) then
	user:message("My own lock holds the door shut. I'll just hit it really hard with this stick!")
	return
end
local ready = phantom.isCompleted(user, raven) or (phantom.isStarted(user, raven) and phantom.isKilled(user, raven))
advancement.openVaultDoor(user, advancement.vaults.orbis, phantom.mob.lock, "Remove the lock first.", ready)
