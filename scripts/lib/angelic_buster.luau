--!strict
-- The Angelic Buster line: ids of the Pantheon start, the Soul Recharge lessons and the advancements
local kaiser = require("lib/kaiser")

local angelicBuster = {}

angelicBuster.kNotStarted = 0
angelicBuster.kStarted = 1
angelicBuster.kCompleted = 2

angelicBuster.job = {
	beginner = 6001,
	angelicBuster1 = 6500,
	angelicBuster2 = 6510,
	angelicBuster3 = 6511,
	angelicBuster4 = 6512,
}

angelicBuster.quest = {
	mightyEskalade = 25835,
	skillStarter = 25829,
	eskaladePower = 25836,
	challengeRecharge = 25837,
	-- Counted by the server, one per Soul Recharge while 25837 is in progress
	rechargeRecord = 25838,
	beautifulVillageSavior = 25839,
	angelicDebut = 25840,
	helperoth = 25841,
	agentOfJustice = 25825,
	pinkPowerRising = 25826,
	pinkPowerPact = 25827,
	pinkPowerSuperstar = 25828,
	eskaladesGift1 = 25890,
	termsAndConditionsLink = 6610,
}

-- Check.img 25837 end infoex: QR 25838 at least 5
angelicBuster.kRechargeChallengeCount = 5

angelicBuster.field = {
	pantheon = kaiser.field.pantheon,
	lovelyBusterSuite = 400000002,
}

angelicBuster.npc = {
	cartalion = kaiser.npc.cartalion,
	velderoth = kaiser.npc.velderoth,
	eskalade = kaiser.npc.eskalade,
	jewel = 3000022,
	mapleMailbox = 9010023,
}

-- Agent of Justice, Pink Angel and Battleground Idol by the advancements, Superstar by 25828's act
angelicBuster.medal = {
	agentOfJustice = 1142496,
	pinkAngel = 1142497,
	battlegroundIdol = 1142498,
	superstar = 1142499,
}

-- The Soul Rings, one per job, worn in the sub weapon slot
angelicBuster.ring = {
	pink = 1352601,
	purple = 1352602,
	blue = 1352603,
	green = 1352604,
}

angelicBuster.skill = {
	soulBuster = 60011216,
	grapplingHeart = 60011218,
	termsAndConditions = 60011219,
	dayDreamer = 60011220,
	hyperCoordinate = 60011221,
	dressUp = 60011222,
	termsAndConditionsLink = 80001155,
}

local skill = angelicBuster.skill

-- The skills a new Angelic Buster holds at creation, at level 1
angelicBuster.creationSkills = { skill.soulBuster, skill.grapplingHeart, skill.dayDreamer, skill.hyperCoordinate, skill.dressUp }

export type Advancement = {
	quest: number,
	job: number,
	nextJob: number,
	medal: number,
	ring: number,
}

local job = angelicBuster.job
local medal = angelicBuster.medal
local ring = angelicBuster.ring

-- The jobs in advancement order, a stage per entry
local stages = { job.beginner, job.angelicBuster1, job.angelicBuster2, job.angelicBuster3, job.angelicBuster4 }
local soulRings = { ring.pink, ring.purple, ring.blue, ring.green }

angelicBuster.advancements = {
	[angelicBuster.quest.agentOfJustice] = {
		quest = angelicBuster.quest.agentOfJustice,
		job = job.angelicBuster1,
		nextJob = job.angelicBuster2,
		medal = medal.agentOfJustice,
		ring = ring.purple,
	},
	[angelicBuster.quest.pinkPowerRising] = {
		quest = angelicBuster.quest.pinkPowerRising,
		job = job.angelicBuster2,
		nextJob = job.angelicBuster3,
		medal = medal.pinkAngel,
		ring = ring.blue,
	},
	[angelicBuster.quest.pinkPowerPact] = {
		quest = angelicBuster.quest.pinkPowerPact,
		job = job.angelicBuster3,
		nextJob = job.angelicBuster4,
		medal = medal.battlegroundIdol,
		ring = ring.green,
	},
} :: { [number]: Advancement }

angelicBuster.player = { playerSpeaks = true }

function angelicBuster.stageOf(jobId: number): number?
	for stage, stageJob in stages do
		if stageJob == jobId then
			return stage
		end
	end
	return nil
end

function angelicBuster.eskalade(npc: Npc): Npc
	return npc:speaker(angelicBuster.npc.eskalade)
end

local function isSoulRing(itemId: number): boolean
	return table.find(soulRings, itemId) ~= nil
end

-- A talk-only quest of the line: started if needed, then completed
function angelicBuster.completeTalk(quest: Quest): boolean
	if quest.state == angelicBuster.kCompleted then
		return true
	end
	if quest.state == angelicBuster.kNotStarted and not quest:forceStart() then
		return false
	end
	return quest:forceComplete()
end

-- wearNewEquip deletes the worn ring, so a new copy of that unchangeable ring goes to the inventory
local function wearRing(user: User, nextRing: number)
	local worn = user:wornItemFor(nextRing)
	if worn ~= 0 and not isSoulRing(worn) then
		user:exchange({ [nextRing] = 1 })
		return
	end
	if not user:wearNewEquip(nextRing) then
		user:exchange({ [nextRing] = 1 })
		return
	end
	if worn ~= 0 and worn ~= nextRing then
		user:exchange({ [worn] = 1 })
	end
end

-- Idempotent: a job already past the step only completes the quest
function angelicBuster.advance(npc: Npc, user: User, quest: Quest, step: Advancement): boolean
	if quest.state == angelicBuster.kCompleted then
		return true
	end
	local stage = angelicBuster.stageOf(user.job)
	local stepStage = angelicBuster.stageOf(step.job)
	if stage == nil or stepStage == nil or stage < stepStage then
		log(`[AngelicBuster] {user.name} job {user.job} cannot take advancement {quest.id} from job {step.job}`)
		npc:sayOk("Not so fast, sweetheart. Our bond isn't ready for this yet.")
		return false
	end
	if stage > stepStage then
		return angelicBuster.completeTalk(quest)
	end
	if not user:canExchange({ [step.medal] = 1, [step.ring] = 1 }) then
		npc:sayOk("Make room for two items in your Equip inventory first. I have something shiny for you.")
		return false
	end
	if quest.state == angelicBuster.kNotStarted and not quest:forceStart() then
		npc:sayOk("Not so fast, sweetheart. Our bond isn't ready for this yet.")
		return false
	end
	if not user:setJob(step.nextJob) then
		log(`[AngelicBuster] {user.name} could not become job {step.nextJob} for quest {quest.id}`)
		return false
	end
	if not quest:forceComplete() then
		log(`[AngelicBuster] {user.name} became job {step.nextJob} but quest {quest.id} did not complete`)
		return false
	end
	user:exchange({ [step.medal] = 1 })
	wearRing(user, step.ring)
	return true
end

return angelicBuster
