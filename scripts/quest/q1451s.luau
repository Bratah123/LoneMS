--!strict
-- A True Explorer (1451), start script, Harmonia (2081100)
local advancement = require("lib/job_advancement")

local pentagon = advancement.item.heroicPentagon
local star = advancement.item.heroicStar

npc:sayNext("You have reached the pinnacle of strength. But a true Explorer is also a hero, and a hero must prove it.")
if not npc:askAccept(`Defeat #bManon#k and #bGriffey#k and bring me #b#t{pentagon}##k and #b#t{star}##k. Will you take the test?`) then
	npc:sayOk("Come back when you are ready.")
	return
end
if quest:start() then
	npc:sayOk("I will be waiting for you here.")
end
