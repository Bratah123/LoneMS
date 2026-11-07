--!strict
-- Path of Time (220050300): Mastema waits at the Crack in Time for a Demon Slayer on True Awakening
local demon = require("lib/demon")

if demon.isSlayer(user) and demon.isStarted(user, demon.awakeningQuest(user)) then
	demon.showMastema(user, demon.npc.mastemaTimeGap)
end
