--!strict
-- White Knight (1432), end script, Tylus (2020008). The Black Charm from the
-- clone in the Dimensional World makes a Page a White Knight
local advancement = require("lib/job_advancement")

local page = 120
local whiteKnight = 121
local charm = advancement.item.blackCharm
local medal = advancement.item.veteranMedal

if user.job ~= page then
	npc:sayOk("Only a Page can become a White Knight.")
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
user:setJob(whiteKnight)
user:gainItem(medal)
npc:sayOk("From now on, you are a #bWhite Knight#k. Your elements are yours to master.")
