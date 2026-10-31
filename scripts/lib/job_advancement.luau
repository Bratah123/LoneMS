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
	holyGround = 211040401,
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

-- Level 60 is the Quest.wz start demand of the Chiefs of El Nath quests
advancement.thirdJobLevel = 60

export type ThirdJobPath = {
	quest: number,
	job: number,
	nextJob: number,
	name: string,
}

-- End script of a 3rd job quest: the Black Charm buys the job
function advancement.finishThirdJob(npc: Npc, user: User, quest: Quest, path: ThirdJobPath)
	local charm = advancement.item.blackCharm
	local medal = advancement.item.veteranMedal
	if user.job ~= path.job then
		npc:sayOk(`You cannot become a #b{path.name}#k.`)
		return
	end
	if not user:hasItem(charm) then
		npc:sayOk(`You do not have the #b#t{charm}##k yet. Touch the Holy Stone, defeat the enemy in the other dimension and bring it to me.`)
		return
	end
	npc:sayNext("So you defeated your own shadow. You have proven that you are strong enough for Ossyria.")
	if not user:canHold(medal) then
		npc:sayOk("Make room in your Equip inventory first. I have something for you.")
		return
	end
	if not quest:complete() then
		return
	end
	user:removeItem(charm)
	user:setJob(path.nextJob)
	user:gainItem(medal)
	npc:sayOk(`From now on, you are a #b{path.name}#k. Train hard.`)
end

-- A 3rd job instructor at the Chief's Residence. Finishes the class's Chiefs
-- of El Nath quest, then starts or ends the quest of the user's own job
function advancement.thirdJobInstructor(npc: Npc, user: User, className: string, chiefQuest: number, paths: { ThirdJobPath })
	local path: ThirdJobPath? = nil
	for _, candidate in paths do
		if user.job == candidate.nextJob then
			npc:sayOk(`You are already a #b{candidate.name}#k. Keep training.`)
			return
		end
		if user.job == candidate.job then
			path = candidate
		end
	end
	if path == nil then
		npc:sayOk(`I only guide #b{className}s#k who have finished their 2nd job advancement.`)
		return
	end
	if user.level < advancement.thirdJobLevel then
		npc:sayOk(`Come back when you reach level #b{advancement.thirdJobLevel}#k.`)
		return
	end
	if user:questState(chiefQuest) ~= 2 then
		local chief = user:quest(chiefQuest)
		if user:questState(chiefQuest) == 0 then
			chief:forceStart(npc.id)
		end
		chief:forceComplete(npc.id)
	end
	local quest = user:quest(path.quest)
	local state = user:questState(path.quest)
	if state == 1 then
		if user:hasItem(advancement.item.blackCharm) then
			advancement.finishThirdJob(npc, user, quest, path)
			return
		end
		if npc:askYesNo("You still need the Black Charm. Shall I send you to the Holy Ground?") then
			user:warp(advancement.field.holyGround)
		end
		return
	end
	npc:sayNext(`You wish to become a #b{path.name}#k? You must touch the Holy Stone at the Holy Ground, enter the other dimension and defeat your own shadow.`)
	if not npc:askYesNo("Are you ready? I will send you to the Holy Ground.") then
		npc:sayOk("Come back when you are ready.")
		return
	end
	if quest:start(npc.id) then
		user:warp(advancement.field.holyGround)
	end
	npc:sayOk("You cannot begin this test right now.")
end

return advancement
