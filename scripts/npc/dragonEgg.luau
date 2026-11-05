--!strict
-- Dragon Nest (1013002), Lost Forest (900020220): Evan touches the egg, then the getDragonEgg scene
local evan = require("lib/evan")

npc:sayNext("#b(There is a nest in the middle of the fog. Inside lies a large, warm egg...)#k", { playerSpeaks = true })
npc:sayNextPrev("#b(As you reach out to touch the egg, everything goes white...)#k", { playerSpeaks = true })
user:warp(evan.field.getDragonEggScene)
