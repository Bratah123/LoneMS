--!strict
-- Levian (2230206) in the Northern Barracks pays the Hekaton battle reward
local hekaton = require("lib/hekaton")

local result, count = hekaton.claim(user)
hekaton.sayClaim(npc, result, count)
