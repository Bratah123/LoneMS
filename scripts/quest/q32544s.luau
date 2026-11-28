--!strict
-- Hekaton Rewards (32544), start script, auto start while QuestEx 32548 r is 0
local hekaton = require("lib/hekaton")

local result, count = hekaton.claim(user)
-- Forfeited so the light bulb can offer it again after the next win
if quest.state ~= 0 then
	quest:forfeit()
end
hekaton.sayClaim(npc, result, count)
