--!strict
-- Dolphin's Kenta in Danger party quest (PQuest.img 1214, kenta): the fields, mobs, items, rules and lines its scripts share
local kenta = {}

kenta.event = "kenta"
kenta.pquest = 1214

kenta.field = {
	guestHouse = 910002000,
	exit = 923040000,
	sea1 = 923040100,
	sea2 = 923040200,
	cave1 = 923040300,
	cave2 = 923040400,
}

kenta.npc = {
	kenta = 9020004,
	leave = 9020007,
}

kenta.item = {
	airBubble = 2022040,
	pianusScale = 4001535,
	goggles = 1022175,
}

kenta.mob = {
	kenta = 9300460,
	pianusRight = 9300461,
	pianusLeft = 9300468,
	bloodyBoom = 9300448,
	summonedBoom = 9300469,
}

kenta.stage = {
	bubbles = 2,
	defence = 3,
	pianus = 4,
}

-- QuestInfo 1214: 20 Air Bubbles, then the top portal
kenta.bubblesNeeded = 20

-- QuestInfo 1214: protect Kenta for 3 minutes
kenta.defenceSeconds = 180
kenta.waveSeconds = 15
-- No wave spawns while the cave holds this many live mobs (its 16 Map.wz mobs and Kenta count)
kenta.waveMobCap = 30
kenta.wavePerSide = 2
-- Every this many waves also brings one Bloody Boom per side
kenta.boomEvery = 4
-- The cave's own Map.wz templates, one per wave in turn
kenta.waveMobs = { 9300462, 9300444, 9300463, 9300445, 9300443 }

-- The middle platform of 923040300 (footholds 84-92, y 745-756) beside the sp portals
kenta.kentaSpot = { x = 140, y = 745 }
kenta.waveSpots = { { x = 40, y = 754 }, { x = 250, y = 751 } }

-- 923040400's floor is y 168 from x -1362 to 732; each noFlip Pianus faces the middle from its side
kenta.pianusSpots = {
	{ mob = 9300468, x = -950, y = 168 },
	{ mob = 9300461, x = 500, y = 168 },
}
kenta.caveKentaSpot = { x = -60, y = 168 }

-- The hidden Kenta 9020007's Map.wz life spot (hide 1) in each Dangerous Sea and Cave 1
kenta.leaveSpot = {
	[923040100] = { x = 302, y = 1805 },
	[923040200] = { x = 359, y = 1745 },
	[923040300] = { x = 658, y = 1690 },
}

kenta.finalExpPercent = 5
-- No v162 price: Hidden Street's GMS list gives 100 scales for the older Kenta's Goggles
kenta.gogglesPrice = 100
-- QuestEx 1214 have: the quest window's #jhave# reads Acquire above 0
kenta.recordHave = "have"

-- The LP 186 FloatNotice art: index 63, the Kenta art by the v176 enum (not seen in game)
kenta.notice = { type = 63, ms = 7000 }

-- LevelUpGuide 25: the objective of each stage, by field
kenta.stageNotice = {
	[923040100] = "Defeat the monsters threatening Kenta.",
	[923040200] = "Defeat the monsters and get 20 Air Bubbles for Kenta before he drowns.",
	[923040300] = "Protect Kenta from the enraged sea creatures for 3 minutes.",
	[923040400] = "Defeat Pianus inside the Dangerous Cave to help Kenta's research.",
}
kenta.readyLine = "Protect Kenta from the sea creatures for 3 minutes. Talk to him when your party is ready."
kenta.defendLine = "Protect Kenta from the sea creatures for 3 minutes!"
kenta.drownedLine = "Kenta has drowned... The sea creatures were too much for him."
kenta.safeLine = "Kenta is safe! Talk to him to go deeper into the cave."
kenta.onePianusLine = "One Pianus is down!"
kenta.pianusDownLine = "Both Pianus are defeated! Pick up the Pianus Scales, then talk to Kenta to leave."

-- Leaves the run (warping the whole party out) or any Kenta field for the exit map after a yes
function kenta.askLeave(speaker: Npc, user: User)
	if user.partyQuest ~= nil then
		require("lib/party_quest").askQuit(speaker, user)
		return
	end
	if speaker:askYesNo("Do you want to leave?") then
		user:warp(kenta.field.exit)
	end
end

return kenta
