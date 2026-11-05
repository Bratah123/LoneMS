--!strict
-- The Evan line: the dream, the farm tutorial 22000-22010 and Mir's advancements 22100-22109
local evan = {}

evan.kNotStarted = 0
evan.kStarted = 1
evan.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
evan.kSharedInstance = 0

evan.job = {
	evanJr = 2001,
	evan1 = 2200,
	evan2 = 2210,
	evan3 = 2211,
	evan4 = 2212,
	evan5 = 2213,
	evan6 = 2214,
	evan7 = 2215,
	evan8 = 2216,
	evan9 = 2217,
	evan10 = 2218,
}

-- The Evan jobs in advancement order, Evan Jr first
local stages = { 2001, 2200, 2210, 2211, 2212, 2213, 2214, 2215, 2216, 2217, 2218 }

evan.quest = {
	strangeDream = 22000,
	feedingBullDog = 22001,
	sandwichForBreakfast = 22002,
	deliveringTheLunchBox = 22003,
	fixingTheFence = 22004,
	rescuingThePiglet = 22005,
	returningTheEmptyLunchBox = 22006,
	collectingEggs = 22007,
	chasingAwayTheFoxes = 22008,
	verifyingTheFarmSituation = 22009,
	strangeFarm = 22010,
	-- Record only: the skill window draws the Dragon Egg (UIWindow SkillEx/egg) once it is completed
	dragonEggShown = 22011,
	-- Record only: Npc.wz 1013001 condition1 opens the dream Dragon's eyes while it is started
	dreamDragon = 22012,
	-- Record only: Npc.wz 1013200 condition1 hides the Piglet once it is completed
	pigletRescued = 22015,
	hatch = 22100,
	aBiteOfHay = 22502,
	aBiteOfPork = 22503,
}

-- Quest.wz 22110-22120, the hidden Additional SP Given quests
evan.firstAdditionalSpQuest = 22110
evan.lastAdditionalSpQuest = 22120

-- Mir's story, Quest.wz 22500-22614, for the hand-off in Mir's default talk
evan.firstStoryQuest = 22500
evan.lastStoryQuest = 22614

evan.field = {
	dreamForestEntrance = 900010000,
	dreamForestTrail = 900010100,
	dreamForest = 900010200,
	smallAttic = 100030100,
	livingRoom = 100030101,
	frontYard = 100030102,
	backYard = 100030103,
	farmCenter = 100030300,
	forestHall = 100030301,
	largeForestTrail = 100030310,
	lushForest = 900020100,
	lushForestPiglet = 900020110,
	lostForestEntrance = 900020200,
	lostForestTrail = 900020210,
	lostForest = 900020220,
	-- The Video fields: the client plays one scene and returns itself to the field's forcedReturn
	meetWithDragonScene = 900090100,
	promiseDragonScene = 900090101,
	crashScene = 900090102,
	getDragonEggScene = 900090103,
}

evan.npc = {
	mir = 1013000,
	dreamDragon = 1013001,
	dragonNest = 1013002,
	anna = 1013100,
	utah = 1013101,
	bullDog = 1013102,
	gustav = 1013103,
	hen = 1013104,
	dairyCow = 1013105,
	piglet = 1013200,
}

evan.item = {
	dogFood = 4032447,
	sandwich = 2022620,
	lunchBox = 4032448,
	thickBranch = 4032498,
	piglet = 4032449,
	emptyLunchBox = 4032450,
	egg = 4032451,
	bundleOfHay = 4032452,
	strawHat = 1003028,
	strongWoodenChair = 3010097,
	beginnerMagiciansWand = 1372107,
}

-- The 22004 end demand
evan.thickBranchCount = 3
-- The 22502 end demand
evan.bundleOfHayCount = 3

-- The event scripts that copy the dream fields for one Evan
evan.event = {
	dream = "evan_dream",
	lostForest = "evan_lost_forest",
}

evan.dreamFields = { 900010000, 900010100, 900010200 }
evan.lostForestFields = { 900020100, 900020110, 900020200, 900020210, 900020220 }

local dreamEvents: { [number]: string } = {}
for _, id in evan.dreamFields do
	dreamEvents[id] = evan.event.dream
end
for _, id in evan.lostForestFields do
	dreamEvents[id] = evan.event.lostForest
end

function evan.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == evan.kStarted
end

-- The index of an Evan job in advancement order, nil for any other job
function evan.stageOf(job: number): number?
	return table.find(stages, job)
end

-- A job that has the dragon: Evan 2200 and every job after it
function evan.isDragonJob(job: number): boolean
	local stage = evan.stageOf(job)
	return stage ~= nil and stage > 1
end

-- A dream field's private copy, so two new Evans never meet there. Ends the script when it moves the user
function evan.dreamSolo(user: User, fieldId: number)
	local event = dreamEvents[fieldId]
	if event == nil or user.instanceId ~= evan.kSharedInstance then
		return
	end
	user:createInstance(event, fieldId)
end

export type Advancement = {
	quest: number,
	job: number,
	nextJob: number,
	line: string,
}

-- Quest.wz 22100-22109: auto quests whose start script changes the job, with what Mir says after
evan.advancements = {
	{
		quest = 22100,
		job = 2001,
		nextJob = 2200,
		line = "Master! Is that you, Master? I'm the dragon from the egg. My name is #bMir#k! We made a Pact, remember? From now on, we'll be together forever!",
	},
	{
		quest = 22101,
		job = 2200,
		nextJob = 2210,
		line = "Master, look! I'm bigger, so I don't need the egg shell hat anymore. I guess dragons grow up too!",
	},
	{
		quest = 22102,
		job = 2210,
		nextJob = 2211,
		line = "I've grown again, Master! Can you feel it? The stronger I get, the stronger you get.",
	},
	{
		quest = 22103,
		job = 2211,
		nextJob = 2212,
		line = "I've grown again, Master, and I learned a new skill. Let's try it out!",
	},
	{
		quest = 22104,
		job = 2212,
		nextJob = 2213,
		line = "I keep getting bigger and bigger, Master... I'm not scary, am I?",
	},
	{
		quest = 22105,
		job = 2213,
		nextJob = 2214,
		line = "I've grown again and learned a new skill, Master! I wonder how much bigger I'll get.",
	},
	{
		quest = 22106,
		job = 2214,
		nextJob = 2215,
		line = "I've grown again, Master. I'm not so cute anymore, am I? But I do look really cool now!",
	},
	{
		quest = 22107,
		job = 2215,
		nextJob = 2216,
		line = "Master, I've grown and learned an even more powerful skill!",
	},
	{
		quest = 22108,
		job = 2216,
		nextJob = 2217,
		line = "Look at my new golden scales, Master! I can feel how much stronger we've both become.",
	},
	{
		quest = 22109,
		job = 2217,
		nextJob = 2218,
		line = "Master, I'm fully grown! This is what an Onyx Dragon truly looks like. Thank you for raising me.",
	},
} :: { Advancement }

function evan.findAdvancement(questId: number): Advancement?
	for _, step in evan.advancements do
		if step.quest == questId then
			return step
		end
	end
	return nil
end

-- Records an advancement whose job the user already holds, after a crash or a GM job change
local function completeOnly(quest: Quest): boolean
	if quest.state == evan.kNotStarted and not quest:forceStart() then
		return false
	end
	return quest:forceComplete()
end

-- The job change of an advancement quest, idempotent: a job already changed only completes it
function evan.advance(npc: Npc, user: User, quest: Quest): boolean
	local step = evan.findAdvancement(quest.id)
	if step == nil then
		error(`quest {quest.id} is not an Evan advancement`)
	end
	if quest.state == evan.kCompleted then
		return true
	end
	local stage = evan.stageOf(user.job)
	local stepStage = evan.stageOf(step.job)
	if stage == nil or stepStage == nil or stage < stepStage then
		log(`[Evan] {user.name} job {user.job} cannot take advancement {quest.id} from job {step.job}`)
		return false
	end
	if stage > stepStage then
		return completeOnly(quest)
	end
	if quest.state == evan.kNotStarted then
		if not quest:canStart() or not quest:forceStart() then
			return false
		end
	end
	if not user:setJob(step.nextJob) then
		log(`[Evan] {user.name} could not become job {step.nextJob} for quest {quest.id}`)
		return false
	end
	if not quest:forceComplete() then
		return false
	end
	npc:speaker(evan.npc.mir):sayOk(step.line)
	return true
end

-- Mir's repair: records the advancements the job already passed, then runs the first stuck or due one
function evan.repairAdvancements(npc: Npc, user: User): boolean
	local stage = evan.stageOf(user.job)
	if stage == nil then
		return false
	end
	for _, step in evan.advancements do
		local quest = user:quest(step.quest)
		local stepStage = evan.stageOf(step.job) :: number
		if quest.state ~= evan.kCompleted then
			if stage > stepStage then
				completeOnly(quest)
			elseif stage == stepStage and (quest.state == evan.kStarted or quest:canStart()) then
				return evan.advance(npc, user, quest)
			else
				return false
			end
		end
	end
	return false
end

-- A hidden Additional SP Given quest: completed at once with no reward
function evan.completeSilently(quest: Quest)
	if quest.state == evan.kNotStarted and not quest:forceStart() then
		return
	end
	if quest.state == evan.kStarted then
		quest:forceComplete()
	end
end

-- QuestEx of Strange Dream (22000) holds the tutorial scenes already shown
evan.sceneQuest = 22000
local sceneSeen = "1"

local balloonPath = "Effect/OnUserEff.img/guideEffect/evanTutorial/evanBalloon"
local dragonTalkPath = "Map/Effect.img/evan/dragonTalk"
local tutorialImagePath = "UI/tutorial.img/evan/"

-- True once per Evan Jr for a scene key, which it then marks as shown. A dragon scene is for any Evan job
function evan.firstTime(user: User, key: string, dragonScene: boolean?): boolean
	local stage = evan.stageOf(user.job)
	if stage == nil or (stage > 1 and not dragonScene) or user:questEx(evan.sceneQuest, key) == sceneSeen then
		return false
	end
	user:quest(evan.sceneQuest):setEx(key, sceneSeen)
	return true
end

-- Evan's thought balloon evanBalloonNN over the avatar, once
function evan.balloon(user: User, key: string, balloon: string)
	if evan.firstTime(user, key) then
		user:showAvatarOriented(balloonPath .. balloon)
	end
end

-- The dragon's voice dragonTalkNN across the screen, once
function evan.dragonVoice(user: User, key: string, talk: string)
	if evan.firstTime(user, key) then
		user:screenEffect(dragonTalkPath .. talk)
	end
end

-- The Dragon Egg of the Lost Forest dream, which the skill window then shows
function evan.receiveDragonEgg(user: User)
	local record = user:quest(evan.quest.dragonEggShown)
	if record.state == evan.kCompleted then
		return
	end
	record:forceComplete()
	user:message("You have received a Dragon Egg.")
end

-- A Video field's reserved scene, then the client sends itself back to the field's forcedReturn
function evan.playScene(user: User, scene: string, unlockMs: number)
	user:setDirectionMode(true)
	user:showReservedEffect(scene)
	user:setDirectionMode(false, unlockMs)
end

-- The gendered scenes of Effect.wz Direction4.img (Scene0 male, Scene1 female)
function evan.genderedScene(user: User, name: string): string
	return `Effect/Direction4.img/{name}/Scene{user.gender}`
end

-- A UI tutorial.img evan page as a SayImage dialog, once. Waits for the player
function evan.tutorialImage(user: User, key: string, page: number, dragonScene: boolean?)
	if evan.firstTime(user, key, dragonScene) then
		user:speaker(evan.npc.mir):sayImage(`{tutorialImagePath}{page}/0`)
	end
end

return evan
