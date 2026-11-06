--!strict
-- Coco Island Beach (3000300) cannon_attack (pt 9, by the entrance): how to attack, while Stranded 1 (2564) runs
local cannoneer = require("lib/cannoneer")

if cannoneer.isStarted(user, cannoneer.quest.stranded1) then
	cannoneer.showHint(user, cannoneer.hint.attack)
end
