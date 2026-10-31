--!strict
-- A True Explorer (1451), end script, Harmonia (2081100). The two tokens make
-- a 3rd job Explorer its 4th job
local advancement = require("lib/job_advancement")

local pentagon = advancement.item.heroicPentagon
local star = advancement.item.heroicStar

-- The 3rd jobs whose 4th job is built
local fourthJobs: { [number]: boolean } = {
	[111] = true, -- Crusader to Hero
	[121] = true, -- White Knight to Paladin
	[131] = true, -- Berserker to Dark Knight
}

if not fourthJobs[user.job] then
	npc:sayOk("Your 4th job is not available yet.")
	return
end
if not user:hasItem(pentagon) or not user:hasItem(star) then
	npc:sayOk(`Bring me #b#t{pentagon}##k and #b#t{star}##k. Manon and Griffey guard them.`)
	return
end
npc:sayNext("You have returned with the tokens of heroism. I will take them, and grant you the powers of your 4th job.")
if not quest:complete() then
	return
end
user:removeItem(pentagon)
user:removeItem(star)
user:setJob(user.job + 1)
npc:sayOk("You are a true Explorer now. Maple World is waiting for its hero.")
