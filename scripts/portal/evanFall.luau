--!strict
-- Lush Forest (900020100), portals scr00-scr14: the crash scene, which returns to the Lost Forest Entrance
local evan = require("lib/evan")

if not evan.isStarted(user, evan.quest.rescuingThePiglet) then
	user:warp(evan.field.farmCenter)
end
user:warp(evan.field.crashScene)
