--!strict
-- Resurrection of the Hoblin King (PQuest.img 1209, shammos): shared ids, coordinates, rewards and exchange menu
local shammos = {}

shammos.event = "shammos"
shammos.pquest = 1209

shammos.field = {
	guestHouse = 910002000,
	guestHouseAdvanced = 910002020,
	chiefResidence = 211000001,
	solitaryRoom = 211000002,
	lobby = 921120000,
	result = 921120001,
	iceCliff = 921120700,
	stage1 = 921120005,
	stage2 = 921120100,
	stage3 = 921120200,
	stage4 = 921120300,
	grave = 921120400,
}

shammos.stageField = {
	921120005,
	921120100,
	921120200,
	921120300,
}

shammos.npc = {
	original = 2022003,
	lobby = 2022005,
	hidden = 2022006,
	potion = 2022007,
	stage1 = 2022009,
}

shammos.mob = {
	shammos = 9300275,
	hector = 9300276,
	eliteHoblin = 9300277,
	eliteGreenHoblin = 9300278,
	combatHoblin = 9300279,
	ferociousHoblin = 9300280,
	rex = 9300281,
	rexDummy = 9300283,
}

shammos.hostileMobs = {
	9300276,
	9300277,
	9300278,
	9300279,
	9300280,
	9300283,
}

shammos.item = {
	emptyBottle = 4032649,
	glacialWater = 2022698,
	heatBag = 4032650,
	mark = 4001530,
	greenEarrings = 1032102,
	redEarrings = 1032103,
	blueEarrings = 1032104,
	hyenaCoupon = 2430335,
}

shammos.skill = {
	rexHyena = 80001319,
}

shammos.reactor = {
	bossLex = "bossLex",
	bossLexBroken = 1,
}

shammos.session = {
	resultKey = "escort_result",
	failValue = "fail",
}

-- Map.wz nodeInfo start coordinates for 9300275 Shammos in Stages 2-4
shammos.escortSpawn = {
	[921120100] = { x = -398, y = 142 },
	[921120200] = { x = 144, y = -758 },
	[921120300] = { x = -452, y = 162 },
}

-- Map.wz reactor bossLex spot in 921120300
shammos.rexSpawn = { x = 350, y = 168 }

-- Map.wz spot of 2022007 Glacial Water at the top of 921120700 Ice Cliff
shammos.potionSpot = { x = 3013, y = -1432, reachX = 250, reachY = 120 }

shammos.proximity = {
	radius = 600,
	checkSeconds = 5,
	abandonSeconds = 30,
}

-- Stage 4 path [0, 1, 6, 4, 5, 11, 9, 8, 10]: index 3 is node key 4 at (424, 162)
shammos.stage4 = {
	sealNodeIndex = 3,
	breakSealSeconds = 1,
	spawnRexSeconds = 3,
}

shammos.clearMarks = 5
shammos.partyPoints = 100
shammos.stageExp = { 3, 5, 5, 12 }

-- UIWindow.img/FloatNotice/45 (Shammos portrait)
shammos.notice = { type = 45, ms = 5000 }

shammos.line = {
	stage1 = "Defeat all the monsters in Ice Ravine 1, then talk to Shammos to move on!",
	stage2 = "Escort Shammos across Ice Ravine 2 and keep the Hoblins off him!",
	stage3 = "Escort Shammos through Ice Ravine 3 to the Ancient Ice Cave!",
	stage4 = "Follow Shammos to the seal of Rex in the Ancient Ice Cave!",
	abandonWarn = "Come to my side! If you stay away for 30 seconds, you will fail!",
	sealBroken = "Shammos broke the seal! Defeat Rex the Hoblin King!",
	rexDown = "Rex is defeated! Claim your rewards and leave through the exit portal.",
	shammosDied = "Shammos fell! The expedition has failed.",
	abandoned = "You left Shammos alone for too long! The expedition has failed.",
}

export type RewardEntry = {
	item: number,
	price: number,
	haveKey: string,
	isCoupon: boolean,
}

-- QuestEx 1209 have0-have3 drive QuestInfo #jhave0#-#jhave3#
shammos.rewards = {
	{ item = 1032102, price = 20, haveKey = "have0", isCoupon = false },
	{ item = 1032103, price = 20, haveKey = "have1", isCoupon = false },
	{ item = 1032104, price = 20, haveKey = "have2", isCoupon = false },
	{ item = 2430335, price = 300, haveKey = "have3", isCoupon = true },
} :: { RewardEntry }

function shammos.isGuestHouse(fieldId: number): boolean
	return fieldId == shammos.field.guestHouse or fieldId == shammos.field.guestHouseAdvanced
end

function shammos.enter(npc: Npc, user: User)
	local partyQuest = require("lib/party_quest")
	local result, line = user:checkPartyQuest(shammos.event)
	if result == "notLeader" then
		npc:sayOk("Only your party leader may ask me to lead the way into the Ice Ravine.")
		return
	end
	if result == "memberRule" and type(line) == "string" then
		npc:sayOk(line)
		return
	end
	if result ~= "ok" then
		npc:sayOk(partyQuest.refusal(result))
		return
	end
	user:createInstance(shammos.event, nil, true)
end

function shammos.explain(npc: Npc, user: User)
	npc:sayNext(
		"Rex the Hoblin King is sealed deep inside the Ice Ravine. I need a party of #b2 to 6 adventurers of level 150 or above#k to escort me to the seal."
	)
	npc:sayOk(
		`Clear Ice Ravine 1, stay close while escorting me through Ice Ravine 2 and 3, and defeat #bRex#k in the Ancient Ice Cave, all within 20 minutes. Each clear awards #b{shammos.clearMarks} #t{shammos.item.mark}#s#k to trade for Rex's Earrings or Rex's Hyena. A party may enter {user:partyQuestLimit(shammos.event)} times a day.`
	)
end

function shammos.exchange(npc: Npc, user: User)
	local mark = shammos.item.mark
	local choices: { string } = {}
	for _, reward in shammos.rewards do
		table.insert(choices, `#i{reward.item}# #t{reward.item}# ({reward.price} #t{mark}#s)`)
	end
	local choice = npc:askMenu(
		`Bring me #t{mark}#s and I will trade you Rex's treasures. You currently hold #b{user:itemCount(mark)}#k.#b`,
		choices
	)
	local reward = shammos.rewards[choice + 1]
	if reward == nil then
		return
	end
	if reward.isCoupon then
		if user:skillLevel(shammos.skill.rexHyena) > 0 then
			npc:sayOk("You already know the #bRex's Hyena#k riding skill.")
			return
		end
		if user:hasItem(reward.item) then
			npc:sayOk(`You already carry a #t{reward.item}#. Use it from your Use inventory first.`)
			return
		end
	end
	if user:itemCount(mark) < reward.price then
		npc:sayOk(`I need #b{reward.price} #t{mark}#s#k for #t{reward.item}#.`)
		return
	end
	if not user:exchange({ [mark] = -reward.price, [reward.item] = 1 }) then
		local tab = if reward.isCoupon then "Use" else "Equip"
		npc:sayOk(`Make some room in your {tab} inventory first.`)
		return
	end
	user:quest(shammos.pquest):setEx(reward.haveKey, "1")
	npc:sayOk(`Here is your #t{reward.item}#. Use it well!`)
end

return shammos
