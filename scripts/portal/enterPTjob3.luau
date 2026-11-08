--!strict
-- Ariant Treasure Vault Entrance (915010100), portal in00: into the vault once the Dust Dwarves (9001046) are gone
local advancement = require("lib/phantom_advancement")
local phantom = require("lib/phantom")

local lowdown = phantom.quest.theLowdown
local ready = phantom.isStarted(user, lowdown) or phantom.isCompleted(user, lowdown)
advancement.openVaultDoor(user, advancement.vaults.ariant, phantom.mob.dustDwarf, "Get rid of the Dust Dwarves first.", ready)
