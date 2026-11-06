--!strict
-- Node 2 of the ship (3000000), at the stern past Balrog: node 1 always warps first, so this only catches a missed node 1
local cannoneer = require("lib/cannoneer")

if not cannoneer.isTutorialBeginner(user) then
	return
end
cannoneer.skipTo(user, cannoneer.field.monkeyDirection)
