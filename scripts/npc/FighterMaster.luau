--!strict
-- Dances with Balrog (1022000), Warriors' Sanctuary. Sends a warrior whose 2nd
-- job quest is in progress back to the test site, which is a one-way trip out
local advancement = require("lib/job_advancement")

local marble = advancement.item.darkMarble
local count = advancement.darkMarbleCount

if not advancement.hasWarriorSecondJobQuest(user) then
	npc:sayOk("Train hard. A Warrior's strength is earned.")
	return
end
if user:hasItem(marble, count) then
	npc:sayOk(`You have your #b#t{marble}#s#k. Finish your quest with me from the quest window.`)
	return
end
if npc:askYesNo(`You still need #b{count} #t{marble}#s#k and you have {user:itemCount(marble)}. Shall I send you back to the test site?`) then
	user:warp(advancement.field.warriorTestSite)
end
