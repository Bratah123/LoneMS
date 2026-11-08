--!strict
-- Ariant Treasure Vault Entrance (915010100): The Lowdown (25111), Dust Dwarves at the vault door
local advancement = require("lib/phantom_advancement")
local phantom = require("lib/phantom")

local me = phantom.me

if not advancement.enterEntrance(user, field.id, advancement.vaults.ariant) then
	return
end
if phantom.isStarted(user, phantom.quest.theLowdown) then
	phantom.sceneOnce(user, "ariantDwarves", {
		me("(Dust Dwarves! In MY vault! No wonder everything smells of dust.)"),
		me("(They'll have to go before I open that door.)"),
	})
end
