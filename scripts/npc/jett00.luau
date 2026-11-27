--!strict
-- Researcher Zet (9390010), Spaceship Crash Site and Spaceship Entrance: talk only
local alienVisitors = require("lib/alien_visitors")

npc:sayNext("What is that distorted area near the spaceship? Every reading I take from it comes back different.")
npc:sayOk(`I think you can help us. Talk to #b#p{alienVisitors.npc.bing}##k, he is the one sending parties through the crack.`)
