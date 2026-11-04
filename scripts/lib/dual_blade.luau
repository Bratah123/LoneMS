--!strict
-- The Dual Blade line: the Secret Garden tutorial, the story 2600-2646 and Lady Syl's advancements
local advancement = require("lib/job_advancement")

local dualBlade = {}

dualBlade.kNotStarted = 0
dualBlade.kStarted = 1
dualBlade.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
dualBlade.kSharedInstance = 0
-- The level Quest.wz 2610 asks for, the Rogue job change of 2609
dualBlade.kRogueLevel = 10
-- Mirror of Insight chance of one Opalescent Glass Marble, in percent
dualBlade.kMirrorOfInsightRate = 100

local beginner = 0

dualBlade.job = {
	rogue = 400,
	bladeRecruit = 430,
	bladeAcolyte = 431,
	bladeSpecialist = 432,
	bladeLord = 433,
	bladeMaster = 434,
}

dualBlade.quest = {
	catchUp = 2387,
	embarking = 2600,
	basicTraining3 = 2603,
	calmAndCollected = 2604,
	spyTraining1 = 2606,
	spyTraining2 = 2607,
	spyTraining3 = 2608,
	spyTrainingComplete = 2609,
	nella = 2614,
	helpingJm = 2616,
	helpingDonGiovanni = 2617,
	investigatingThePackage = 2618,
	stealingTheGoods = 2619,
	hutInTheSwamp = 2620,
	jazzBar = 2621,
	greatDualBlade = 2622,
	bladeRecruit = 2623,
	jeppi = 2631,
	tristansSpirit = 2634,
	tristansKeepsake = 2635,
	bladeAcolyte1 = 2637,
	bladeAcolyte2 = 2638,
	truthCannotBeHidden = 2639,
	bladeSpecialist1 = 2641,
	bladeSpecialist2 = 2642,
	difficultDecision = 2643,
	-- 2639's end demand reads this record (infoNumber 2644): "1" after the confrontation
	confrontation = 2644,
	shadowOwl = 2645,
	-- Examine the Hut in the Swamp, JM's quest that reads the trash can (infoex 2878 = check)
	trashCan = 2878,
}

-- Quest.wz 2600-2609 in order, the tutorial the 2387 catch-up completes
dualBlade.tutorialQuests = { 2600, 2601, 2602, 2603, 2604, 2605, 2606, 2607, 2608, 2609 }

dualBlade.field = {
	startingPlace = 103050900,
	trainingGroundEntrance = 103050910,
	backAlley = 103050000,
	secondFloor = 103050100,
	ladySylsRoom = 103050101,
	practicePlaceEntrance = 103050500,
	practicePlace1 = 103050510,
	practicePlace3 = 103050530,
	marbleRoom = 910350000,
	dualWieldDojo = 910350300,
	kerningCity = 103000000,
	pharmacy = 103000002,
	hideout = 103000003,
	pharmacyCopy = 910350200,
	hutCopy = 910350210,
	hideoutCopy = 910350220,
	confrontationHideout = 910350230,
	cloneHideout = 910350240,
	swamp = 103030000,
	swampHut = 103030101,
	giantTree = 101030000,
	jeppisHideout = 910100200,
	gustyPeak = 102020500,
	tristansTomb = 105100101,
	muYoungsStorage = 910510700,
}

dualBlade.npc = {
	ladySyl = 1056000,
	shiba = 1057000,
	ryden = 1057001,
	darkLord = 1052001,
	huey = 1058001,
	athenaPierce = 1012100,
}

dualBlade.item = {
	proofOfTraining = 4033178,
	beginnerThiefsShortSword = 1332063,
	opalescentGlassMarble = 2430071,
	mirrorOfInsight = 4032616,
	championKatara = 1342000,
	darkMarble = 4031013,
	cottonUniform = 1052244,
	owlBelt = 1132021,
	darkLordsDelivery = 4033180,
	lostInTransitBox = 4033181,
	secretDocument = 4033182,
	darkLordsDiary = 4033183,
	tristansKeepsake = 4033188,
	explorerBook = 4460000,
}

dualBlade.mob = {
	playHouse = 9300522,
	oddPlayHouse = 9300521,
	trainingMano = 9300523,
	annoyingStirge = 9300524,
	darkDisciple = 9300526,
	darkLordsClone = 9300528,
	croco = 5130103,
}

-- QR 2644 once Ryden confronted the Dark Lord, the infoex value 2639's end demand reads
dualBlade.confrontationDone = "1"
-- QR 2878 once the trash can was searched, the infoex value 2878's end demand reads
dualBlade.trashCanChecked = "check"

-- The Shadow Owl mount 2645 gives a Blade Master
dualBlade.shadowOwlSkill = 80001137

-- The 2619 end demand
dualBlade.lostInTransitBoxCount = 10

-- What the 2600-2609 acts give and take, so the 2387 catch-up can check room first
local tutorialRewards = {
	[2000013] = 25,
	[2000014] = 25,
	[2000000] = 45,
	[2000003] = 45,
	[4033178] = 1,
}

function dualBlade.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == dualBlade.kStarted
end

-- A field script's private copy: moves the user into its own instance first
function dualBlade.enterSolo(user: User, fieldId: number, event: string)
	if user.instanceId == dualBlade.kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

-- Ryden's offer of Calm and Collected (2604): he is not placed in 103050910, so others speak for him
function dualBlade.offerCalmAndCollected(ryden: Npc, user: User)
	ryden:sayNext("How interesting. New recruit, you didn't even bat an eyelash at Shiba's insults... It was all a setup, you see. We wanted to see how you would react. You did quite well.")
	ryden:sayNextPrev("You have a knack for our Dual Blade ways. #bI recommend you for the special mission!#k")
	ryden:sayNextPrev("I can't tell you what kind of mission it is. That's up to #bLady Syl#k, IF she agrees that you're worthy. If not, you'll train the same way as everyone else. So, try not to tick Lady Syl off.")
	if not ryden:askAccept("When you accept, I'll send you to Lady Syl.") then
		ryden:sayOk("Lady Syl doesn't like to wait. Tell Shiba when you're ready, and I'll come back for you.")
		return
	end
	local quest = user:quest(dualBlade.quest.calmAndCollected)
	if quest.state == dualBlade.kNotStarted and not quest:start() then
		ryden:sayOk("Hm. Lady Syl isn't seeing anyone right now. Come back later.")
		return
	end
	user:warp(dualBlade.field.ladySylsRoom)
end

-- The Rogue job change of 2609 and of the 2387 catch-up: the dagger, job 400 and LUK
local function becomeRogue(npc: Npc, user: User)
	user:setJob(dualBlade.job.rogue)
	user:resetAp("luk")
	user:exchange({ [dualBlade.item.beginnerThiefsShortSword] = 1 })
	npc:sayNext("You're not a Thief, though you haven't learned any Dual Blade skills yet. But you should be able to approach the Dark Lord as our spy.")
	npc:sayNextPrev("Dual Blades and Thieves value the same stats, specifically LUK, with DEX as a secondary. Use the #bAuto-Assign#k feature if you're unsure how to allocate your stats.")
	npc:sayNextPrev("That's all from me. Ryden will fill you in on the details. I look forward to fruitful results...")
end

local function canBecomeRogue(npc: Npc, user: User): boolean
	if user.job ~= beginner then
		npc:sayOk("You have already joined the Dual Blades.")
		return false
	end
	if user.level < dualBlade.kRogueLevel then
		npc:sayOk(`Please talk to me again after reaching level #b{dualBlade.kRogueLevel}#k.`)
		return false
	end
	if not user:canExchange({ [dualBlade.item.beginnerThiefsShortSword] = 1 }) then
		npc:sayOk("Make room in your Equip inventory first. I have something for you.")
		return false
	end
	return true
end

-- Spy Training, Complete! (2609) at Lady Syl: the poison was a test, and the user becomes a Rogue
function dualBlade.finishSpyTraining(npc: Npc, user: User, quest: Quest)
	npc:sayNext(`{user.name}, you look rather green. Are you ill? You're poisoned? Did Ryden tell you that? The potion was just apple juice. Couldn't you tell? Anyway, Ryden was just making a point...`)
	npc:sayNextPrev("Don't even THINK about betraying us. The Dual Blades do not forgive their enemies...")
	if not npc:askYesNo("The look in your eyes, the lift in your shoulders. You seem ready. Do you wish to advance to #bRogue#k? Once you do, you can begin your REAL missions.") then
		npc:sayOk("I can see you're not yet prepared...")
		return
	end
	if not canBecomeRogue(npc, user) then
		return
	end
	if quest.state == dualBlade.kStarted and not quest:complete() then
		npc:sayOk("Ryden's potion has worn off, so I cannot tell whether you drank it. Abandon #bSpy Training, Complete!#k and ask Ryden for another one.")
		return
	end
	if quest.state ~= dualBlade.kCompleted then
		return
	end
	becomeRogue(npc, user)
end

-- The Dual Blade's Path (2387): a Dual Blade who never began the tutorial skips it at Lady Syl
function dualBlade.catchUp(npc: Npc, user: User, quest: Quest)
	if user.job ~= beginner then
		npc:sayOk("You have already joined the Dual Blades.")
		return
	end
	npc:sayNext("So you are the one who chose the path of the Dual Blade, yet never came to the Secret Garden. I am Lady Syl, the leader of the Dual Blades.")
	npc:sayNextPrev("You are past the training we give our newest recruits. I will consider it done, and accept you among us myself.")
	if not npc:askAccept("Swear your loyalty to the Dual Blades, and I will make you a #bRogue#k right away. Will you?") then
		npc:sayOk("Find me when you are ready. Do not keep me waiting.")
		return
	end
	if not canBecomeRogue(npc, user) then
		return
	end
	if not user:canExchange(tutorialRewards) then
		npc:sayOk("Make room in your Use and Etc inventories first. The training rewards are yours to keep.")
		return
	end
	if quest.state == dualBlade.kNotStarted and not quest:start() then
		npc:sayOk("You cannot join us right now.")
		return
	end
	for _, id in dualBlade.tutorialQuests do
		local step = user:quest(id)
		if id == dualBlade.quest.spyTraining2 and step.state ~= dualBlade.kCompleted and not user:hasItem(dualBlade.item.proofOfTraining) then
			user:gainItem(dualBlade.item.proofOfTraining)
		end
		if step.state == dualBlade.kNotStarted then
			step:forceStart()
		end
		if step.state == dualBlade.kStarted then
			step:forceComplete()
		end
	end
	if quest.state == dualBlade.kStarted and not quest:complete() then
		return
	end
	becomeRogue(npc, user)
end

-- Huey's lost packages (2619). Huey is hidden by Npc.wz, so Ryden can also hand it out
function dualBlade.offerLostPackages(npc: Npc, user: User)
	local quest = user:quest(dualBlade.quest.stealingTheGoods)
	npc:sayNext(`The packages from Victoria are scattered all over the #bGusty Peak North of Perion#k. The #rGhost Stumps#k tipped over the delivery truck. Bring back all #b{dualBlade.lostInTransitBoxCount}#k #b#t{dualBlade.item.lostInTransitBox}#s#k, and the Dark Lord's package is yours to carry.`)
	if not npc:askAccept("Will you go to the Gusty Peak now?\r\n\r\n#e(You will be moved to the Gusty Peak if you accept.)#n") then
		npc:sayOk("Come back when you are ready.")
		return
	end
	if not quest:start() then
		npc:sayOk("You cannot take this job right now.")
		return
	end
	user:warp(dualBlade.field.gustyPeak)
end

-- Ends 2619 with the boxes, which gives the Dark Lord's Delivery
function dualBlade.returnLostPackages(npc: Npc, user: User): boolean
	local quest = user:quest(dualBlade.quest.stealingTheGoods)
	if not user:hasItem(dualBlade.item.lostInTransitBox, dualBlade.lostInTransitBoxCount) then
		npc:sayOk(`#b{dualBlade.lostInTransitBoxCount} #t{dualBlade.item.lostInTransitBox}#s#k are still missing. The #rGhost Stumps#k on the #bGusty Peak North of Perion#k have them.`)
		return false
	end
	if not quest:complete() then
		npc:sayOk("Make room in your Etc inventory first.")
		return false
	end
	npc:sayNext("All the packages are safe. And the Dark Lord's package... is in your hands now.")
	return true
end

export type Advancement = {
	job: number,
	nextJob: number,
	name: string,
	level: number,
	talkQuest: number,
	testQuest: number,
	gift: number,
	-- The quest item the test asks for, taken by the end script
	item: number?,
	itemCount: number,
	site: number?,
	siteName: string,
	offer: { string },
	accept: string,
	reminder: string,
}

-- Lady Syl's three advancements, Quest.wz 2622-2623, 2637-2638 and 2641-2642
dualBlade.advancements = {
	{
		job = 400,
		nextJob = 430,
		name = "Blade Recruit",
		level = 20,
		talkQuest = 2622,
		testQuest = 2623,
		gift = 1342000,
		item = 4032616,
		itemCount = 1,
		site = 910350000,
		siteName = "the Marble Room",
		offer = {
			"To dual-wield, you must meet two requirements. First, you must reach level 20. Second, you must successfully retrieve a #bMirror of Insight#k, an item that reveals itself only to those worthy of dual-wielding.",
			"The Mirror of Insight grants its owner insight. I can send you to the #bMarble Room in The Secret Garden Depths#k so you can retrieve one. Once there, #bhit marbles#k until one of them turns cloudy when it drops...",
		},
		accept = "#bDouble-click on the cloudy marble to crack it,#k and you will obtain a Mirror of Insight. That is, assuming the Mirror deems you worthy. I'll send you to the Marble Room when you accept.",
		reminder = "You still need the #bMirror of Insight#k.",
	},
	{
		job = 430,
		nextJob = 431,
		name = "Blade Acolyte",
		level = 30,
		talkQuest = 2637,
		testQuest = 2638,
		gift = 1052244,
		item = 4031013,
		itemCount = 30,
		site = 910350300,
		siteName = "the Dual Wield Dojo",
		offer = {
			"You must prove yourself before you can advance to Blade Acolyte. Pass the test first!",
		},
		accept = "Fight the Shadow Blade Lords and retrieve #b30 Dark Marbles#k from them. This will awaken your Mirror of Insight. I'll send you over immediately once you accept.",
		reminder = "You still need #b30 Dark Marbles#k from the Shadow Blade Lords.",
	},
	{
		job = 431,
		nextJob = 432,
		name = "Blade Specialist",
		level = 45,
		talkQuest = 2641,
		testQuest = 2642,
		gift = 1132021,
		item = nil,
		itemCount = 0,
		site = nil,
		siteName = "the Kerning City Swamp Region",
		offer = {
			"To become a Blade Specialist, you must undergo the same training that all the Dark Lords go through. You must go to #bKerning City Swamp Region#k and defeat #r99 Crocos#k.",
		},
		accept = "The skin of a Croco is tough and hard, but your dual weapons will be more than a match for them. I await word of your success.",
		reminder = "Crocos... Are they strong? They sound like candy. Defeat #r99 Crocos#k in the #bKerning City Swamp Region#k.",
	},
} :: { Advancement }

function dualBlade.findAdvancement(testQuest: number): Advancement
	for _, step in dualBlade.advancements do
		if step.testQuest == testQuest then
			return step
		end
	end
	error(`quest {testQuest} is not a Dual Blade advancement`)
end

-- Start script of a test: accepting warps to its site
function dualBlade.startAdvancement(npc: Npc, user: User, quest: Quest)
	local step = dualBlade.findAdvancement(quest.id)
	for index, line in step.offer do
		if index == 1 then
			npc:sayNext(line)
		else
			npc:sayNextPrev(line)
		end
	end
	if not npc:askAccept(step.accept) then
		npc:sayOk("Find me when you're ready. Do not keep me waiting.")
		return
	end
	if not quest:start() then
		npc:sayOk("You cannot begin this test right now.")
		return
	end
	if step.site ~= nil then
		user:warp(step.site)
	end
end

-- End script of a test: the quest item and the job
function dualBlade.finishAdvancement(npc: Npc, user: User, quest: Quest)
	local step = dualBlade.findAdvancement(quest.id)
	if user.job ~= step.job then
		npc:sayOk("You have already advanced.")
		return
	end
	local items: { [number]: number } = { [step.gift] = 1 }
	if step.item ~= nil then
		items[step.item] = -step.itemCount
	end
	if not user:canExchange(items) then
		npc:sayOk(`Empty one or more Equip slots before you can advance to {step.name}.`)
		return
	end
	if not npc:askYesNo(`You have passed my test. Are you ready to become a #b{step.name}#k?`) then
		npc:sayOk("Why hesitate? What are you afraid of?")
		return
	end
	if not quest:complete() then
		npc:sayOk(step.reminder)
		return
	end
	user:exchange(items)
	user:setJob(step.nextJob)
	npc:sayOk(`You are now a #b#e{step.name}#n#k. Take pride in that fact.`)
end

local function advance(npc: Npc, user: User, step: Advancement)
	if user.level < step.level then
		npc:sayOk(`Train hard. When you reach level #b{step.level}#k, I will show you the path of the {step.name}.`)
		return
	end
	local quest = user:quest(step.testQuest)
	if quest.state == dualBlade.kStarted then
		if quest:canComplete() then
			dualBlade.finishAdvancement(npc, user, quest)
			return
		end
		if step.site == nil then
			npc:sayOk(step.reminder)
			return
		end
		if npc:askYesNo(`{step.reminder} Shall I send you back to {step.siteName}?`) then
			user:warp(step.site)
		end
		return
	end
	if quest.state == dualBlade.kNotStarted then
		advancement.completeTalkQuest(user, step.talkQuest, npc.id)
		dualBlade.startAdvancement(npc, user, quest)
		return
	end
	user:setJob(step.nextJob)
	npc:sayOk(`You passed my test already. You are now a #b#e{step.name}#n#k.`)
end

-- Lady Syl without the bulb: the tutorial's end, the catch-up and the advancements to Blade Specialist
function dualBlade.ladySyl(npc: Npc, user: User)
	if user.subJob ~= advancement.dualBladeSubJob then
		npc:sayOk("Silence... I would like some peace and quiet today.")
		return
	end
	if user.job == beginner then
		local spyTraining = user:quest(dualBlade.quest.spyTrainingComplete)
		if spyTraining.state ~= dualBlade.kNotStarted then
			dualBlade.finishSpyTraining(npc, user, spyTraining)
			return
		end
		local catchUp = user:quest(dualBlade.quest.catchUp)
		if user.level >= dualBlade.kRogueLevel and catchUp.state ~= dualBlade.kCompleted and user:questState(dualBlade.quest.embarking) == dualBlade.kNotStarted then
			dualBlade.catchUp(npc, user, catchUp)
			return
		end
		npc:sayOk("Talk to me after you've gathered your thoughts. Ryden will tell you when I wish to see you.")
		return
	end
	for _, step in dualBlade.advancements do
		if user.job == step.job then
			advance(npc, user, step)
			return
		end
	end
	if user.job == dualBlade.job.bladeSpecialist and user.level >= advancement.thirdJobLevel then
		npc:sayOk(`You have outgrown what I can teach you. The #b#p{dualBlade.npc.darkLord}##k will send you to your next advancement, much as it pains me to say it.`)
		return
	end
	npc:sayOk("I despise him, but I don't blame him. Someday, we will return to where we belong...")
end

return dualBlade
