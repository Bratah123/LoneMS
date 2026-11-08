--!strict
-- Ariant Treasure Vault (915010101): the notes of the Ariant days
local phantom = require("lib/phantom")

local me = phantom.me

if not phantom.isStarted(user, phantom.quest.theLowdown) then
	return
end
phantom.sceneOnce(user, "ariantVault", {
	me("(The treasure chest in the back. That's where I kept my notes on the Ariant days.)"),
})
