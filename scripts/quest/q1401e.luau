--!strict
-- Warriors of Perion (1401), end script, Dances with Balrog (1022000). Makes a
-- Beginner a Warrior and gives the Beginner Warrior's Sword
local beginner = 0
local warrior = 100
local sword = 1302182

if user.job ~= beginner then
	npc:sayOk("You have already chosen your path.")
	return
end
if not npc:askYesNo("So you want to become a Warrior?") then
	npc:sayOk("Come back when you have made up your mind.")
	return
end
if not user:canHold(sword) then
	npc:sayOk("Make room in your Equip inventory first. I have something for you.")
	return
end
if not quest:complete() then
	return
end
user:setJob(warrior)
user:gainItem(sword)
npc:sayOk("You are now a #bWarrior#k. Train hard, and come back to me when you are stronger.")
