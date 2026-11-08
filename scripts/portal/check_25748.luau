--!strict
-- Suspicious Hideout Interior 3 (400010503), east00: 25748's room
local pantheon = require("lib/kaiser_pantheon")

local mastermind = pantheon.quest.enemyMastermind
if user:questState(mastermind) == pantheon.kStarted and not pantheon.isDone(user, mastermind) then
	pantheon.enterInstance(user, mastermind)
end
user:warp(pantheon.field.officialsSpace, "west00")
