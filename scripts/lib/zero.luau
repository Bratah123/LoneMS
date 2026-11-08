--!strict
-- Zero: the jobs, fields, NPCs and quests the scripts share, and the story skip talk
local zero = {}

zero.kNotStarted = 0
zero.kStarted = 1
zero.kCompleted = 2

zero.job = {
	zeroJr = 10000,
	zero1 = 10100,
	zero2 = 10110,
	zero3 = 10111,
	zero4 = 10112,
}

zero.field = {
	henesys = 100000000,
	zeroTemple = 320000000,
}

zero.npc = {
	mapleAdministrator = 9010000,
	lazuli = 2400010,
}

zero.skill = {
	dualCombat = 100001270,
	templeRecall = 100001262,
	divineForce = 100001263,
	divineSpeed = 100001264,
}

zero.quest = {
	shadowvale = 40900,
	lapisLazuli = 40905,
}

-- QuestEx of Shadowvale (40900): the story skip talk already shown
zero.skipTalkKey = "storySkip"
local shown = "1"

function zero.isZero(user: User): boolean
	local job = user.job
	return job == zero.job.zeroJr
		or job == zero.job.zero1
		or job == zero.job.zero2
		or job == zero.job.zero3
		or job == zero.job.zero4
end

function zero.skipTalkShown(user: User): boolean
	return user:questEx(zero.quest.shadowvale, zero.skipTalkKey) == shown
end

local skipPages = {
	"Welcome, #b#h0##k. On this server the #bZero story is skipped#k: you begin at #blevel 101#k in #b#m100000000##k, with every chapter of Alpha and Beta's journey already behind you.",
	"#bAlpha#k and #bBeta#k fight as one. Use a skill of the form that is standing by and the two of you #bTag#k, switching places. Right after a Tag, the other form can #bAssist#k with its own strike.",
	"Zero's skills spend #bTime Force#k instead of MP. It refills on its own over time, and the form on standby recovers its Time Force twice as fast, so tag often.",
	"#bTemple Recall#k takes you to #bZero's Temple#k at any time. From the temple, the #bTime Gate#k leads to the #bMirror World#k towns and their dungeons, all of them open to you already.",
	"Your weapons, #bLazuli#k and #bLapis#k, are one pair. Open the #bWeapon#k window from your equipment to upgrade them; it costs mesos and #bWP#k, which you earn by hunting in the Mirror World.",
}

-- The skip talk, shown by the Maple Administrator and on the first visit to Henesys
function zero.storySkipTalk(user: User, npc: Npc)
	user:quest(zero.quest.shadowvale):setEx(zero.skipTalkKey, shown)
	for index, page in skipPages do
		if index == 1 then
			npc:sayNext(page)
		elseif index == #skipPages then
			npc:sayOk(page)
		else
			npc:sayNextPrev(page)
		end
	end
end

return zero
