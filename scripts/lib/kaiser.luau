--!strict
-- The Kaiser line: ids of the tutorial, the Pantheon story, the advancements and the Maple chain
local kaiser = {}

kaiser.kNotStarted = 0
kaiser.kStarted = 1
kaiser.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
kaiser.kSharedInstance = 0

kaiser.job = {
	beginner = 6000,
	kaiser1 = 6100,
	kaiser2 = 6110,
	kaiser3 = 6111,
	kaiser4 = 6112,
}

kaiser.quest = {
	awakening = 25720,
	fateAndGrandis = 25721,
	strength = 25722,
	dragonLinkPractice = 25723,
	failedTransformation = 25724,
	lightWarmUp = 25788,
	breakNovaEssenceLimit = 25710,
	finalAwakening = 25711,
	callOfTheKaiser = 25712,
	grandKaiser = 25713,
	worldApart = 25766,
	meetingTheLocals = 25767,
	ironWillLink = 6609,
	whereYouCameFrom = 25808,
	-- QuestEx 25700: command1 counts Dragon Link commands (25723), morph is 1 at a full gauge (25724)
	tutorialRecord = 25700,
}

-- QuestEx 25700 keys the server writes from the Morph Gauge
kaiser.ex = {
	command = "command1",
	morph = "morph",
}

kaiser.field = {
	greatTempleInterior = 940001000,
	eastPantheon = 940001010,
	eastPantheon2 = 940001050,
	heliseumOutskirts = 940001100,
	heliseumOutskirts2 = 940001110,
	heliseumOutskirts3 = 940001150,
	magnusVideo = 940002030,
	heliseum = 940001160,
	powerOfMagnus = 940002000,
	magnusAmbush = 940002010,
	kaisersAwakening = 940002020,
	decadesLater = 940002040,
	nearEastSanctum = 940001200,
	eastSanctum = 940001210,
	sanctum3 = 940001220,
	sanctum4 = 940001230,
	pantheonClinic = 940001240,
	pantheon = 400000000,
	pantheonTemple = 400000001,
}

kaiser.npc = {
	cartalion = 3000000,
	fenelle = 3000001,
	beldar = 3000002,
	kylan = 3000003,
	anor = 3000004,
	christina = 3000005,
	selene = 3000006,
	velderoth = 3000007,
	formerKaiser = 3000011,
	interdimensionalPortal = 3000012,
	tear = 3000013,
	velderoth2 = 3000014,
	novaRelic = 3000015,
	velderoth3 = 3000016,
	tear2 = 3000017,
	eskalade = 3000018,
	kaiserNpc = 3000019,
	karin = 3000023,
}

-- Kaiser Reborn at the 1st job, then one per advancement, Ascendant at 200
kaiser.medal = {
	reborn = 1142484,
	fatedPath = 1142485,
	awakened = 1142486,
	successor = 1142487,
	ascendant = 1142488,
}

-- The Nova Essence shields, one per job
kaiser.shield = {
	essence = 1352500,
	guardian = 1352501,
	justice = 1352502,
	truth = 1352503,
}

kaiser.skill = {
	-- Skill.wz 6000.img: the former Kaiser's Gigas Wave of the past tutorial
	tutorialGigasWave = 60001229,
}

function kaiser.isKaiser(user: User): boolean
	local job = user.job
	return job == kaiser.job.beginner or math.floor(job / 100) == 61
end

function kaiser.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == kaiser.kStarted
end

function kaiser.isCompleted(user: User, questId: number): boolean
	return user:questState(questId) == kaiser.kCompleted
end

-- A field script's private copy: moves the user into its own instance first
function kaiser.enterSolo(user: User, fieldId: number, event: string)
	if user.instanceId == kaiser.kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

-- Dragon souls are unchangeable, so a new one replaces the worn one in place. Into the inventory only if that fails
function kaiser.wearDragonSoul(user: User, shield: number)
	if not user:wearNewEquip(shield) then
		user:exchange({ [shield] = 1 })
	end
end

-- Room for the medal and the shield, the quest completed, then the job, the medal and the worn shield
function kaiser.advance(npc: Npc, user: User, quest: Quest, job: number, medal: number, shield: number): boolean
	local items = { [medal] = 1, [shield] = 1 }
	if not user:canExchange(items) then
		npc:sayOk("Make room in your Equip inventory first. I have something for you.")
		return false
	end
	if quest.state == kaiser.kNotStarted and not quest:forceStart(npc.id) then
		npc:sayOk("You are not ready for this yet.")
		return false
	end
	if not quest:forceComplete() then
		npc:sayOk("You are not ready for this yet.")
		return false
	end
	user:setJob(job)
	user:exchange({ [medal] = 1 })
	kaiser.wearDragonSoul(user, shield)
	return true
end

return kaiser
