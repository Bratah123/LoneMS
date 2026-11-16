--!strict
-- Middle of the Strait (914050000) onUserEnter: the Riena Skiff is mounted by the field itself
local shade = require("lib/shade")

local boat = user:quest(shade.quest.boat)
if shade.isAdvanced(user) and boat.state == shade.kStarted and boat:getEx(shade.clear) ~= shade.clear then
	user:message("Sail to the island at the end of the strait. Steer clear of the floating boards!")
end
