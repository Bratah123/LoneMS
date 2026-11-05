--!strict
-- Video : Job Advancement (900090103): Evan takes the Dragon Egg, then the client returns to 900020110
local evan = require("lib/evan")

-- Effect.wz Direction4.img getDragonEgg: its field transfer starts at 6500 ms
local unlockMs = 6500

evan.playScene(user, evan.genderedScene(user, "getDragonEgg"), unlockMs)
