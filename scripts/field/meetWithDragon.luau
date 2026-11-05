--!strict
-- Video : Tutorial 0 (900090100): Evan meets the dream Dragon, then the client returns to 900010200
local evan = require("lib/evan")

-- The input lock of the scene, as GMS releases it
local unlockMs = 6000

evan.playScene(user, evan.genderedScene(user, "meetWithDragon"), unlockMs)
