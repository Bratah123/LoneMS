--!strict
-- Shared ids and flows of the explorer job advancement, 1st to 4th job
local island = require("lib/maple_island")

local advancement = {}

local beginner = 0
-- CharacterStat sub_job of an explorer that is neither a Dual Blade nor a Cannoneer
local explorerSubJob = 0
-- CharacterStat sub_job of a Dual Blade, is_dual_job_born 0x5B1520
advancement.dualBladeSubJob = 1
-- CharacterStat sub_job of a Cannoneer, Quest.wz subJobFlags 4
advancement.cannoneerSubJob = 2
-- CharacterStat sub_job of a Jett, MakeNewCharacter's race 17
advancement.jettSubJob = 10
-- Henesys, Here I Come! (2683): Kyrin sends a new Jett to Athena Pierce, who ends it
advancement.jettHenesysQuest = 2683
advancement.jettHenesysGuide = 1012100
-- Lady Syl, who trains a Dual Blade up to Blade Specialist in the Secret Garden
advancement.dualBladeInstructor = 1056000
-- Blade Specialist, the Dual Blade job that takes the Chiefs of El Nath quest 1441
advancement.dualBladeThirdJobStart = 432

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

-- The Quest.wz lvmin of the 2nd job talk quests (1410, 1418, ...)
advancement.secondJobLevel = 30
-- Level 60 is the Quest.wz start demand of the Chiefs of El Nath quests
advancement.thirdJobLevel = 60
-- The Quest.wz lvmin of The Pinnacle of Strength quests (1450-1458)
advancement.fourthJobLevel = 100

export type FirstJobPath = {
	name: string,
	instructor: string,
	field: number,
}

-- The explorer paths in QR 1406 order (1 to 5) and their instructors
advancement.firstJobPaths = {
	{ name = "Warrior", instructor = "Dances with Balrog", field = 102000003 },
	{ name = "Magician", instructor = "Grendel the Really Old", field = 101000003 },
	{ name = "Bowman", instructor = "Athena Pierce", field = 100000201 },
	{ name = "Thief", instructor = "the Dark Lord", field = 103000003 },
	{ name = "Pirate", instructor = "Kyrin", field = 120000101 },
} :: { FirstJobPath }

export type FirstJob = {
	-- The QR 1406 path, nil for a class with a line of its own
	path: number?,
	-- The class name of a job with no path
	name: string?,
	job: number,
	stat: string?,
	gifts: { [number]: number },
	room: string,
	-- Skill id to the level (and master level) the advancement teaches
	skills: { [number]: number }?,
	-- The instructor's pages before the question, and the question
	offer: { string }?,
	accept: string?,
	-- The instructor's pages after the job change
	farewell: { string }?,
}

-- The Quest.wz 1st job quests: the QR 1406 path, the job, the AP stat and the gift
advancement.firstJobs = {
	[1401] = { path = 1, job = 100, gifts = { [1302182] = 1 }, room = "Equip inventory" },
	[1402] = { path = 2, job = 200, stat = "int", gifts = { [1372043] = 1 }, room = "Equip inventory" },
	[1403] = {
		path = 3,
		job = 300,
		stat = "dex",
		gifts = { [1452051] = 1, [2060000] = 500, [2061000] = 500 },
		room = "Equip and Use inventories",
	},
	[1404] = {
		path = 4,
		job = 400,
		stat = "luk",
		gifts = { [1472061] = 1, [1332063] = 1, [2070015] = 3000 },
		room = "Equip and Use inventories",
	},
	[1405] = {
		path = 5,
		job = 500,
		stat = "dex",
		gifts = { [1482000] = 1, [1492000] = 1, [2330000] = 500 },
		room = "Equip and Use inventories",
	},
	-- The Act is empty: Kyrin gives the Novice Cannon, the Brown Rocky set and Master of Swimming
	[2570] = {
		name = "Cannoneer",
		job = 501,
		stat = "str",
		gifts = { [1532000] = 1, [1002610] = 1, [1052095] = 1 },
		room = "Equip inventory",
		skills = { [109] = 1 },
		offer = {
			"Good to see you. So...you're the one that helped Cutter return. I saw you were hurt when you first arrived...are you okay now? You must be made of stern stuff. No wonder Cutter regards you so highly. My name is Kyrin. I'm captain of the Nautilus, as well as the Job Instructor for Pirates.",
			"Cutter told you that he wants you to become a #bCannoneer#k, right? I agree with him, but I'm worried that your heart might not be in it. Maybe if you knew more about the pirates, you would be more interested. Let me tell you a little about us.",
			"I brought the pirates together to start working against the Black Mage, the great evil that threatens all of Maple World. Turns out the hero business is more profitable than looting and pillaging!",
			"If you become a Pirate, you can help investigate the Black Mage's plots, and assist in the defense of Maple World. Keep in mind that I won't make you do anything...I'm primarily a Job Instructor, and just guide the pirates in a general sense.",
			"But, I know you would help us fight the Black Mage. You have that gleam in your eye that all heroes do. Anyway, I've said my piece.",
		},
		accept = "Now, it's all up to you. Do you wish to join the pirates? I would be quite pleased if you became a Cannoneer.",
		farewell = {
			"Now you're one of us. Take a look at your skills and make yourself into a real Pirate.",
			"Skills alone do not make you a great pirate. You have to distribute your stats like a pirate, too! If you're hoping to become a Cannoneer, invest heavily in STR so you can hold that heavy cannon of yours. And if you just have no idea, use the #bauto-distribute#k option. Simple, and effective.",
			"Now, there is one last thing that you need to remember. More than anything else, you need to keep your HP up. If you fall in battle, you'll lose some of your EXP. And I'm SURE you don't want that, right?",
			"Well, that's it! I have taught you everything you need to know. I also gave you a #bNovice Cannon#k and some clothes, so make good use of them. Now, go forth, grow stronger, and kick around the Black Mage's minions, if you get the chance!",
		},
	},
} :: { [number]: FirstJob }

local function firstJobName(first: FirstJob): string
	local path = first.path
	if path == nil then
		return first.name or "Explorer"
	end
	return advancement.firstJobPaths[path].name
end

local function sayPages(npc: Npc, pages: { string }, last: boolean)
	for index, page in pages do
		if index == #pages and last then
			npc:sayOk(page)
		elseif index == 1 then
			npc:sayNext(page)
		else
			npc:sayNextPrev(page)
		end
	end
end

export type FirstJobDialog = {
	offer: string,
	otherPaths: string,
	farewell: (path: FirstJobPath) -> string,
}

-- Start script of a 1st job quest: accepting warps to the instructor, refusing rewrites QR 1406
function advancement.startFirstJob(npc: Npc, user: User, quest: Quest, dialog: FirstJobDialog)
	local first = advancement.firstJobs[quest.id]
	local firstPath = first.path :: number
	if npc:askAccept(dialog.offer) then
		if quest:start() then
			user:warp(advancement.firstJobPaths[firstPath].field)
		end
		npc:sayOk("You cannot begin this path right now.")
		return
	end
	local choices: { number } = {}
	local names: { string } = {}
	for choice, path in advancement.firstJobPaths do
		if choice ~= firstPath then
			table.insert(choices, choice)
			table.insert(names, path.name)
		end
	end
	local choice = choices[npc:askMenu(dialog.otherPaths, names) + 1]
	local path = advancement.firstJobPaths[choice]
	npc:sayNext(dialog.farewell(path))
	user:quest(island.quest.jobChoice):setRecord(tostring(choice))
	user:warp(path.field)
end

local function askFirstJob(npc: Npc, first: FirstJob, name: string): boolean
	local offer = first.offer
	if offer == nil then
		return npc:askYesNo(`So you want to become a {name}?`)
	end
	sayPages(npc, offer, false)
	return npc:askAccept(first.accept or `Do you wish to become a {name}?`)
end

-- End script of a 1st job quest. An instructor also starts it, or repairs a Beginner it completed
function advancement.finishFirstJob(npc: Npc, user: User, quest: Quest): boolean
	local first = advancement.firstJobs[quest.id]
	local name = firstJobName(first)
	if user.job ~= beginner then
		npc:sayOk("You have already chosen your path.")
		return false
	end
	if not askFirstJob(npc, first, name) then
		npc:sayOk("Come back when you have made up your mind.")
		return false
	end
	if not user:canExchange(first.gifts) then
		npc:sayOk(`Make room in your {first.room} first. I have something for you.`)
		return false
	end
	if quest.state == island.kNotStarted then
		local path = first.path
		local choice = user:quest(island.quest.jobChoice)
		if path ~= nil and choice.record ~= tostring(path) then
			choice:setRecord(tostring(path))
		end
		if not quest:start() then
			npc:sayOk("You cannot begin your training right now.")
			return false
		end
	end
	if quest.state == island.kStarted and not quest:complete() then
		return false
	end
	user:setJob(first.job)
	if first.stat ~= nil then
		user:resetAp(first.stat)
	end
	user:exchange(first.gifts)
	local skills = first.skills
	if skills ~= nil then
		for skill, level in skills do
			user:teachSkill(skill, level, level)
		end
	end
	local farewell = first.farewell
	if farewell ~= nil then
		sayPages(npc, farewell, true)
	else
		npc:sayOk(`You are now a #b{name}#k. Train hard, and come back to me when you are stronger.`)
	end
	return true
end

-- A 1st job instructor for a Beginner, with no quest bulb needed
function advancement.firstJobInstructor(npc: Npc, user: User, questId: number)
	local first = advancement.firstJobs[questId]
	local name = firstJobName(first)
	local quest = user:quest(questId)
	if quest.state == island.kNotStarted then
		if user.subJob ~= explorerSubJob then
			npc:sayOk(`Your path lies elsewhere. I only train Explorers who wish to become a {name}.`)
			return
		end
		if user.level < island.kJobAdvancementLevel then
			npc:sayOk(`You wish to become a {name}? Come back when you reach level #b{island.kJobAdvancementLevel}#k.`)
			return
		end
	end
	advancement.finishFirstJob(npc, user, quest)
end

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

-- A quest the bulb would start and end with no script: the instructor does both
function advancement.completeTalkQuest(user: User, questId: number, npcId: number)
	local quest = user:quest(questId)
	if quest.state == island.kCompleted then
		return
	end
	if quest.state == island.kNotStarted then
		quest:forceStart(npcId)
	end
	quest:forceComplete(npcId)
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
		return
	end
	npc:sayOk("You cannot begin this test right now.")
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

-- A priest in Leafre without the bulb: ends The Pinnacle of Strength, then runs A True Explorer
function advancement.fourthJobPriest(npc: Npc, user: User, priestQuest: number, testQuest: number)
	local test = advancement.fourthJobTests[testQuest]
	if table.find(test.jobs, user.job) and user.level >= advancement.fourthJobLevel then
		local quest = user:quest(testQuest)
		if quest.state == island.kNotStarted then
			advancement.completeTalkQuest(user, priestQuest, npc.id)
			advancement.startFourthJobTest(npc, quest)
			return
		end
		if quest.state == island.kStarted and user:hasItem(test.pentagon) and user:hasItem(test.star) then
			advancement.finishFourthJobTest(npc, user, quest)
			return
		end
	end
	advancement.offerForest(npc, user, testQuest)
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
	npc:sayOk("You cannot begin this test right now.")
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

export type CannoneerLine = {
	firstJobQuest: number,
	secondJobQuest: number,
	secondJobTests: { number },
}

export type InstructorLine = {
	greeting: string,
	firstJobQuest: number,
	secondJobQuest: number,
	secondJobTests: { number },
	thirdJobQuest: number,
	thirdJobInstructor: number,
	-- The thief line: a Blade Specialist takes its Chiefs of El Nath quest here too
	dualBlade: boolean?,
	-- The pirate line: the Cannoneer's own 1st and 2nd job quests
	cannoneer: CannoneerLine?,
	-- The pirate line: Kyrin's Jett flow, from lib/jett
	jett: ((npc: Npc, user: User, greeting: string) -> ())?,
}

local function offerSecondJobTests(npc: Npc, user: User, greeting: string, talkQuest: number, tests: { number })
	if user.level < advancement.secondJobLevel then
		npc:sayOk(`{greeting} Come back when you reach level #b{advancement.secondJobLevel}#k.`)
		return
	end
	advancement.completeTalkQuest(user, talkQuest, npc.id)
	if #tests == 1 then
		advancement.startSecondJobTest(npc, user, user:quest(tests[1]))
		return
	end
	local names: { string } = {}
	for _, id in tests do
		table.insert(names, advancement.secondJobTests[id].name)
	end
	local choice = npc:askMenu("You have grown strong enough for your 2nd job advancement. Which path will you walk?", names)
	advancement.startSecondJobTest(npc, user, user:quest(tests[choice + 1]))
end

-- Finishes the class's 2nd job talk quest and starts the test the user picks
function advancement.offerSecondJob(npc: Npc, user: User, line: InstructorLine)
	offerSecondJobTests(npc, user, line.greeting, line.secondJobQuest, line.secondJobTests)
end

-- Starts the class's Chiefs of El Nath quest and applies its transferField
function advancement.sendToThirdJobInstructor(npc: Npc, user: User, line: InstructorLine)
	local chief = line.thirdJobInstructor
	if user.level < advancement.thirdJobLevel then
		npc:sayOk(line.greeting)
		return
	end
	local quest = user:quest(line.thirdJobQuest)
	if quest.state == island.kCompleted then
		npc:sayOk(`#b#p{chief}##k at the Chief's Residence in El Nath will guide you to your 3rd job.`)
		return
	end
	npc:sayNext(`You have grown strong. #b#p{chief}##k at the Chief's Residence in El Nath can make you stronger still.`)
	if not npc:askYesNo("Shall I send you to the Chief's Residence?") then
		npc:sayOk("Come back when you are ready.")
		return
	end
	if quest.state == island.kNotStarted and not quest:forceStart(npc.id) then
		npc:sayOk("You cannot begin this journey right now.")
		return
	end
	user:warp(advancement.field.chiefsResidence)
end

-- A Dual Blade is never offered an explorer job quest: Lady Syl trains it until Blade Specialist
function advancement.dualBladeAtInstructor(npc: Npc, user: User, line: InstructorLine)
	if user.job == advancement.dualBladeThirdJobStart and line.dualBlade == true then
		advancement.sendToThirdJobInstructor(npc, user, line)
		return
	end
	if user.job < advancement.dualBladeThirdJobStart then
		npc:sayOk(`{line.greeting} But your training is in the hands of #b#p{advancement.dualBladeInstructor}##k in the Secret Garden.`)
		return
	end
	npc:sayOk(line.greeting)
end

-- A Cannoneer: the 2570 end after the Coco Island tutorial, then 1427 / 1428 and the 3rd job hand-off
function advancement.cannoneerAtInstructor(npc: Npc, user: User, line: InstructorLine, cannoneer: CannoneerLine)
	if user.job == beginner then
		local quest = user:quest(cannoneer.firstJobQuest)
		if quest.state == island.kNotStarted then
			npc:sayOk(`{line.greeting} Cutter is still waiting for help on Coco Island. Once you're off that island, he'll send you to me.`)
			return
		end
		advancement.finishFirstJob(npc, user, quest)
		return
	end
	if advancement.activeSecondJobTest(user) ~= nil then
		advancement.secondJobInstructor(npc, user, line.greeting)
		return
	end
	if user.job == advancement.firstJobs[cannoneer.firstJobQuest].job then
		offerSecondJobTests(npc, user, line.greeting, cannoneer.secondJobQuest, cannoneer.secondJobTests)
		return
	end
	for _, id in cannoneer.secondJobTests do
		if user.job == advancement.secondJobTests[id].nextJob then
			advancement.sendToThirdJobInstructor(npc, user, line)
			return
		end
	end
	npc:sayOk(line.greeting)
end

-- Jett 508 and 570-572, is_jett_job
function advancement.isJettJob(job: number): boolean
	return job == 508 or (job >= 570 and job <= 572)
end

-- A Jett is never offered an explorer job quest: Kyrin and Thunderhammer train it, Athena ends 2683
function advancement.jettAtInstructor(npc: Npc, user: User, line: InstructorLine)
	local jett = line.jett
	if jett ~= nil then
		jett(npc, user, line.greeting)
		return
	end
	local henesys = user:quest(advancement.jettHenesysQuest)
	if npc.id == advancement.jettHenesysGuide and henesys.state == island.kStarted then
		npc:sayNext("Hello, #h0#. I've heard a lot about you from Kyrin. My name is Athena Pierce, and I am the Bowman Instructor here in Henesys. Nice to meet you.")
		if henesys:complete() then
			npc:sayOk("I can assure you Henesys is one of the safest towns in Maple World. This would be a good place to stay until you find your feet again.\r\n\r\nLeave through the portal on the right and let Camila guide you through Henesys. Good luck on your journey.")
		end
		return
	end
	npc:sayOk(line.greeting)
end

-- An explorer instructor that moves every stage of its class along without the bulb
function advancement.jobInstructor(npc: Npc, user: User, line: InstructorLine)
	if user.subJob == advancement.dualBladeSubJob then
		advancement.dualBladeAtInstructor(npc, user, line)
		return
	end
	if user.subJob == advancement.jettSubJob or advancement.isJettJob(user.job) then
		advancement.jettAtInstructor(npc, user, line)
		return
	end
	local cannoneer = line.cannoneer
	if user.subJob == advancement.cannoneerSubJob and cannoneer ~= nil then
		advancement.cannoneerAtInstructor(npc, user, line, cannoneer)
		return
	end
	if user.job == beginner then
		advancement.firstJobInstructor(npc, user, line.firstJobQuest)
		return
	end
	if advancement.activeSecondJobTest(user) ~= nil then
		advancement.secondJobInstructor(npc, user, line.greeting)
		return
	end
	if user.job == advancement.firstJobs[line.firstJobQuest].job then
		advancement.offerSecondJob(npc, user, line)
		return
	end
	for _, id in line.secondJobTests do
		if user.job == advancement.secondJobTests[id].nextJob then
			advancement.sendToThirdJobInstructor(npc, user, line)
			return
		end
	end
	npc:sayOk(line.greeting)
end

function advancement.hasThirdJobQuest(user: User): boolean
	for _, id in advancement.thirdJobQuests do
		if user:questState(id) == 1 then
			return true
		end
	end
	return false
end

export type ThirdJobPath = {
	quest: number,
	job: number,
	nextJob: number,
	name: string,
}

export type FourthJobIntro = {
	quest: number,
	priest: number,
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

-- Starts The Pinnacle of Strength of a 3rd job and names the priest who ends it
function advancement.sendToPriest(npc: Npc, user: User, fourthJob: FourthJobIntro)
	local quest = user:quest(fourthJob.quest)
	if quest.state == island.kNotStarted then
		quest:forceStart(npc.id)
	end
	npc:sayOk(`You have reached the pinnacle of strength. Find #b#p{fourthJob.priest}##k in the Forest of the Priest in #bLeafre#k, and your 4th job advancement awaits.`)
end

-- A 3rd job instructor at the Chief's Residence. Finishes the class's Chiefs
-- of El Nath quest, then starts or ends the quest of the user's own job
function advancement.thirdJobInstructor(npc: Npc, user: User, className: string, chiefQuest: number, paths: { ThirdJobPath }, fourthJob: FourthJobIntro?)
	local path: ThirdJobPath? = nil
	for _, candidate in paths do
		if user.job == candidate.nextJob then
			if fourthJob ~= nil and user.level >= advancement.fourthJobLevel then
				advancement.sendToPriest(npc, user, fourthJob)
				return
			end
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
	advancement.completeTalkQuest(user, chiefQuest, npc.id)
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
