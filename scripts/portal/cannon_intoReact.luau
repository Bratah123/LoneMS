--!strict
-- Coco Island Sea (3000400) cannon_intoReact (pt 9, by the spawn point): breaking the Oak Barrels, while Stranded 2 (2565) runs
local cannoneer = require("lib/cannoneer")

if cannoneer.isStarted(user, cannoneer.quest.stranded2) then
	cannoneer.showHint(user, cannoneer.hint.reactor)
end
