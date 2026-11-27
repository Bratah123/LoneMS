--!strict
-- The Ice Knight's Curse (PQuest.img 1218, ice_knight_pq): shared ids, coordinates, lines, rewards and NPC helpers
local iceKnightPq = {}

iceKnightPq.event = "ice_knight_pq"
iceKnightPq.pquest = 1218

iceKnightPq.field = {
	guestHouse = 910002000,
	exitRoom = 932000000,
	stage1 = 932000100,
	stage2 = 932000200,
	bossRoom = 932000300,
	revive = 932000400,
}

iceKnightPq.stageField = {
	932000100,
	932000200,
	932000300,
}

iceKnightPq.npc = {
	jun = 2159017,
	von = 2159018,
	iceman = 2159019,
}

iceKnightPq.mob = {
	escortIceman = 9300438,
	whiteFang = 9300439,
	hector = 9300440,
	cursedIceman = 9300441,
	iceKnight = 9300442,
}

iceKnightPq.item = {
	fragment = 4001529,
	shoulder = 1152127,
	crampons = 1072819,
}

-- Map.wz nodeInfo start node of each stage, where the escort Iceman spawns
iceKnightPq.escortSpawn = {
	[932000100] = { x = -2022, y = 82 },
	[932000200] = { x = -2793, y = 82 },
	[932000300] = { x = 485, y = 142 },
}

-- 932000300 nodeInfo end node 1, the cursed Iceman's spot when the escort has no position
iceKnightPq.bossRoomEnd = { x = -103, y = 142 }
-- 932000300 nodeInfo node 2, on the floor between the walk's two ends
iceKnightPq.junSpot = { x = 218, y = 142 }

iceKnightPq.proximity = {
	radius = 600,
	checkSeconds = 5,
	abandonSeconds = 30,
}

-- The boss room swap waits for the next timer drain, after the escort walk has finished
iceKnightPq.bossSwapSeconds = 1

iceKnightPq.clearFragments = 2
iceKnightPq.partyPoints = 100
iceKnightPq.stageExp = { 3, 4, 8 }

-- UIWindow.img/FloatNotice/62 (KessokuMS IceKnight_1)
iceKnightPq.notice = { type = 62, ms = 7000 }

iceKnightPq.line = {
	stage1 = "Escort the Iceman through the forest. Do not let him fall, and stay close to him!",
	stage2 = "The Ice Curse Forest is near. Keep the Iceman safe.",
	revive = "Take the portal to return to your party.",
	walkIn = "Jun... the curse is taking hold again!",
	icemanPhase = "The curse has consumed Jun! Defeat the Iceman!",
	knightPhase = "The Ice Knight reveals himself!",
	cleared = "The curse is lifted! Talk to Jun.",
	abandonWarn = "Stay close to the Iceman! If you leave him for 30 seconds, you will fail.",
	abandoned = "You left the Iceman alone for too long! The party quest has failed.",
	icemanDied = "The Iceman has fallen...",
}

-- The boss room line for a member who enters it, by the run's boss phase
iceKnightPq.bossRoomLine = {
	walk = iceKnightPq.line.walkIn,
	iceman = iceKnightPq.line.icemanPhase,
	knight = iceKnightPq.line.knightPhase,
	done = iceKnightPq.line.cleared,
}

export type RewardEntry = {
	item: number,
	price: number,
	haveKey: string,
}

-- QuestEx 1218 have0 sits beside 1152127 and have1 beside 1072819 in QuestInfo 1218
iceKnightPq.rewards = {
	{ item = 1072819, price = 10, haveKey = "have1" },
	{ item = 1152127, price = 20, haveKey = "have0" },
} :: { RewardEntry }

function iceKnightPq.enter(npc: Npc, user: User)
	local partyQuest = require("lib/party_quest")
	partyQuest.start(npc, user, iceKnightPq.event)
end

function iceKnightPq.explain(npc: Npc, user: User)
	npc:sayNext(
		"Jun was playing hide and seek in the Dangerous Forest when the #bIce Knight#k cursed him. Now he is frozen into an Iceman, and the curse grows stronger the deeper he goes."
	)
	npc:sayOk(
		`A party of #b2 to 6 adventurers of level 90 or above#k must escort the Iceman through the forest, staying close and keeping the White Fangs and Hectors off him, then defeat the #bIce Knight#k, all within 20 minutes. Each clear awards #b{iceKnightPq.clearFragments} #t{iceKnightPq.item.fragment}#s#k. A party may enter {user:partyQuestLimit(iceKnightPq.event)} times a day.`
	)
end

function iceKnightPq.exchange(npc: Npc, user: User)
	local fragment = iceKnightPq.item.fragment
	local choices: { string } = {}
	for _, reward in iceKnightPq.rewards do
		table.insert(choices, `#i{reward.item}# #t{reward.item}# ({reward.price} #t{fragment}#s)`)
	end
	local choice = npc:askMenu(
		`The Ice Knight's power lingers in every #t{fragment}#. Bring them to me and I will trade you his gear. You currently hold #b{user:itemCount(fragment)}#k.#b`,
		choices
	)
	local reward = iceKnightPq.rewards[choice + 1]
	if reward == nil then
		return
	end
	if user:itemCount(fragment) < reward.price then
		npc:sayOk(`You need #b{reward.price} #t{fragment}#s#k.`)
		return
	end
	if not user:exchange({ [fragment] = -reward.price, [reward.item] = 1 }) then
		npc:sayOk("Make some room in your Equip inventory first.")
		return
	end
	user:quest(iceKnightPq.pquest):setEx(reward.haveKey, "1")
	npc:sayOk(`Here is your #t{reward.item}#. Thank you for helping Jun!`)
end

return iceKnightPq
