--!strict
-- Dragon (1013001), Dream Forest (900010200): the Pact, then the PromiseDragon scene
local evan = require("lib/evan")

npc:sayNext("You, who are destined to be a Dragon Master... You have finally arrived.")
npc:sayNextPrev("I have waited a long time for the one who would make the Pact with me. Now the Pact is made.")
npc:sayNextPrev("Go, and fulfill your duties as the Dragon Master...")
user:warp(evan.field.promiseDragonScene)
