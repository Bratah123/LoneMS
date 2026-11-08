--!strict
-- Leafre Treasure Vault Entrance (915010200): An Expensive Acquisition (25121), the Guardioso (9001047)
local advancement = require("lib/phantom_advancement")
local phantom = require("lib/phantom")

local me = phantom.me

if not advancement.enterEntrance(user, field.id, advancement.vaults.leafre) then
	return
end
if advancement.spawnGuard(user, phantom.quest.expensiveAcquisition, phantom.mob.guardioso, phantom.guardiosoX) then
	phantom.sceneOnce(user, "guardioso", {
		me("(The Guardioso! It was supposed to last a thousand years, and it still works. Of course it does.)"),
	})
end
