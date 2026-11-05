--!strict
-- Video : Tutorial 2 (900090102): Evan falls in the Lush Forest, then the client returns to 900020200
local evan = require("lib/evan")

-- The input lock of the scene, as GMS releases it
local unlockMs = 3000

evan.playScene(user, evan.genderedScene(user, "crash"), unlockMs)
