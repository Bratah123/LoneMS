--!strict
-- Shared ids of the explorer 2nd, 3rd and 4th job advancement

local advancement = {}

advancement.item = {
	blackCharm = 4031059,
	darkMarble = 4031013,
	veteranMedal = 1142109,
}

advancement.field = {
	chiefsResidence = 211000001,
	dimensionEntrance = 910540000,
	leafre = 240000000,
	manonsForest = 240020401,
	griffeysForest = 240020101,
	holyGround = 211040401,
}

-- The Quest.wz 1411-1413 end demand
advancement.darkMarbleCount = 30

-- The test site of each 1st job, 501 is the Cannoneer path
advancement.secondJobSites = {
	[100] = { field = 910230000, mob = "Skeledog" },
	[200] = { field = 910140000, mob = "Zombie Lupin" },
	[300] = { field = 910070000, mob = "Stone Golem" },
	[400] = { field = 910370000, mob = "Swamp Monster" },
	[500] = { field = 912040000, mob = "OctoPirate" },
	[501] = { field = 912040000, mob = "OctoPirate" },
}

-- The Quest.wz 2nd job quests: their start job and the job they grant
advancement.secondJobTests = {
	[1411] = { job = 100, nextJob = 110, name = "Fighter", weapons = "#bSwords#k and #bAxes#k" },
	[1412] = { job = 100, nextJob = 120, name = "Page", weapons = "#bSwords#k and #bBlunt Weapons#k" },
	[1413] = { job = 100, nextJob = 130, name = "Spearman", weapons = "#bSpears#k and #bPolearms#k" },
	[1415] = { job = 200, nextJob = 210, name = "Wizard (Fire, Poison)", weapons = "#bfire and poison magic#k" },
	[1416] = { job = 200, nextJob = 220, name = "Wizard (Ice, Lightning)", weapons = "#bice and lightning magic#k" },
	[1417] = { job = 200, nextJob = 230, name = "Cleric", weapons = "#bholy magic#k" },
	[1419] = { job = 300, nextJob = 310, name = "Hunter", weapons = "#bBows#k" },
	[1420] = { job = 300, nextJob = 320, name = "Crossbowman", weapons = "#bCrossbows#k" },
	[1422] = { job = 400, nextJob = 410, name = "Assassin", weapons = "#bClaws#k and #bThrowing Stars#k" },
	[1423] = { job = 400, nextJob = 420, name = "Bandit", weapons = "#bDaggers#k" },
	[1425] = { job = 500, nextJob = 510, name = "Brawler", weapons = "#bKnuckles#k" },
	[1426] = { job = 500, nextJob = 520, name = "Gunslinger", weapons = "#bGuns#k" },
	[1428] = { job = 501, nextJob = 530, name = "Cannoneer", weapons = "#bHand Cannons#k" },
}

advancement.mob = {
	manon = 8180000,
	griffey = 8180001,
}

-- A True Explorer of each branch: the Quest.wz end demand and start jobs
advancement.fourthJobTests = {
	[1451] = { pentagon = 4031343, star = 4031344, jobs = { 111, 121, 131 } },
	[1453] = { pentagon = 4031511, star = 4031512, jobs = { 211, 221, 231 } },
	[1455] = { pentagon = 4031514, star = 4031515, jobs = { 311, 321 } },
	[1457] = { pentagon = 4031517, star = 4031518, jobs = { 411, 421, 433 } },
	[1459] = { pentagon = 4031860, star = 4031861, jobs = { 511, 521, 531 } },
}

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

function advancement.hasFourthJobQuest(user: User): boolean
	for id in advancement.fourthJobTests do
		if user:questState(id) == 1 then
			return true
		end
	end
	return false
end

-- Instructor script: sends the user and its party into a guardian's forest
function advancement.offerForest(npc: Npc, user: User, questId: number)
	if user:questState(questId) ~= 1 then
		npc:sayOk("The heroes of Maple World gather here, in Leafre.")
		return
	end
	local choice = npc:askMenuText("Which guardian will you face?\r\n#L0##bManon#k in Manon's Forest#l\r\n#L1##bGriffey#k in Griffey's Forest#l")
	local target = if choice == 0 then advancement.field.manonsForest else advancement.field.griffeysForest
	user:createInstance("fourth_job", target, true)
end

-- Start script of A True Explorer
function advancement.startFourthJobTest(npc: Npc, quest: Quest)
	local test = advancement.fourthJobTests[quest.id]
	npc:sayNext("You have reached the pinnacle of strength. But a true Explorer is also a hero, and a hero must prove it.")
	if not npc:askAccept(`Defeat #bManon#k and #bGriffey#k and bring me #b#t{test.pentagon}##k and #b#t{test.star}##k. Will you take the test?`) then
		npc:sayOk("Come back when you are ready.")
		return
	end
	if quest:start() then
		npc:sayOk("I will be waiting for you here.")
	end
end

-- End script of A True Explorer: the two tokens buy the 4th job
function advancement.finishFourthJobTest(npc: Npc, user: User, quest: Quest)
	local test = advancement.fourthJobTests[quest.id]
	if not table.find(test.jobs, user.job) then
		npc:sayOk("You have already chosen your path.")
		return
	end
	if not user:hasItem(test.pentagon) or not user:hasItem(test.star) then
		npc:sayOk(`Bring me #b#t{test.pentagon}##k and #b#t{test.star}##k. Manon and Griffey guard them.`)
		return
	end
	npc:sayNext("You have returned with the tokens of heroism. I will take them, and grant you the powers of your 4th job.")
	if not quest:complete() then
		return
	end
	user:removeItem(test.pentagon)
	user:removeItem(test.star)
	user:setJob(user.job + 1)
	npc:sayOk("You are a true Explorer now. Maple World is waiting for its hero.")
end

-- Portal into a guardian's forest: private during the test, else the open field
function advancement.enterForest(user: User, field: number)
	if advancement.hasFourthJobQuest(user) then
		user:createInstance("fourth_job", field, true)
	else
		user:warp(field, "out00")
	end
end

function advancement.activeSecondJobTest(user: User): number?
	for id, test in advancement.secondJobTests do
		if test.job == user.job and user:questState(id) == 1 then
			return id
		end
	end
	return nil
end

-- Start script of a 2nd job quest: accepting warps to the test site
function advancement.startSecondJobTest(npc: Npc, user: User, quest: Quest)
	local test = advancement.secondJobTests[quest.id]
	local site = advancement.secondJobSites[test.job]
	local marble = advancement.item.darkMarble
	local count = advancement.darkMarbleCount
	npc:sayNext(`You wish to become a #b{test.name}#k? A {test.name} fights with {test.weapons}.`)
	npc:sayNextPrev(`First you must pass my test. I will send you to a special place where you will defeat #b{site.mob}s#k and bring me #b{count} #t{marble}#s#k.`)
	if not npc:askYesNo("Are you ready to face the test?") then
		npc:sayOk("Come back when you are ready.")
		return
	end
	if quest:start() then
		user:warp(site.field)
	end
end

-- End script of a 2nd job quest: the Dark Marbles buy the job
function advancement.finishSecondJobTest(npc: Npc, user: User, quest: Quest)
	local test = advancement.secondJobTests[quest.id]
	local marble = advancement.item.darkMarble
	local count = advancement.darkMarbleCount
	if user.job ~= test.job then
		npc:sayOk("You have already chosen your path.")
		return
	end
	if not user:hasItem(marble, count) then
		npc:sayOk(`Bring me #b{count} #t{marble}#s#k. I will be waiting.`)
		return
	end
	npc:sayNext(`You have passed my test. I shall mold your body into a #b{test.name}#k.`)
	if not quest:complete() then
		return
	end
	user:removeItem(marble, count)
	user:setJob(test.nextJob)
	npc:sayOk(`You are now a #b{test.name}#k. Train hard, and find me again when you are stronger.`)
end

-- A job instructor: sends a user mid test back, the site is a one-way trip out
function advancement.secondJobInstructor(npc: Npc, user: User, greeting: string)
	local marble = advancement.item.darkMarble
	local count = advancement.darkMarbleCount
	local id = advancement.activeSecondJobTest(user)
	if id == nil then
		npc:sayOk(greeting)
		return
	end
	if user:hasItem(marble, count) then
		npc:sayOk(`You have your #b#t{marble}#s#k. Finish your quest with me from the quest window.`)
		return
	end
	if npc:askYesNo(`You still need #b{count} #t{marble}#s#k and you have {user:itemCount(marble)}. Shall I send you back to the test site?`) then
		user:warp(advancement.secondJobSites[user.job].field)
	end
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
