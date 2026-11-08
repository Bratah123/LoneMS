--!strict
-- The Kanna line: ids of the prologue, the Sengoku story and the advancements, and the shared helpers
local sengoku = require("lib/sengoku")

local kanna = {}

kanna.kNotStarted = sengoku.kNotStarted
kanna.kStarted = sengoku.kStarted
kanna.kCompleted = sengoku.kCompleted
kanna.kSharedInstance = sengoku.kSharedInstance

kanna.job = {
	kannaJr = sengoku.job.kannaJr,
	kanna1 = sengoku.job.kanna1,
	kanna2 = sengoku.job.kanna2,
	kanna3 = sengoku.job.kanna3,
	kanna4 = sengoku.job.kanna4,
}

-- The level Quest.wz 57400 asks for, which the prologue ends at
kanna.kFirstJobLevel = 10
-- The level Quest.wz 57458 asks for
kanna.kSecondJobLevel = 30

kanna.quest = {
	unfamiliarHillside = 57400,
	zipangusWorld = 57401,
	freshStart = 57402,
	powerless = 57403,
	adaptation1 = 57404,
	adaptation2 = 57405,
	adaptation3 = 57406,
	darkTimes = 57407,
	blindAndBattered1 = 57408,
	blindAndBattered2 = 57409,
	blindAndBattered3 = 57410,
	blindAndBattered4 = 57411,
	echigosDragon = 57412,
	commandingAura = 57413,
	aurasOrigin1 = 57414,
	aurasOrigin2 = 57415,
	foxTailMystery = 57417,
	pickingUpThePieces = 57418,
	nativeHelp = 57419,
	firstContact = 57420,
	toEreve = 57421,
	audienceWithTheEmpress = 57427,
	scalingTheElNathMountains = 57428,
	toEachHisOwn = 57429,
	factOrFiction = 57433,
	deepeningSuspicion = 57434,
	anEyeOnHonnouji = 57435,
	honnoujiInfiltration1 = 57436,
	-- Its own record "1" once Sakuno is rescued, the infoex value its end demand reads
	honnoujiInfiltration2 = 57437,
	internalAffairs = 57439,
	movinOnMuLung = 57440,
	familySeal = 57474,
	threeNinjas = 57481,
	mapleAdjustmentPeriod = 57458,
	thirdJob = 57459,
	fourthJob = 57460,
	sakunosGift = 57463,
	-- Npc.wz conditions show the Kanna cast once this record-only id is complete
	marker = 57471,
}

-- QR 57437 once Sakuno is rescued
kanna.sakunoRescued = "1"

kanna.field = {
	westernGrounds = 807100100,
	westernWing = 807100101,
	alleyway = 807100102,
	templeRear = 807100103,
	templeBasement = 807100104,
	lightFirst = 807100105,
	lightSecond = 807100110,
	raidScene = 807100111,
	lightLast = 807100112,
	secretPlace = 807051100,
	elNath = 211000000,
	orbis = 200000000,
	mushroomShrine = 800000000,
	ereve = 130000000,
}

-- Map.wz 211000000 portal 11, in99, where the Secret Place copy sends the user back
kanna.elNathReturnPortal = 11
kanna.elNathSecretPortal = "in99"

kanna.npc = {
	haku = 9130081,
	kanetsuguHillside = 9130082,
	kanetsuguEntrance = 9130083,
	kenshinRoad = 9130085,
	kanetsuguOrbis = 9130092,
	kanetsuguHonnouji = 9130093,
	kinoKonoko = 9110002,
	neinheart = 1101002,
	cygnus = 1101000,
	alcaster = 2020005,
	tutorialRanmaru = 9131004,
	tutorialKenshin = 9131006,
	tutorialHaruaki = 9131010,
	altar = 9131011,
}

-- Yin and Yang at Fresh Start, one per advancement after it
kanna.medal = {
	yinAndYang = 1142506,
	cacophonousKanna = 1142507,
	onmyouji = 1142508,
	allSeer = 1142509,
	masterOfOnmyoudou = 1142510,
}

kanna.item = {
	tripleFan = 1552002,
	ninjaSpyJournal = 2430824,
	scoutsReport = 4033272,
	mysteriousFoxtail = 4033274,
	redPotion = 2001500,
	orangePotion = 2001501,
	whitePotion = 2001502,
	bluePotion = 2001503,
	manaElixir = 2001506,
}

kanna.mob = {
	odaScout = 9421511,
	odaAdvancedScout = 9421512,
	odaGuardsman = 9421513,
	odaWarrior = 9421514,
	odaOnmyouji = 9421565,
	blackWingsNinja = 9421566,
}

kanna.event = {
	prologue = "kanna_prologue",
	dojo = "kanna_dojo",
	honnouji = "kanna_story",
	secretPlace = "kanna_secret_place",
}

function kanna.isKanna(user: User): boolean
	return sengoku.isKanna(user.job)
end

function kanna.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == kanna.kStarted
end

function kanna.isCompleted(user: User, questId: number): boolean
	return user:questState(questId) == kanna.kCompleted
end

-- A field script's private copy: moves the user into its own instance first
function kanna.enterSolo(user: User, fieldId: number, event: string)
	if user.instanceId == kanna.kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

-- The record-only marker 57471 the Npc.wz conditions read, for a Kanna made before creation wrote it
function kanna.ensureMarker(user: User)
	if kanna.isKanna(user) and user:questState(kanna.quest.marker) ~= kanna.kCompleted then
		user:quest(kanna.quest.marker):forceComplete()
	end
end

-- Levels up one level at a time, with the AP and HP of each level
function kanna.growTo(user: User, level: number)
	while user.level < level do
		local need = user:expToLevel(user.level + 1)
		if need <= 0 or not user:gainExp(need, false) then
			return
		end
	end
end

-- The items plus the medal, unless the user already holds or wears that medal (one per character)
function kanna.withMedal(user: User, items: { [number]: number }, medal: number): { [number]: number }
	local gifts = table.clone(items)
	if not user:hasItem(medal) and not user:isWearing(medal) then
		gifts[medal] = 1
	end
	return gifts
end

-- Room for the gifts, the quest started and completed, then the job and the gifts
function kanna.advance(npc: Npc, user: User, quest: Quest, nextJob: number, gifts: { [number]: number }): boolean
	if not user:canExchange(gifts) then
		npc:sayOk("#b(I should make room in my Equip inventory first.)#k", { playerSpeaks = true })
		return false
	end
	if quest.state == kanna.kNotStarted and not quest:forceStart() then
		npc:sayOk("#b(I'm not ready for this yet.)#k", { playerSpeaks = true })
		return false
	end
	if quest.state ~= kanna.kCompleted and not quest:forceComplete() then
		npc:sayOk("#b(I'm not ready for this yet.)#k", { playerSpeaks = true })
		return false
	end
	if not user:setJob(nextJob) then
		log(`[Kanna] character {user.id} could not become job {nextJob}`)
		return false
	end
	user:exchange(gifts)
	return true
end

-- One step of a Kanna NPC: the start talk (offer) and the end talk (finish) of one quest
export type Step = {
	quest: number,
	offer: ((npc: Npc, user: User, quest: Quest) -> ())?,
	finish: ((npc: Npc, user: User, quest: Quest) -> ())?,
	-- Said while the quest runs and ends at another NPC
	reminder: string?,
	-- A completed quest is offered again while its start demand passes
	again: boolean?,
}

-- A started step of this NPC first, then the first one the user can start. True once one ran
function kanna.serve(npc: Npc, user: User, steps: { Step }): boolean
	for _, step in steps do
		local quest = user:quest(step.quest)
		if quest.state == kanna.kStarted then
			local finish = step.finish
			if finish ~= nil then
				finish(npc, user, quest)
				return true
			end
			local reminder = step.reminder
			if reminder ~= nil then
				npc:sayOk(reminder)
				return true
			end
		end
	end
	for _, step in steps do
		local quest = user:quest(step.quest)
		local offer = step.offer
		local open = quest.state == kanna.kNotStarted or (step.again == true and quest.state == kanna.kCompleted)
		if offer ~= nil and open and quest:canStart() then
			offer(npc, user, quest)
			return true
		end
	end
	return false
end

-- Effect.wz DirectionJP3 kannaTuto balloons, each an image of balloonMs
kanna.balloonPath = "Effect/DirectionJP3.img/effect/kannaTuto/balloonMsg/"
kanna.balloonMs = 2000
-- Map.wz Effect.img JPKanna text0-2: 2000, 3000 and 2000 ms frames
kanna.textMs = 7000
-- Map.wz Effect.img JPKanna magicCircle1-2: 2000, 1500, 1500 and 2000 ms frames
kanna.magicCircleMs = 7000

export type PrologueScene = {
	-- A Map.wz Effect.img screen image shown first
	text: string?,
	-- The balloon range, first and last index
	first: number?,
	last: number?,
	-- The field the scene moves on to; none leaves the user to walk
	next: number?,
	-- A progress line once the scene is over
	message: string?,
}

-- The prologue scenes by field: the order is a server choice, the images carry no order or text
kanna.prologue = {
	[kanna.field.westernGrounds] = { text = "JPKanna/text0", first = 0, last = 4, next = kanna.field.raidScene },
	[kanna.field.raidScene] = { first = 5, last = 8, next = kanna.field.alleyway },
	[kanna.field.alleyway] = { first = 9, last = 14, message = "Sneak through the alleyway to the temple." },
	[kanna.field.templeRear] = { text = "JPKanna/text1", first = 15, last = 20, next = kanna.field.templeBasement },
	[kanna.field.templeBasement] = {
		first = 21,
		last = 28,
		next = kanna.field.westernWing,
		message = "Destroy Ranmaru's altar in the Western Wing.",
	},
	[kanna.field.lightFirst] = { first = 29, last = 30, next = kanna.field.lightSecond },
	[kanna.field.lightSecond] = { first = 31, last = 31, next = kanna.field.lightLast },
	[kanna.field.lightLast] = { first = 32, last = 32, next = sengoku.field.unfamiliarHillside },
} :: { [number]: PrologueScene }

-- The prologue instance's fields, the entry first
kanna.prologueFields = {
	kanna.field.westernGrounds,
	kanna.field.raidScene,
	kanna.field.alleyway,
	kanna.field.templeRear,
	kanna.field.templeBasement,
	kanna.field.westernWing,
	kanna.field.lightFirst,
	kanna.field.lightSecond,
	kanna.field.lightLast,
}

-- The Altar's ritual: the circle, the last text, the circle breaking, then the light
kanna.ritual = {
	circle = "JPKanna/magicCircle1",
	text = "JPKanna/text2",
	broken = "JPKanna/magicCircle2",
	next = kanna.field.lightFirst,
}

return kanna
