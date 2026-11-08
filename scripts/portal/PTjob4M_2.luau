--!strict
-- Leafre Treasure Vault Entrance (915010200), portal in00: into the vault during The Empress and the Thief (25122)
local advancement = require("lib/phantom_advancement")
local phantom = require("lib/phantom")

local acquisition = phantom.quest.expensiveAcquisition
local empress = phantom.quest.empressAndThief
if advancement.spawnGuard(user, acquisition, phantom.mob.guardioso, phantom.guardiosoX) then
	user:message("Defeat the Guardioso first.")
	return
end
if phantom.isStarted(user, acquisition) and phantom.isKilled(user, acquisition) then
	user:message(`Complete "{user:quest(acquisition).name}" in the quest window, then accept "{user:quest(empress).name}".`)
	return
end
local ready = phantom.isStarted(user, empress) or phantom.isCompleted(user, empress)
advancement.openVaultDoor(user, advancement.vaults.leafre, phantom.mob.guardioso, "Defeat the Guardioso first.", ready)
