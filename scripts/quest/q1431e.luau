--!strict
-- Crusader (1431), end script, Tylus (2020008). The Black Charm from the clone
-- in the Dimensional World makes a Fighter a Crusader
local advancement = require("lib/job_advancement")

local fighter = 110
local crusader = 111
local charm = advancement.item.blackCharm
local medal = advancement.item.veteranMedal

if user.job ~= fighter then
	npc:sayOk("Only a Fighter can become a Crusader.")
	return
end
if not user:hasItem(charm) then
	npc:sayOk(`You do not have the #b#t{charm}##k yet. Touch the Holy Stone, defeat the enemy in the other dimension and bring it to me.`)
	return
end
npc:sayNext("So you defeated the shadow of your old master. You have proven that you are strong enough for Ossyria.")
if not user:canHold(medal) then
	npc:sayOk("Make room in your Equip inventory first. I have something for you.")
	return
end
if not quest:complete() then
	return
end
user:removeItem(charm)
user:setJob(crusader)
user:gainItem(medal)
npc:sayOk("From now on, you are a #bCrusader#k. Your blade is yours to master.")
