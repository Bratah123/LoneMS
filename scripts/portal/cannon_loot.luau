--!strict
-- Coco Island Beach (3000300) cannon_loot (pt 9): how to pick up the Starfish's drops, while Stranded 1 (2564) runs
local cannoneer = require("lib/cannoneer")

if cannoneer.isStarted(user, cannoneer.quest.stranded1) then
	cannoneer.showHint(user, cannoneer.hint.loot)
end
