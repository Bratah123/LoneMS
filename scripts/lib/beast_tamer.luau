--!strict
-- The Beast Tamer (job 11212) ids the quest-line libraries share
local beastTamer = {}

beastTamer.kNotStarted = 0
beastTamer.kStarted = 1
beastTamer.kCompleted = 2

-- The class never changes job: every quest from 59000 on demands 11212
beastTamer.job = 11212

beastTamer.field = {
	stumpTown = 866000000,
	henesys = 100000000,
}

-- The quests one arc ends and the next arc demands
beastTamer.quest = {
	toStumpTown = 59020,
	kingKoboldKnockout = 59052,
	kobolds = 59054,
	storyOfHeroes = 59061,
	toHenesys = 59065,
	ekaPower = 59030,
	summoningArby = 59031,
	unlockingTheBeast = 59326,
	tamingTheBeast = 59327,
	unleashingTheBeast = 59328,
	channelingFort = 59330,
	channelingLai = 59331,
	channelingEka = 59332,
	channelingArby = 59333,
}

-- QuestEx 59334: the key a mode writes on its first use starts its medal quest
beastTamer.modeRecord = 59334

beastTamer.mode = {
	bear = 110001501,
	snowLeopard = 110001502,
	hawk = 110001503,
	cat = 110001504,
}

beastTamer.medal = {
	sproutGuardian = 1142673,
	treeFairy = 1142674,
	forestProtector = 1142675,
	channelingFort = 1142676,
	channelingLai = 1142677,
	channelingEka = 1142678,
	channelingArby = 1142679,
}

beastTamer.npc = {
	arby = 9390300,
	fort = 9390301,
	lai = 9390302,
	eka = 9390303,
	woodrock = 9390312,
}

function beastTamer.isBeastTamer(user: User): boolean
	return user.job == beastTamer.job
end

-- TryDoingBeastTamerCtrlAttack 0x15056C0 per mode, Skill.wz req level 10 / 10 / 30 / 50
beastTamer.modeAttack = {
	bear = 112000000,
	snowLeopard = 112100000,
	hawk = 112110003,
	cat = 112120000,
}

-- Teaches a mode skill once; the four modes are Skill.wz maxLevel 1
function beastTamer.teachMode(user: User, skill: number)
	if user:skillLevel(skill) == 0 then
		user:teachSkill(skill, 1, 1)
	end
end

-- Below its req level no SP can buy a mode's Ctrl attack, so its unlock gives one level
function beastTamer.teachModeAttack(user: User, skill: number)
	if user:skillLevel(skill) == 0 then
		user:teachSkill(skill, 1)
	end
end

return beastTamer
