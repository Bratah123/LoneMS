--!strict
-- Shared ids of the explorer 2nd, 3rd and 4th job advancement

local advancement = {}

advancement.item = {
	blackCharm = 4031059,
	darkMarble = 4031013,
	heroicPentagon = 4031343,
	heroicStar = 4031344,
	veteranMedal = 1142109,
}

advancement.field = {
	chiefsResidence = 211000001,
	dimensionEntrance = 910540000,
	leafre = 240000000,
	manonsForest = 240020401,
	griffeysForest = 240020101,
	warriorTestSite = 910230000,
}

advancement.job = {
	warrior = 100,
}

-- The Quest.wz 1411-1413 end demand
advancement.darkMarbleCount = 30

-- The warrior 2nd job quests, Fighter, Page and Spearman
advancement.warriorSecondJobQuests = { 1411, 1412, 1413 }

advancement.mob = {
	manon = 8180000,
	griffey = 8180001,
}

-- The quest whose end demand is the Heroic Pentagon and the Heroic Star
advancement.fourthJobQuest = 1451

-- The Quest.wz 3rd job quests whose end demand is the Black Charm
advancement.thirdJobQuests = { 1431, 1432, 1433, 1435, 1436, 1437, 1439, 1440, 1442, 1443, 1445, 1446, 1447, 1448 }

-- The Dimensional World of each explorer branch (job / 100), 910540100-910540500
function advancement.dimensionField(job: number): number?
	local branch = job // 100
	if branch < 1 or branch > 5 then
		return nil
	end
	return advancement.field.dimensionEntrance + branch * 100
end

function advancement.hasWarriorSecondJobQuest(user: User): boolean
	for _, id in advancement.warriorSecondJobQuests do
		if user:questState(id) == 1 then
			return true
		end
	end
	return false
end

-- Start script of a warrior 2nd job quest: accepting warps to the test site
function advancement.startWarriorTest(npc: Npc, user: User, quest: Quest, name: string, weapons: string)
	local marble = advancement.item.darkMarble
	local count = advancement.darkMarbleCount
	npc:sayNext(`You wish to become a #b{name}#k? A {name} fights with {weapons}.`)
	npc:sayNextPrev(`First you must pass my test. I will send you to a special place where you will defeat #bSkeledogs#k and bring me #b{count} #t{marble}#s#k.`)
	if not npc:askYesNo("Are you ready to face the test?") then
		npc:sayOk("Come back when you are ready.")
		return
	end
	if quest:start() then
		user:warp(advancement.field.warriorTestSite)
	end
end

-- End script of a warrior 2nd job quest: the Dark Marbles buy the job
function advancement.finishWarriorTest(npc: Npc, user: User, quest: Quest, name: string, job: number)
	local marble = advancement.item.darkMarble
	local count = advancement.darkMarbleCount
	if user.job ~= advancement.job.warrior then
		npc:sayOk("You have already chosen your path.")
		return
	end
	if not user:hasItem(marble, count) then
		npc:sayOk(`Bring me #b{count} #t{marble}#s#k. I will be waiting.`)
		return
	end
	npc:sayNext(`You have passed my test. I shall mold your body into a #b{name}#k.`)
	if not quest:complete() then
		return
	end
	user:removeItem(marble, count)
	user:setJob(job)
	npc:sayOk(`You are now a #b{name}#k. Train hard, and find me again when you are stronger.`)
end

function advancement.hasThirdJobQuest(user: User): boolean
	for _, id in advancement.thirdJobQuests do
		if user:questState(id) == 1 then
			return true
		end
	end
	return false
end

return advancement
