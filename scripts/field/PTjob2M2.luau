--!strict
-- Orbis Treasure Vault (915010001): the old documents are somewhere in here
local phantom = require("lib/phantom")

local me = phantom.me

if not phantom.isStarted(user, phantom.quest.thatsSoRaven) then
	return
end
phantom.sceneOnce(user, "orbisVault", {
	me("(Ah, my old vault, just as I left it. My documents should be in that small cabinet.)"),
})
