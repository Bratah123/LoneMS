--!strict
-- Dragon Master 1st Job Advancement (22100), auto start script, Mir (1013000): job 2001 -> 2200
local evan = require("lib/evan")

if evan.advance(npc, user, quest) then
	evan.tutorialImage(user, "s32", 14, true)
end
