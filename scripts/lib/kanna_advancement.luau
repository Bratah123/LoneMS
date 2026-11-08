--!strict
-- The Kanna line from the 3rd job: the advancements, the 125-150 story 57440-57457 and the optional quests
local templeOfTime = require("lib/temple_of_time")

local kannaJob = {}

kannaJob.kNotStarted = 0
kannaJob.kStarted = 1
kannaJob.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
kannaJob.kSharedInstance = 0

kannaJob.job = {
	kannaJr = 4002,
	kanna1 = 4200,
	kanna2 = 4210,
	kanna3 = 4211,
	kanna4 = 4212,
	hayatoJr = 4001,
}

-- Quest.wz lvmin of the 3rd and 4th job advancements
kannaJob.level = {
	thirdJob = 60,
	fourthJob = 100,
}

kannaJob.quest = {
	movinOnMuLung = 57440,
	muLungsContribution = 57441,
	taeSooAndYou = 57442,
	forestHappenings = 57443,
	muLungMojo = 57444,
	shadowOfChaos = 57445,
	chaosRising = 57446,
	unexpectedMessage = 57447,
	unexpectedMessenger = 57448,
	fourthKing = 57449,
	questionableAllegiance = 57450,
	noLove = 57451,
	allianceAssemble = 57452,
	sengokuShowdown = 57453,
	demonsLair1 = 57454,
	demonsLair2 = 57455,
	demonsLair3 = 57456,
	endOfAnEra = 57457,
	thirdJob = 57459,
	fourthJob = 57460,
	awakenedSpirit = 57461,
	spiritualRelease = 57462,
	sakunosGift = 57463,
	lostMemoriesFound = 57465,
	sakunoBeckons = 57477,
	stopRanmaru = 57478,
	teachingElementalism = 57001,
}

kannaJob.field = {
	momijigaoka = 807000000,
	goblinForest2 = 250010504,
	spiritualWellspring = 807050300,
	easternWall = 807050400,
	southernGates = 807050500,
	southernGrounds = 807050501,
	templePlaza = 807050502,
	hayatoTemple = 807050503,
	temple = 807050504,
	templeAftermath = 807050505,
}

-- Map.wz portal names the line warps to
kannaJob.portal = {
	goblinForestIn01 = "in01",
	southernGatesIn00 = "in00",
}

kannaJob.event = {
	wellspring = "kanna_wellspring",
	easternWall = "kanna_eastern_wall",
	late = "kanna_late",
}

kannaJob.npc = {
	takeda = 9130000,
	haruaki = 9130010,
	sakuno = 9130021,
	hideyoshi = 9130025,
	tadakatsu = 9130027,
	takakage = 9130030,
	takedaAtTheGates = 9130076,
	takigawa = 9130078,
	haku = 9130081,
	tokugawa = 9130087,
	mouri = 9130008,
	doGong = 2091001,
	taeSang = 2091002,
	taeSoo = 2091003,
	memoryKeeper = 2140001,
}

kannaJob.mob = {
	yokaiSage = 9421568,
	odaPursuer = 9421569,
	takigawa = 9421562,
}

kannaJob.item = {
	spiritShroom = 4033278,
}

-- Onmyouji (reqLevel 60) is the 3rd job's. 57463 gives All-Seer (reqLevel 100) at the 4th job
kannaJob.medal = {
	onmyouji = 1142508,
}

kannaJob.skill = {
	elementalism = 40020002,
	spiritFoxHaku = 80001157,
}

-- Where the scripts place their spawns: on each field's main floor
local yokaiSageSpawn = { x = 150, y = 80 }
local takigawaSpawn = { x = 400, y = 134 }
local takigawaNpcSpawn = { x = 0, y = 35 }
local pursuerY = 20
local pursuerXs = { -560, -460, -360, -260, 100, 200, 300, 400, 480, 560 }

-- The fields of the binding's DialogOptions
type Dialog = { noEsc: boolean?, playerSpeaks: boolean?, flip: boolean?, boxChat: boolean?, color: number? }

local player: Dialog = { playerSpeaks = true }

export type HayatoFieldHook = (user: User, field: Field) -> boolean
export type HayatoPortalHook = (user: User, portal: Portal) -> boolean

local function fieldNotYetBuilt(_user: User, _field: Field): boolean
	return false
end

local function portalNotYetBuilt(_user: User, _portal: Portal): boolean
	return false
end

export type HayatoHooks = {
	-- q57149p, 250010504 in01
	wellspringPortal: HayatoPortalHook,
	-- q57149m, 807050300
	wellspring: HayatoFieldHook,
	-- q57158p, 807050500 in00
	southernGatesPortal: HayatoPortalHook,
	-- q57159p, 807050501 in00
	southernGroundsPortal: HayatoPortalHook,
	-- q57160p, 807050502 in00
	templePlazaPortal: HayatoPortalHook,
	-- q57160m, 807050503-807050505
	temple: HayatoFieldHook,
}

-- The Hayato branch of the shared 125-150 field and portal scripts, built by the Hayato line: true once handled
local hayato: HayatoHooks = {
	wellspringPortal = portalNotYetBuilt,
	wellspring = fieldNotYetBuilt,
	southernGatesPortal = portalNotYetBuilt,
	southernGroundsPortal = portalNotYetBuilt,
	templePlazaPortal = portalNotYetBuilt,
	temple = fieldNotYetBuilt,
}
kannaJob.hayato = hayato

function kannaJob.isKanna(user: User): boolean
	local job = user.job
	return job == kannaJob.job.kannaJr or math.floor(job / 100) == 42
end

function kannaJob.isHayato(user: User): boolean
	local job = user.job
	return job == kannaJob.job.hayatoJr or math.floor(job / 100) == 41
end

function kannaJob.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == kannaJob.kStarted
end

function kannaJob.isCompleted(user: User, questId: number): boolean
	return user:questState(questId) == kannaJob.kCompleted
end

-- Started, with the kill or item demand still open
function kannaJob.isHunting(user: User, questId: number): boolean
	local quest = user:quest(questId)
	return quest.state == kannaJob.kStarted and not quest:canComplete()
end

-- A field script's private copy: moves the user into its own instance first
function kannaJob.enterSolo(user: User, fieldId: number, event: string)
	if user.instanceId == kannaJob.kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

-- Into a field of the Honnou-ji battle instance, from inside it or from the shared copy
function kannaJob.enterLate(user: User, fieldId: number)
	if user.instanceId == kannaJob.kSharedInstance then
		user:createInstance(kannaJob.event.late, fieldId)
	end
	user:warp(fieldId)
end

local function sayPages(npc: Npc, pages: { string }, options: Dialog?)
	for index, page in pages do
		if index == 1 then
			npc:sayNext(page, options)
		else
			npc:sayNextPrev(page, options)
		end
	end
end

-- The quest window's offer as a talk: the pages, the question, then the start or the decline
local function offer(npc: Npc, quest: Quest, pages: { string }, question: string, accepted: string?, declined: string): boolean
	sayPages(npc, pages)
	if not npc:askAccept(question) then
		npc:sayOk(declined)
		return false
	end
	if not quest:start(npc.id) then
		npc:sayOk("This is not the time for that yet.")
		return false
	end
	if accepted ~= nil then
		npc:sayOk(accepted)
	end
	return true
end

-- The quest window's end as a talk: the pages, then the act
local function finish(npc: Npc, quest: Quest, pages: { string }, closing: string?): boolean
	sayPages(npc, pages)
	if not quest:complete(npc.id) then
		npc:sayOk("Make some room in your inventory first.")
		return false
	end
	if closing ~= nil then
		npc:sayOk(closing)
	end
	return true
end

-- A quest that starts and ends in one talk (autoPreComplete, or no end demand)
local function startAndComplete(npc: Npc, quest: Quest): boolean
	if quest.state == kannaJob.kNotStarted and not quest:start(npc.id) then
		return false
	end
	return quest.state == kannaJob.kCompleted or quest:complete(npc.id)
end

export type Step = {
	quest: number,
	start: ((npc: Npc, user: User, quest: Quest) -> ())?,
	finish: ((npc: Npc, user: User, quest: Quest) -> ())?,
	-- What the NPC says while the quest is started and its end demand is not met
	waiting: string?,
}

-- Runs the first step this NPC can start or end. False when none applies
local function runSteps(npc: Npc, user: User, steps: { Step }): boolean
	for _, step in steps do
		local quest = user:quest(step.quest)
		local start = step.start
		if quest.state == kannaJob.kNotStarted and start ~= nil and quest:canStart(npc.id) then
			start(npc, user, quest)
			return true
		end
		if quest.state == kannaJob.kStarted then
			local finishStep = step.finish
			if finishStep ~= nil and quest:canComplete(npc.id) then
				finishStep(npc, user, quest)
				return true
			end
			if step.waiting ~= nil then
				npc:sayOk(step.waiting :: string)
				return true
			end
		end
	end
	return false
end

-- Room for the medal, the quest completed, then the job and the medal. A medal already held is not given again
function kannaJob.advance(npc: Npc, user: User, quest: Quest, job: number, medal: number?): boolean
	local items: { [number]: number } = {}
	if medal ~= nil and not user:hasItem(medal) and not user:isWearing(medal) then
		items[medal] = 1
	end
	local hasItems = next(items) ~= nil
	if hasItems and not user:canExchange(items) then
		npc:sayOk("(I should make room in my Equip inventory first.)", player)
		return false
	end
	if quest.state == kannaJob.kNotStarted and not quest:forceStart(npc.id) then
		npc:sayOk("(My spiritual power isn't ready for this yet.)", player)
		return false
	end
	if not quest:forceComplete(npc.id) then
		npc:sayOk("(My spiritual power isn't ready for this yet.)", player)
		return false
	end
	user:setJob(job)
	if hasItems then
		user:exchange(items)
	end
	return true
end

-- q57459s and Takeda's resume: job 4211 and the Onmyouji medal
function kannaJob.thirdJob(npc: Npc, user: User, quest: Quest)
	if user.job ~= kannaJob.job.kanna2 or user.level < kannaJob.level.thirdJob then
		npc:sayOk("(My spiritual power isn't ready for this yet.)", player)
		return
	end
	sayPages(npc, {
		"(My spiritual power... It's surging back, stronger than it has been since I left Japan.)",
		"(The shikigami answer me without hesitation now. I can feel Haku's power flowing through my fan, too.)",
	}, player)
	if not kannaJob.advance(npc, user, quest, kannaJob.job.kanna3, kannaJob.medal.onmyouji) then
		return
	end
	npc:sayOk("(I've become a true Onmyouji again. Nobunaga, your days are numbered.)", player)
end

-- q57460s and Takeda's resume: job 4212, no medal (Sakuno's Gift gives All-Seer)
function kannaJob.fourthJob(npc: Npc, user: User, quest: Quest)
	if user.job ~= kannaJob.job.kanna3 or user.level < kannaJob.level.fourthJob then
		npc:sayOk("(My spiritual power isn't ready for this yet.)", player)
		return
	end
	sayPages(npc, {
		"(I can feel it. All of my power has returned to me, and then some.)",
		"(The Onmyoudou of my ancestors, the spirits of this world... I can see them all clearly now.)",
	}, player)
	if not kannaJob.advance(npc, user, quest, kannaJob.job.kanna4) then
		return
	end
	npc:sayOk("(This is the power I need to protect Princess Sakuno and stop Nobunaga. I should let the princess know.)", player)
end

-- The advancement an autoAccept start left unfinished (a full inventory, End Chat), offered again. False when none waits
function kannaJob.resumeAdvancement(npc: Npc, user: User): boolean
	if user.job == kannaJob.job.kanna2 and user.level >= kannaJob.level.thirdJob then
		local quest = user:quest(kannaJob.quest.thirdJob)
		if quest.state ~= kannaJob.kCompleted then
			kannaJob.thirdJob(npc, user, quest)
			return true
		end
	end
	if user.job == kannaJob.job.kanna3 and user.level >= kannaJob.level.fourthJob then
		local quest = user:quest(kannaJob.quest.fourthJob)
		if quest.state ~= kannaJob.kCompleted then
			kannaJob.fourthJob(npc, user, quest)
			return true
		end
	end
	return false
end

-- q57440s: Sakuno's letter sends the user to Tae Sang in Mu Lung
function kannaJob.offerMovinOnMuLung(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"Kanna, I have received word from Neinheart of Ereve. Soldiers bearing the Oda crest have been seen in #m250000000#.",
		"If Nobunaga has set his sights on Mu Lung, we cannot ignore it. Please find #b#p2091002##k in Mu Lung and learn what he has seen. - Sakuno",
	}, "Will you go to Mu Lung for me?", "#p2091002# lives in #m250000001#. Please be careful, Kanna.", "Please reconsider. I have no one else I can send.")
end

local function finishMovinOnMuLung(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, { "I don't recognize your markings. What brings you to Mu Lung?" })
end

local function offerMuLungsContribution(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"A suspicious group of people wearing odd clothing passed through when I was on my way to the Peach Farm. They sort of looked like you actually, frilly and ancient.",
		"I didn't pay much attention. I was inspecting the trees. The blossoms are particularly vibrant this time of year. Talk to Tae Soo. He's the farmer around here.",
	}, "Will you look for Tae Soo?", "Exit Mu Lung and head west to get to the Peach Farm. Tae Soo looks after the farm, so he should be easy to find. And be sure to marvel at the trees!", "I see. Well, it looks like you're on your own.")
end

local function finishMuLungsContribution(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, { "What a healthy tree! This year's harvest should be excellent. Oh! hello. You were looking for me?" })
end

local function offerTaeSooAndYou(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"Suspicious people? Yes, I did see them. It was right around the time Tae Sang came to inspect the trees.",
		"The Peach Monkeys and Reindeer were in a tizzy when that group passed through. I've never seen them so worked up. I fear they're becoming a threat to the farm.",
	}, "If they don't settle down, this year's harvest will be ruined. They must learn discipline! Can you teach them?", "Give them a good wallop! I want to see some monkey fur on you when you return.", "I guess you're making the right decision. These majestic trees DO deserve to die at the hands of a feral monkey colony, don't they?")
end

local function finishTaeSooAndYou(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, {
		"How's the Peach Monkey and Reindeer situation?",
		"That was brilliant. They're as docile as can be now. This year will bring a magnificent harvest after all.",
	}, "What motivation do your enemies have for ruining my precious peaches? There must be something for them to gain.")
end

local function offerForestHappenings(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"Perhaps they were just envious of the peachy aroma wafting through the air. Not everyone can whip up a killer harvest like this, you know.",
	}, "Why not ask Do Gong in Mu Lung Temple? He keeps an eye on everything in Mu Lung.", "Mu Lung Temple is to the right of Mu Lung. Do Gong is the wisest of the masters. I'd be surprised if he doesn't have something worthwhile to say.", "You're better off asking Do Gong for more info. I'm just a simple peach man.")
end

local function finishForestHappenings(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, { "No need to speak. I already know what you seek." })
end

local function offerMuLungMojo(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"You don't know this, but Maple World's energy flows strongest in Mu Lung. You could say Mu Lung is the piece that holds the whole puzzle together. When evil is afoot in Mu Lung, you can be sure that Maple World's energy is the goal.",
	}, "The people you speak of are after Mu Lung's energy, no doubt. If they were near the Peach Farm, they will soon be upon the forest, where the energy flows strongest. You must follow them.", "There's a forest deep within the farm; a forest teeming with monsters warped by Mu Lung's energy. The Sage Cats are particularly nasty, but I would like you to hunt them.", "Success rarely follows apathy.")
end

local function finishMuLungMojo(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, { "Did you find what you were looking for?" }, "So they planned to use Mu Lung's energy to control the monsters. But why?")
end

local function offerShadowOfChaos(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"They must be headed for the Goblin Forest. It's a real energy sinkhole.",
	}, "Investigate the Goblin Forest to discover the true intentions of these menaces. I can assure you they're up to no good.", "The goblins have dug in deep within the Virtuous Forest. The lord of the area is powerful, so you would do well to prepare yourself and move with caution.", "Success rarely follows apathy.")
end

local function finishShadowOfChaos(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, {
		"Absurd! Akechi Mitsuhide was behind all of this, not Nobunaga. That unsightly demon is dangerous enough on his own.",
	}, "I must report my findings to Momijigaoka. Time to send a letter.")
end

-- Tae Sang (2091002), Tae Sang's House: 57440 and 57441
function kannaJob.taeSang(npc: Npc, user: User): boolean
	return kannaJob.isKanna(user) and runSteps(npc, user, {
		{ quest = kannaJob.quest.movinOnMuLung, finish = finishMovinOnMuLung },
		{ quest = kannaJob.quest.muLungsContribution, start = offerMuLungsContribution, waiting = "Head west from Mu Lung to reach the Peach Farm. Tae Soo should be there." },
	})
end

-- Tae Soo (2091003), Peach Farm 1: 57441-57443
function kannaJob.taeSoo(npc: Npc, user: User): boolean
	return kannaJob.isKanna(user) and runSteps(npc, user, {
		{ quest = kannaJob.quest.muLungsContribution, finish = finishMuLungsContribution },
		{ quest = kannaJob.quest.taeSooAndYou, start = offerTaeSooAndYou, finish = finishTaeSooAndYou, waiting = "Punish the Peach Monkeys and Reindeer before they ruin the farm." },
		{ quest = kannaJob.quest.forestHappenings, start = offerForestHappenings, waiting = "Mu Lung Temple is to the right of Mu Lung. Do Gong should be there." },
	})
end

-- Do Gong (2091001), Mu Lung Temple: 57443-57445
function kannaJob.doGong(npc: Npc, user: User): boolean
	return kannaJob.isKanna(user) and runSteps(npc, user, {
		{ quest = kannaJob.quest.forestHappenings, finish = finishForestHappenings },
		{ quest = kannaJob.quest.muLungMojo, start = offerMuLungMojo, finish = finishMuLungMojo, waiting = "Two hundred Sage Cats. It will take that many to reveal the full truth, I am sure of it. Find them in the Virtuous Forest near the Peach Farm." },
		{ quest = kannaJob.quest.shadowOfChaos, start = offerShadowOfChaos, finish = finishShadowOfChaos, waiting = "You should investigate the Goblin Forest and see for yourself. It's in the Virtuous Forest." },
	})
end

-- q57149m: the Yokai Sage of Shadow of Chaos (57445), once per private copy
function kannaJob.spawnYokaiSage(user: User, field: Field)
	if not kannaJob.isHunting(user, kannaJob.quest.shadowOfChaos) then
		return
	end
	kannaJob.enterSolo(user, field.id, kannaJob.event.wellspring)
	if field:mobCount(kannaJob.mob.yokaiSage) > 0 then
		return
	end
	field:spawnMobs(kannaJob.mob.yokaiSage, yokaiSageSpawn.x, yokaiSageSpawn.y)
	user:progressMessage("The Yokai Sage guards the Spiritual Wellspring. Defeat it!")
end

-- q57447s: Sakuno's letter calls the user back to Momijigaoka
function kannaJob.offerUnexpectedMessage(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"Kanna, please return to Momijigaoka as soon as you can. Something has happened that I cannot put in a letter. - Sakuno",
	}, "Will you return to Momijigaoka?", "I will be waiting in #m807000000#.", "Please hurry, Kanna. It is urgent.")
end

local function finishUnexpectedMessage(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, { "Welcome back. We can talk after you catch your breath." })
end

-- q57448s: the letter from Hideyoshi
function kannaJob.offerUnexpectedMessenger(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"A messenger arrived from the Oda Army this morning. He carried a letter from #bHashiba Hideyoshi#k, one of Nobunaga's Four Heavenly Kings.",
		"Hideyoshi asks for a secret meeting outside the eastern walls of Honnou-ji. He says he has something to tell us that Nobunaga must never hear.",
		"It may be a trap... but if it isn't, we cannot afford to ignore it. The generals are discussing it right now.",
	}, "Will you help us decide what to do?", nil, "I understand. Please come back when you are ready.")
end

-- q57448e: the generals cannot agree
function kannaJob.finishUnexpectedMessenger(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, {
		"Shingen wants to storm the walls, Kenshin says it is a trap, and Motonari will not say anything at all...",
		"The generals have argued all day. Perhaps #b#p9130010##k could settle this. They listen to him.",
	})
end

-- q57449s: Haruaki settles the argument and sends the user to the eastern wall
function kannaJob.offerFourthKing(npc: Npc, user: User, quest: Quest)
	sayPages(npc, {
		"The generals will argue until Nobunaga dies of old age. I've made the decision for them: you will meet Hideyoshi.",
		"If it is a trap, you are the only one who can escape it. If it isn't, you are the only one Hideyoshi will trust. Either way, it has to be you.",
	})
	if not npc:askAccept("I can send you to the eastern Honnou-ji wall with my magic. Are you ready?") then
		npc:sayOk("Don't keep a King of Heaven waiting too long.")
		return
	end
	if quest.state == kannaJob.kNotStarted and not quest:start(npc.id) then
		npc:sayOk("This is not the time for that yet.")
		return
	end
	user:createInstance(kannaJob.event.easternWall, kannaJob.field.easternWall)
end

-- q57449e: Hideyoshi was waiting
function kannaJob.finishFourthKing(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, {
		"So the princess sent her Onmyouji. Good. I am #bHashiba Hideyoshi#k, and this is #bTokugawa Ieyasu#k.",
		"We did not come here to fight you. Hear me out before you raise that fan.",
	})
end

-- The Oda Pursuers of Questionable Allegiance (57450) in the user's copy of the eastern wall
function kannaJob.spawnPursuers(user: User, spawn: (x: number, y: number) -> ())
	if not kannaJob.isKanna(user) or not kannaJob.isHunting(user, kannaJob.quest.questionableAllegiance) then
		return
	end
	for _, x in pursuerXs do
		spawn(x, pursuerY)
	end
	user:progressMessage("Nobunaga's pursuers have found you! Defeat them.")
end

-- q57450s: the meeting is cut short by Nobunaga's pursuers
function kannaJob.offerQuestionableAllegiance(npc: Npc, user: User, quest: Quest)
	sayPages(npc, {
		"Nobunaga is no longer the man we swore to follow. Ieyasu and I wish to leave his ranks and join your alliance.",
		"Wait... Did you hear that? Those are Oda footsteps. We were followed!",
	})
	if not npc:askAccept("Deal with them, Kanna! Then speak with #b#p9130027##k.") then
		npc:sayOk("There's no time to think about it!")
		return
	end
	if quest.state == kannaJob.kNotStarted and not quest:start(npc.id) then
		npc:sayOk("This is not the time for that yet.")
		return
	end
	local field = user.field
	if field:mobCount(kannaJob.mob.odaPursuer) == 0 then
		kannaJob.spawnPursuers(user, function(x: number, y: number)
			field:spawnMobs(kannaJob.mob.odaPursuer, x, y)
		end)
	end
end

local function finishQuestionableAllegiance(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, { "Wait!" }, "Nobody else seems to be following us.")
end

-- q57451s: the commanders go back to Momijigaoka
function kannaJob.offerNoLove(npc: Npc, user: User, quest: Quest)
	sayPages(npc, {
		"More of them will come. This place is no longer safe for Lord Hideyoshi and Lord Ieyasu.",
		"Take them back to Momijigaoka. I'll hold off whatever Nobunaga sends after us.",
	})
	if not npc:askAccept("Will you escort them to Momijigaoka?") then
		npc:sayOk("Hurry. I can't hold them forever.")
		return
	end
	if quest.state == kannaJob.kNotStarted and not quest:start(npc.id) then
		npc:sayOk("This is not the time for that yet.")
		return
	end
	user:warp(kannaJob.field.momijigaoka)
end

-- q57451e: Hideyoshi and Ieyasu join the alliance
function kannaJob.finishNoLove(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, {
		"Hideyoshi and Ieyasu have pledged themselves to our alliance. With two of the Four Heavenly Kings on our side, Nobunaga has lost half of his strength.",
		"You did wonderfully, Kanna. The final battle is close now. Rest while you can.",
	})
end

-- q57452s: Shingen calls the alliance together
function kannaJob.offerAllianceAssemble(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"Kanna, #b#p9130000##k is calling every member of the alliance back to Momijigaoka. I believe the time has come. - Sakuno",
	}, "Will you return to Momijigaoka and speak with Shingen?", "Shingen is waiting in #m807000000#.", "Please hurry. Everyone is gathering.")
end

local function finishAllianceAssemble(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, { "Everyone is finally here. Let's get started." })
end

-- q57453s: the speech, then the march to the Southern Gates
function kannaJob.offerSengokuShowdown(npc: Npc, user: User, quest: Quest)
	sayPages(npc, {
		"Warriors of the alliance! Nobunaga's Four Heavenly Kings are broken. Two of them stand with us today!",
		"The chance to crush Nobunaga once and for all is here! We march on Honnou-ji!",
	})
	if not npc:askAccept("Kanna, will you march with us to the Southern Gates of Honnou-ji?") then
		npc:sayOk("Gather yourself, then. My hair can wait, but Nobunaga will not.")
		return
	end
	if quest.state == kannaJob.kNotStarted and not quest:start(npc.id) then
		npc:sayOk("This is not the time for that yet.")
		return
	end
	user:warp(kannaJob.field.southernGates)
end

local function finishSengokuShowdown(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, { "Kanna, I have a favor to ask of you." })
end

local function offerDemonsLair1(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"You've accomplished so much. Without you here in Maple World, I don't know that we'd even stand a chance. That's why I can only trust you with the job at hand.",
	}, "I want you to charge ahead of our forces and create a diversion. Only you are strong enough to lead our entry. Will you do it?", "Excellent! I might as well spread tidings of victory right now! Best of luck to you. Charge through the Honnou-ji main gates and go wild!", "You're the only one for the job. Your rejection is a blow straight to the hair.")
end

local function finishDemonsLair1(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, { "I trust you're having fun?" }, "Splendid performance! And not a hair out of place! How do you do it?")
end

local function offerDemonsLair2(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {}, "Thanks to your ingenious display of combat skills, our forces slipped onto the battlefield with no casualties. Now for the real battle! If we concentrate our efforts, we can ensure a swift victory. Will you lend your hand again?", "Take care of 300 Oda Samurai Captains. I know it sounds like a lot, but I've seen you fight. It should be nothing for you!", "Please, Kanna. We need you now more than ever. You're giving me gray hairs.")
end

local function finishDemonsLair2(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, { "Taking a quick rest? We're all rooting for you, Kanna." }, "See that? The enemies are scattering! Their base is crumbling! I can feel the winds of victory ruffling my mustache. Today is the day I feel like a king!")
end

local function offerDemonsLair3(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"There's only one thing left to do. Defeat Takigawa Kazumasu and reclaim Honnou-ji. The enemy resistance should fall apart without Kazumasu.",
	}, "Kazumasu is yours, Kanna. Do your worst.", "Kazumasu is hiding in Honnou-ji Temple. He knows the end is coming. Don't let him down!", "We don't have much time. Please think of the ramifications.")
end

-- q57456e and Takigawa (9130078) in the temple's aftermath: the end of The Demon's Lair 3, then back to the gates
function kannaJob.finishDemonsLair3(npc: Npc, user: User, quest: Quest)
	if quest.state == kannaJob.kStarted and quest:canComplete(npc.id) then
		sayPages(npc, {
			"Ugh... So this is how it ends. Beaten by a girl with a fan...",
			"Laugh while you can, Onmyouji. Lord Nobunaga is already gone from Honnou-ji. You've won a temple, nothing more...",
		})
		if not quest:complete(npc.id) then
			npc:sayOk("(I should make room in my inventory first.)", player)
			return
		end
		npc:sayNext("(Kazumasu is gone. Honnou-ji is ours again... but where has Nobunaga fled?)", player)
	end
	user:warp(kannaJob.field.southernGates, kannaJob.portal.southernGatesIn00)
end

-- q57160m on 807050503 / 807050504: Takigawa Kazumasu, once per private copy
function kannaJob.spawnTakigawa(user: User, field: Field)
	if not kannaJob.isHunting(user, kannaJob.quest.demonsLair3) then
		return
	end
	kannaJob.enterSolo(user, field.id, kannaJob.event.late)
	if field:mobCount(kannaJob.mob.takigawa) > 0 then
		return
	end
	field:spawnMobs(kannaJob.mob.takigawa, takigawaSpawn.x, takigawaSpawn.y)
	user:progressMessage("Takigawa Kazumasu, one of the Four Heavenly Kings, blocks your way. Defeat him!")
end

-- q57160m on 807050505: the defeated Takigawa, whose talk ends 57456 and leads out
function kannaJob.templeAftermath(user: User, field: Field)
	kannaJob.enterSolo(user, field.id, kannaJob.event.late)
	if field:findNpc(kannaJob.npc.takigawa) == 0 then
		field:spawnNpc(kannaJob.npc.takigawa, takigawaNpcSpawn.x, takigawaNpcSpawn.y)
	end
	user:openNpc(kannaJob.npc.takigawa)
end

-- q57457s: Haruaki looks ahead, and the quest ends at once (autoPreComplete)
function kannaJob.endOfAnEra(npc: Npc, user: User, quest: Quest)
	sayPages(npc, {
		"Honnou-ji is ours again, and Nobunaga has fled. The war is over... for now.",
		"Wherever Nobunaga is, he will not be resting. Train hard, Kanna, and prepare for the day you face him again.",
	})
	if not startAndComplete(npc, quest) then
		npc:sayOk("Let's talk about this later.")
		return
	end
	npc:sayOk("The era of war is over, but the era of peace will need a leader... Perhaps you, perhaps the princess. We shall see.")
end

-- Takigawa's death in the temple: the defeated general waits in the aftermath field
kannaJob.takigawaDefeatedSeconds = 3
-- The aftermath field has no portal, so its timer sends a user who left the talk back to the gates
kannaJob.templeAftermathSeconds = 180

-- q57461s: Haku wants to carry Kanna
function kannaJob.offerAwakenedSpirit(npc: Npc, user: User, quest: Quest)
	local options: Dialog = { boxChat = true, noEsc = true }
	npc:sayNext("Kanna, our spiritual power is returning. My fur is buzzing.", options)
	npc:sayNextPrev("I think I can maintain my original form now! Look out Nobunaga, Haku and Kanna are gonna fox you up!", options)
	npc:sayNextPrev("Oh... But I don't have a way to store the spiritual energy. #b#p9130030##k in Momijigaoka might have something for me. Could you ask? Pretty please?", options)
	if quest.state == kannaJob.kNotStarted then
		quest:start(npc.id)
	end
end

-- q57461e: Haku eats the Spirit Shroom and learns to carry Kanna
function kannaJob.finishAwakenedSpirit(npc: Npc, user: User, quest: Quest)
	local options: Dialog = { boxChat = true, noEsc = true }
	if not user:hasItem(kannaJob.item.spiritShroom) then
		npc:sayOk("Did you get the #b#t4033278##k from #b#p9130030##k yet? My tummy is rumbling.", options)
		return
	end
	npc:sayNext("I feel great! The spiritual energy in the mushroom beefed up my reserves.", options)
	npc:sayNextPrev("(Munch, munch, munch.)", options)
	if not quest:complete(npc.id) then
		npc:sayOk("Hmm, something's not right yet.", options)
		return
	end
	user:removeItem(kannaJob.item.spiritShroom)
	user:teachSkill(kannaJob.skill.spiritFoxHaku, 1, 1)
	npc:sayOk("Carrying you should be a piece of cake now. Let me know when you need a ride. I'll just be chomping on more of this delicious mushroom.", options)
end

-- Haku (9130081): Awakened Spirit (57461), which the bulb starts and ends
function kannaJob.haku(npc: Npc, user: User): boolean
	return kannaJob.isKanna(user) and runSteps(npc, user, {
		{ quest = kannaJob.quest.awakenedSpirit, start = kannaJob.offerAwakenedSpirit, finish = kannaJob.finishAwakenedSpirit, waiting = "Did you get the #b#t4033278##k from #b#p9130030##k yet? My tummy is rumbling." },
	})
end

-- Kobayakawa Takakage (9130030), Momijigaoka: the Spirit Shroom of Awakened Spirit (57461)
function kannaJob.takakage(npc: Npc, user: User): boolean
	if not kannaJob.isKanna(user) or not kannaJob.isStarted(user, kannaJob.quest.awakenedSpirit) then
		return false
	end
	if user:hasItem(kannaJob.item.spiritShroom) then
		npc:sayOk("That #b#t4033278##k is full of spiritual power. Your fox should enjoy it.")
		return true
	end
	npc:sayNext("Haku needs a way to store spiritual power? Then this is what you want: a #b#t4033278##k. They grow only where the spirits gather.")
	if not user:gainItem(kannaJob.item.spiritShroom) then
		npc:sayOk("Make room in your Etc inventory and I'll give you one.")
		return true
	end
	npc:sayOk("Give it to Haku. Don't let him eat it all in one bite.")
	return true
end

-- q57462s: Sakuno's last letter
function kannaJob.offerSpiritualRelease(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"Kanna, please come to Momijigaoka. We have news.",
	}, "Will you come to Momijigaoka?", "I'll be waiting in #m807000000#.", "Please come when you can.")
end

local function finishSpiritualRelease(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, {
		"Welcome, Kanna. I'm so proud to have you as a friend.",
		"It seems like you've recovered all of your former strength and then some! You're quite the one person army.",
		"This is for you. It was once my mother's, and it belongs in the hands of a great Onmyouji.",
		"My mother, Izumono Kata, was a descendant of Abeno Seimei. She was a powerful Onmyouji, and I know she would have wanted you to have this charm.",
	}, "You've already brought the Matsuyama clan much honor. Your exploits will not go unnoticed.")
end

-- Sakuno's Gift (57463) has no script: its start act gives the gear, and it ends at once
local function offerSakunosGift(npc: Npc, user: User, quest: Quest)
	sayPages(npc, {
		"Since you're always fighting on my behalf, even in foreign lands, I #bpersonally crafted something#k for you. This should fit just like your old outfit.",
	})
	if not startAndComplete(npc, quest) then
		npc:sayOk("Please make room in your Equip inventory, Kanna. I made quite a lot.")
		return
	end
	npc:sayOk("Cherish them, Kanna. I hope they keep you safe.")
end

-- q57477s: Tokugawa has found Mori Ranmaru
function kannaJob.offerSakunoBeckons(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"Hello, Kanna.",
		"#b#p9130087##k thinks he knows what #b#p9130090##k, the Oda Army's head Onmyouji, is up to. He is waiting at #b#m211041700##k in the El Nath Mountains.",
	}, "Will you meet him there?", "Go to #b#m211041700##k in the El Nath Mountains and report to #b#p9130087##k to learn the details.", "Please think about it. Ranmaru is dangerous.")
end

local function finishSakunoBeckons(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, {
		"Kanna, you came. #b#p9130090##k has been hiding here, in the mines below El Nath.",
	})
end

-- q57478s: Ranmaru's secret altar
function kannaJob.offerStopRanmaru(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"#b#p9130090##k has built a secret altar deep in #m211041700#. I do not know what ritual he is preparing, but it cannot be anything good.",
	}, "It's time someone taught #b#p9130090##k a lesson. Will you go?", "The way to his altar is through #m211041700#. Be careful.", "Think it over. I will wait here.")
end

-- Tokugawa Ieyasu (9130087), Dead Mine III: 57477 and 57478
function kannaJob.tokugawa(npc: Npc, user: User): boolean
	return kannaJob.isKanna(user) and runSteps(npc, user, {
		{ quest = kannaJob.quest.sakunoBeckons, finish = finishSakunoBeckons },
		{ quest = kannaJob.quest.stopRanmaru, start = kannaJob.offerStopRanmaru, waiting = "#p9130090#'s altar is sealed for now. I am looking for a way in." },
	})
end

-- q57465s: Mouri sees the user's growth, which brings back the Memory Keeper's memory
function kannaJob.lostMemoriesFound(npc: Npc, user: User, quest: Quest)
	sayPages(npc, {
		"Kanna, your strength returns. I am nothing short of amazed at your fervor. Both Japan and Maple World shall remember your name.",
		"Kanna, I'm thankful for your dedication. Your loyalty was... unexpected.",
	})
	if not startAndComplete(npc, quest) then
		npc:sayOk("Let's talk about this later.")
		return
	end
	templeOfTime.restoreMemory(user)
	npc:sayOk(`I'm glad you're on my side, Kanna. Your memories should be yours again: return to the #p{kannaJob.npc.memoryKeeper}#.`)
end

-- Mouri Motonari (9130008) steps of this line, for his npc script: 57465. False when none applies
function kannaJob.mouri(npc: Npc, user: User): boolean
	return kannaJob.isKanna(user) and runSteps(npc, user, {
		{ quest = kannaJob.quest.lostMemoriesFound, start = kannaJob.lostMemoriesFound },
	})
end

-- q57001s: Kanna's Link Skill, learned with the class, so the quest only shows the notice
function kannaJob.teachingElementalism(npc: Npc, user: User, quest: Quest)
	if not startAndComplete(npc, quest) then
		return
	end
	npc:sayOk(`#b#q{kannaJob.skill.elementalism}##k is Kanna's Link Skill: #e"Deepens your connection to the elements to provide a permanent damage increase."#n You learned it with your path, so there is nothing more to do.`)
end

-- Tsuchimikado Haruaki (9130010) steps of this line, for his npc script: 57449 and 57457. False when none applies
function kannaJob.haruaki(npc: Npc, user: User): boolean
	if not kannaJob.isKanna(user) then
		return false
	end
	if kannaJob.honnoujiTarget(user) == kannaJob.field.easternWall then
		if npc:askYesNo("Rendezvous with Hashiba Hideyoshi outside the Eastern Honnou-ji wall. Shall I send you there again?") then
			user:createInstance(kannaJob.event.easternWall, kannaJob.field.easternWall)
		end
		return true
	end
	return runSteps(npc, user, {
		{ quest = kannaJob.quest.fourthKing, start = kannaJob.offerFourthKing },
		{ quest = kannaJob.quest.endOfAnEra, start = kannaJob.endOfAnEra },
	})
end

-- Where a Kanna on the 125-150 story enters Honnou-ji: the eastern wall (57449 / 57450) or the Southern Gates (57453-57456). Nil when neither
function kannaJob.honnoujiTarget(user: User): number?
	if not kannaJob.isKanna(user) then
		return nil
	end
	if kannaJob.isStarted(user, kannaJob.quest.fourthKing)
		or (kannaJob.isCompleted(user, kannaJob.quest.fourthKing) and user:questState(kannaJob.quest.noLove) == kannaJob.kNotStarted) then
		return kannaJob.field.easternWall
	end
	if kannaJob.isStarted(user, kannaJob.quest.sengokuShowdown)
		or (kannaJob.isCompleted(user, kannaJob.quest.sengokuShowdown) and not kannaJob.isCompleted(user, kannaJob.quest.demonsLair3)) then
		return kannaJob.field.southernGates
	end
	return nil
end

-- Sends a Kanna on the 125-150 story back into Honnou-ji (after a relog or a walk out). Ends the script when it moves the user
function kannaJob.enterHonnouji(user: User)
	local target = kannaJob.honnoujiTarget(user)
	if target == kannaJob.field.easternWall then
		user:createInstance(kannaJob.event.easternWall, kannaJob.field.easternWall)
	elseif target == kannaJob.field.southernGates then
		user:warp(kannaJob.field.southernGates)
	end
end

local function offerHonnouji(npc: Npc, user: User): boolean
	local target = kannaJob.honnoujiTarget(user)
	if target == nil then
		return false
	end
	if target == kannaJob.field.easternWall then
		npc:sayNext("Hideyoshi is waiting for you outside the eastern walls of Honnou-ji. Don't keep a King of Heaven waiting.")
	else
		npc:sayNext("The time to fight has come. My hair is standing on-end in anticipation! I need you at Honnou-ji.")
	end
	if not npc:askYesNo("Shall I have my men take you there now?") then
		npc:sayOk("Head north from Momijigahara 2 when you are ready.")
		return true
	end
	kannaJob.enterHonnouji(user)
	return true
end

-- Takeda Shingen (9130000), Momijigaoka: a resumed advancement, 57452 and 57453, and the way back into Honnou-ji
function kannaJob.takeda(npc: Npc, user: User): boolean
	if not kannaJob.isKanna(user) then
		return false
	end
	if kannaJob.resumeAdvancement(npc, user) then
		return true
	end
	if runSteps(npc, user, {
		{ quest = kannaJob.quest.allianceAssemble, finish = finishAllianceAssemble },
		{ quest = kannaJob.quest.sengokuShowdown, start = kannaJob.offerSengokuShowdown },
	}) then
		return true
	end
	return offerHonnouji(npc, user)
end

-- Takeda Shingen (9130076), Southern Gates: 57453 to 57456
function kannaJob.takedaAtTheGates(npc: Npc, user: User): boolean
	return kannaJob.isKanna(user) and runSteps(npc, user, {
		{ quest = kannaJob.quest.sengokuShowdown, finish = finishSengokuShowdown },
		{ quest = kannaJob.quest.demonsLair1, start = offerDemonsLair1, finish = finishDemonsLair1, waiting = "Defeat 200 of the Oda Army's low-ranking warriors and secure an entry path for the allies." },
		{ quest = kannaJob.quest.demonsLair2, start = offerDemonsLair2, finish = finishDemonsLair2, waiting = "Disrupt the enemy chain of command by defeating 300 Oda Samurai Captains." },
		{ quest = kannaJob.quest.demonsLair3, start = offerDemonsLair3, waiting = "Enemy general Takigawa Kazumasu is in the temple. Defeat him and end this battle!" },
	})
end

-- Princess Sakuno (9130021), Momijigaoka: every step of this line she starts or ends
function kannaJob.sakuno(npc: Npc, user: User): boolean
	return kannaJob.isKanna(user) and runSteps(npc, user, {
		{ quest = kannaJob.quest.sakunosGift, start = offerSakunosGift },
		{ quest = kannaJob.quest.movinOnMuLung, start = kannaJob.offerMovinOnMuLung, waiting = "Go to Mu Lung and locate Tae Sang." },
		{ quest = kannaJob.quest.unexpectedMessage, start = kannaJob.offerUnexpectedMessage, finish = finishUnexpectedMessage },
		{ quest = kannaJob.quest.unexpectedMessenger, start = kannaJob.offerUnexpectedMessenger, finish = kannaJob.finishUnexpectedMessenger },
		{ quest = kannaJob.quest.noLove, finish = kannaJob.finishNoLove },
		{ quest = kannaJob.quest.allianceAssemble, start = kannaJob.offerAllianceAssemble, waiting = "Shingen has summoned all the alliance members." },
		{ quest = kannaJob.quest.sakunoBeckons, start = kannaJob.offerSakunoBeckons, waiting = "Go to #b#m211041700##k in the El Nath Mountains and report to #b#p9130087##k to learn the details." },
		{ quest = kannaJob.quest.spiritualRelease, start = kannaJob.offerSpiritualRelease, finish = finishSpiritualRelease },
	})
end

-- Hashiba Hideyoshi (9130025), the eastern wall: 57449 and 57450
function kannaJob.hideyoshi(npc: Npc, user: User): boolean
	return kannaJob.isKanna(user) and runSteps(npc, user, {
		{ quest = kannaJob.quest.fourthKing, finish = kannaJob.finishFourthKing },
		{ quest = kannaJob.quest.questionableAllegiance, start = kannaJob.offerQuestionableAllegiance, waiting = "There are still enemies everywhere." },
	})
end

-- Honda Tadakatsu (9130027), the eastern wall: 57450 and 57451
function kannaJob.tadakatsu(npc: Npc, user: User): boolean
	return kannaJob.isKanna(user) and runSteps(npc, user, {
		{ quest = kannaJob.quest.questionableAllegiance, finish = finishQuestionableAllegiance, waiting = "There are still enemies everywhere." },
		{ quest = kannaJob.quest.noLove, start = kannaJob.offerNoLove, waiting = "Take Lord Hideyoshi and Lord Ieyasu to Princess Sakuno in Momijigaoka." },
	})
end

return kannaJob
