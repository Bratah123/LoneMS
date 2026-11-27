--!strict
local boss = require("lib/boss")

local princessNo = {}

type Point = { x: number, y: number }

type SecondaryUpgrade = {
	className: string,
	jobs: { number },
	from: { number },
	to: number,
}

local GROUP = "princess_no"

local PLAZA = 811000999
local FLOOR_1 = 811000100
local FLOOR_2 = 811000200
local FLOOR_3 = 811000300
local FLOOR_4 = 811000400
local BOSS_ROOM = 811000500
local REWARD_ROOM = 811000600

princessNo.field = {
	plaza = PLAZA,
	floor1 = FLOOR_1,
	floor2 = FLOOR_2,
	floor3 = FLOOR_3,
	floor4 = FLOOR_4,
	bossRoom = BOSS_ROOM,
	rewardRoom = REWARD_ROOM,
}

princessNo.npc = {
	ayame = 9130100,
	rewardAyame = 9130121,
}

princessNo.quest = {
	willOfTheFivePlanets = 58955,
}

princessNo.item = {
	copperBox = 2432753,
	silverBox = 2432754,
	goldBox = 2432755,
	effectCoupon = 2432758,
	effect = 5010126,
	shogunToken = 4009262,
}

local MIKAGAMI = 9450004
local RENKA = 9450010
local LIGHTNING_SEAL_ORB = 9450012
local INACTIVE_OURA_SHOGUN = 9450013
local OURA_SHOGUN_FIRST = 9450014
local MIROKU = 9450020
local PRINCESS_NO = 9450022

local SHOGUN_SUMMON_REACTOR = 8650015
local SHOGUN_SUMMON_REACTOR_STATE = 1

local ORB_COUNT = 5
local SWORDSMEN_PER_WAVE = 8
local EELS_PER_ORB = 5
local SINGLE_DROP = 1

local BOSS_STAGE = 5
local RUN_SECONDS = 30 * 60
local RUN_DEATH_COUNT = 20
local ENTER_CHOICE = 0
local NEXT_FLOOR_FIELDS = { FLOOR_2, FLOOR_3, FLOOR_4, BOSS_ROOM }
local LEVEL_MIN = 140
local MEMBER_MIN = 1
local MEMBER_MAX = 6
local SILVER_BOX_CLEARS = 2
local GOLD_BOX_CLEARS = 3

local EXIT_PORTAL = "Pt01"
local EXIT_GATE_OBJ = "Pt01gate"
local FLOOR_CLEAR_SCREEN = "aswan/clear"

local RARE_POTENTIAL_GRADE = 1
local SHOGUN_FALLBACK_TIMER = "shogunToken"
local SHOGUN_TOKEN_TIMER = "dropToken"

princessNo.text = {
	enterIntro = "This is where the real deal is, Princess No. You need to be in a party, and the party leader must talk to me.",
	enterLevel = `All party members also have to be Lv. {LEVEL_MIN} or higher.`,
	enterAsk = "Now, shall we go rid the world of Princess No?",
	enterChoices = { "Enter to defeat Princess No.", "No, I don't want to." },
	entering = "Entering Hieizan Temple Plaza to defeat Princess No.",
	notLeader = "Please have your party leader speak to me.",
	leave = "Would you like to leave Hieizan Temple?",
	mikagami = "Princess No's monster has been summoned!",
	swordsmanWave = function(className: string): string
		return `Oda Swordsmen have been summoned because of the {className} power.`
	end,
	renka = "You must defeat Renka to proceed to the next floor.",
	floor3 = "Protect the Seal Orb from Oura Shogun's summoned eels. He will get stronger each time the orb breaks.",
	miroku = "Miroku is here. Watch out!",
	nextFloor = "Going to the next floor.",
	cleared = "Princess No's ambitions have ended at Hieizan.",
	reward = function(box: number): string
		return `Thank you for defeating Princess No for me. Here is something I got to thank you! Take this #b#t{box}##k. Once you receive this gift, I'll send you to Hieizan Temple Plaza. Do you want it now?`
	end,
	rewardTaken = "You have already received your reward.",
	rewardUseFull = "Make room in your Use inventory first.",
	rewardOutsideRun = "Princess No's ritual still holds this temple. Defeat her first.",
	portalNotOpen = "The portal is not open yet.",
	boxNoRoom = "Make room in your inventory first.",
	effectCouponNoRoom = "Make room in your Cash inventory first.",
}

princessNo.mode = {
	expedition = {
		key = "expedition",
		label = "Princess No Expedition",
		menuChoice = "Princess No Expedition (Level %d and above)",
		event = "princess_no",
		difficulty = 1,
		entrance = PLAZA,
		fields = { FLOOR_1, FLOOR_2, FLOOR_3, FLOOR_4, BOSS_ROOM, REWARD_ROOM },
		returnField = PLAZA,
		mikagami = { x = 378, y = -563 },
		swordsmanWaves = { 9450006, 9450007, 9450008, 9450009 },
		swordsmanWaveClasses = { "Magician", "Bowman", "Thief", "Pirate" },
		wavePoints = {
			{ x = -374, y = -5 },
			{ x = 370, y = -148 },
			{ x = -336, y = -299 },
			{ x = 310, y = -498 },
		},
		waveSpacing = 50,
		renka = { x = 260, y = 145 },
		orbPoints = {
			{ x = -417, y = -28 },
			{ x = -417, y = -263 },
			{ x = 505, y = -261 },
			{ x = 505, y = -26 },
			{ x = 60, y = -28 },
		},
		eels = { 9450011, 9450043, 9450046, 9450045, 9450044 },
		inactiveShogun = { x = 37, y = -263 },
		shogun = { x = 50, y = 145 },
		shogunFallbackSeconds = 60,
		shogunTokenSlackSeconds = 5,
		miroku = { x = 142, y = 145 },
	} :: boss.Mode,
}

local modes: { boss.Mode } = { princessNo.mode.expedition }
princessNo.modes = modes

princessNo.partyQuest = {
	levelMin = LEVEL_MIN,
	memberMin = MEMBER_MIN,
	memberMax = MEMBER_MAX,
	entryFields = { PLAZA },
	leaderOnly = true,
	closeBelowMin = false,
	pullParty = false,
	rejoin = false,
	timeLimit = RUN_SECONDS,
	showClock = true,
}

local function floorStage(fieldId: number, nextFieldId: number, exp: number, clear: { [string]: any }): { [string]: any }
	return {
		field = fieldId,
		clear = clear,
		exp = exp,
		clearScreen = FLOOR_CLEAR_SCREEN,
		exit = { portal = EXIT_PORTAL, to = nextFieldId },
		gateObjs = { EXIT_GATE_OBJ },
	}
end

princessNo.stages = {
	floorStage(FLOOR_1, FLOOR_2, 2520000, { kind = "killCount", mobs = { [MIKAGAMI] = 1 } }),
	floorStage(FLOOR_2, FLOOR_3, 3520000, { kind = "killCount", mobs = { [RENKA] = 1 } }),
	floorStage(FLOOR_3, FLOOR_4, 4520000, {
		kind = "killTotal",
		count = 1,
		mobs = { 9450014, 9450015, 9450016, 9450017, 9450018, 9450019 },
	}),
	floorStage(FLOOR_4, BOSS_ROOM, 5520000, { kind = "killCount", mobs = { [MIROKU] = 1 } }),
	floorStage(BOSS_ROOM, REWARD_ROOM, 6520000, { kind = "script" }),
	{ field = REWARD_ROOM, reward = true, showClock = false },
}

local function spawnAt(instance: Instance, fieldId: number, templateId: number, point: Point, count: number?)
	instance:spawnMobs(fieldId, templateId, point.x, point.y, count)
end

local function spawnRow(instance: Instance, fieldId: number, templateId: number, center: Point, count: number, spacing: number)
	local firstX = center.x - math.floor((count - 1) * spacing / 2)
	for index = 0, count - 1 do
		spawnAt(instance, fieldId, templateId, { x = firstX + index * spacing, y = center.y })
	end
end

local function floorEmpty(instance: Instance, fieldId: number): boolean
	return instance:field(fieldId) ~= nil and instance:mobCount(fieldId) == 0
end

local function tellFloor(instance: Instance, fieldId: number, text: string)
	local floor = instance:field(fieldId)
	if floor == nil then
		return
	end
	for _, member in floor:users() do
		instance:staticScreenMessage(member.id, text)
	end
end

local function spawnMikagami(instance: Instance, mode: boss.Mode)
	local state = instance.state
	if state.mikagami or not floorEmpty(instance, FLOOR_1) then
		return
	end
	state.mikagami = true
	spawnAt(instance, FLOOR_1, MIKAGAMI, mode.mikagami)
	tellFloor(instance, FLOOR_1, princessNo.text.mikagami)
end

local function spawnNextSwordsmen(instance: Instance, mode: boss.Mode)
	local state = instance.state
	if state.renka or not floorEmpty(instance, FLOOR_2) then
		return
	end
	local waves: { number } = mode.swordsmanWaves
	local spawned: number = state.swordsmanWaves or 0
	if spawned < #waves then
		state.swordsmanWaves = spawned + 1
		local templateId = waves[spawned + 1]
		spawnRow(instance, FLOOR_2, templateId, mode.wavePoints[spawned + 1], SWORDSMEN_PER_WAVE, mode.waveSpacing)
		local classes: { string } = mode.swordsmanWaveClasses
		tellFloor(instance, FLOOR_2, princessNo.text.swordsmanWave(classes[spawned + 1]))
		return
	end
	state.renka = true
	spawnAt(instance, FLOOR_2, RENKA, mode.renka)
	tellFloor(instance, FLOOR_2, princessNo.text.renka)
end

local function summonShogun(instance: Instance, mode: boss.Mode, cause: string)
	local state = instance.state
	if state.shogun or instance:field(FLOOR_3) == nil then
		return
	end
	state.shogun = true
	local broken = math.clamp(ORB_COUNT - instance:mobCount(FLOOR_3, LIGHTNING_SEAL_ORB), 0, ORB_COUNT)
	instance:removeMobs(FLOOR_3)
	instance:cancelTimer(SHOGUN_FALLBACK_TIMER)
	instance:cancelTimer(SHOGUN_TOKEN_TIMER)
	local shogun = OURA_SHOGUN_FIRST + broken
	spawnAt(instance, FLOOR_3, shogun, mode.shogun)
	log(`[Instance {instance.id}] princess_no: Oura Shogun {shogun} summoned by {cause} with {broken} orbs broken`)
end

local function startTokenTimer(instance: Instance, mode: boss.Mode)
	local seconds = mobDropItemPeriod(INACTIVE_OURA_SHOGUN)
	if seconds <= 0 then
		log(`[Instance {instance.id}] princess_no: mob {INACTIVE_OURA_SHOGUN} has no dropItemPeriod, so only the fallback summons Oura Shogun`)
		instance:setTimer(SHOGUN_FALLBACK_TIMER, mode.shogunFallbackSeconds)
		return
	end
	instance:setTimer(SHOGUN_TOKEN_TIMER, seconds)
	instance:setTimer(SHOGUN_FALLBACK_TIMER, seconds + mode.shogunTokenSlackSeconds)
end

local function startOrbDefence(instance: Instance, mode: boss.Mode)
	local state = instance.state
	if state.orbDefence or not floorEmpty(instance, FLOOR_3) then
		return
	end
	state.orbDefence = true
	local eels: { number } = mode.eels
	for index, point: Point in mode.orbPoints do
		spawnAt(instance, FLOOR_3, LIGHTNING_SEAL_ORB, point)
		spawnAt(instance, FLOOR_3, eels[index], point, EELS_PER_ORB)
	end
	spawnAt(instance, FLOOR_3, INACTIVE_OURA_SHOGUN, mode.inactiveShogun)
	startTokenTimer(instance, mode)
	tellFloor(instance, FLOOR_3, princessNo.text.floor3)
end

local function dropShogunToken(instance: Instance, mode: boss.Mode)
	local state = instance.state
	local floor = instance:field(FLOOR_3)
	if state.shogun or floor == nil or instance:mobCount(FLOOR_3, INACTIVE_OURA_SHOGUN) == 0 then
		return
	end
	local point: Point = mode.inactiveShogun
	local x = point.x
	local y = point.y
	if not floor:dropItemAt(princessNo.item.shogunToken, x, y, SINGLE_DROP) then
		log(`[Instance {instance.id}] princess_no: the Oura Shogun token could not drop at ({x}, {y})`)
	end
end

local function onFloor3MobDie(instance: Instance, mode: boss.Mode, templateId: number)
	if templateId == INACTIVE_OURA_SHOGUN then
		summonShogun(instance, mode, "the inactive Oura Shogun's death")
		return
	end
	startOrbDefence(instance, mode)
end

local function spawnMiroku(instance: Instance, mode: boss.Mode)
	local state = instance.state
	if state.miroku or not floorEmpty(instance, FLOOR_4) then
		return
	end
	state.miroku = true
	spawnAt(instance, FLOOR_4, MIROKU, mode.miroku)
	tellFloor(instance, FLOOR_4, princessNo.text.miroku)
end

local function onMobDie(
	instance: Instance,
	mode: boss.Mode,
	fieldId: number,
	templateId: number,
	_killer: number,
	_mobId: number,
	_x: number,
	_y: number,
	_rewarded: boolean
)
	if fieldId == FLOOR_1 then
		spawnMikagami(instance, mode)
	elseif fieldId == FLOOR_2 then
		spawnNextSwordsmen(instance, mode)
	elseif fieldId == FLOOR_3 then
		onFloor3MobDie(instance, mode, templateId)
	elseif fieldId == FLOOR_4 then
		spawnMiroku(instance, mode)
	end
end

local function onStageEnter(instance: Instance, _user: User, _mode: boss.Mode, stage: number)
	if stage ~= BOSS_STAGE or instance.encounterRunning or instance.encounterCleared then
		return
	end
	if not instance:startEncounter() then
		log(`[Instance {instance.id}] princess_no: the encounter for {PRINCESS_NO} did not start`)
	end
end

local function onEnter(_instance: Instance, user: User, _mode: boss.Mode, fieldId: number)
	if table.find(NEXT_FLOOR_FIELDS, fieldId) ~= nil then
		user:message(princessNo.text.nextFloor)
	end
end

local function onTimer(instance: Instance, mode: boss.Mode, name: string)
	if name == SHOGUN_TOKEN_TIMER then
		dropShogunToken(instance, mode)
	elseif name == SHOGUN_FALLBACK_TIMER then
		summonShogun(instance, mode, "the fallback timer")
	end
end

local function onReactorHit(
	instance: Instance,
	mode: boss.Mode,
	templateId: number,
	_name: string,
	fieldId: number,
	_characterId: number,
	reactorState: number,
	_x: number,
	_y: number
)
	if fieldId == FLOOR_3 and templateId == SHOGUN_SUMMON_REACTOR and reactorState == SHOGUN_SUMMON_REACTOR_STATE then
		summonShogun(instance, mode, "the token")
	end
end

local function onClear(instance: Instance, _mode: boss.Mode)
	if instance.stage ~= BOSS_STAGE then
		log(`[Instance {instance.id}] princess_no: the encounter cleared during stage {instance.stage}, not stage {BOSS_STAGE}`)
		return
	end
	instance:clearStage()
	tellFloor(instance, BOSS_ROOM, princessNo.text.cleared)
end

princessNo.boss = boss.define({
	group = GROUP,
	modes = modes,
	pickMode = "entrance",
	text = {
		notLeader = princessNo.text.notLeader,
		entering = function(_: boss.Mode): string
			return princessNo.text.entering
		end,
		leave = princessNo.text.leave,
	},
	exit = "forcedReturn",
	returnField = PLAZA,
	afterClear = "keepClock",
	strictPortals = true,
	lives = {
		pool = "shared",
		count = RUN_DEATH_COUNT,
		fields = { FLOOR_1, FLOOR_2, FLOOR_3, FLOOR_4, BOSS_ROOM },
		display = "deathCountInfo",
	},
	startOn = "script",
	encounter = {
		room = BOSS_ROOM,
		boss = PRINCESS_NO,
		bossX = 360,
		bossY = -206,
		sealLevel = 12,
		ascendHp = 70,
		descendHp = 50,
		poisonLevel = 34,
		doomLevel = 35,
	},
	partyQuest = princessNo.partyQuest,
	stages = princessNo.stages,
	onMobDie = onMobDie,
	onStageEnter = onStageEnter,
	onEnter = onEnter,
	onTimer = onTimer,
	onReactorHit = onReactorHit,
	onClear = onClear,
})

function princessNo.talkAyame(npc: Npc, user: User)
	if princessNo.boss:modeByField(user.fieldId) ~= nil then
		princessNo.boss:leave(npc, user)
		return
	end
	if user.fieldId ~= PLAZA then
		log(`{user.name} talked to Ayame outside Hieizan Temple Plaza, in field {user.fieldId}`)
		return
	end
	local text = princessNo.text
	npc:sayNext(text.enterIntro)
	npc:sayNextPrev(text.enterLevel)
	if npc:askMenu(text.enterAsk, text.enterChoices) ~= ENTER_CHOICE then
		return
	end
	princessNo.boss:acceptParty(npc, user)
end

function princessNo.leavePortal(user: User)
	if princessNo.boss:modeByField(user.fieldId) == nil then
		log(`{user.name} used a Hieizan Temple leave portal in field {user.fieldId}, which is no Princess No floor`)
		return
	end
	user:openNpc(princessNo.npc.ayame)
end

function princessNo.closedExit(user: User, portal: Portal)
	log(`{user.name} used {portal.name} in field {user.fieldId} outside a running Princess No stage`)
	user:message(princessNo.text.portalNotOpen)
	portal:refuse()
end

local function jewelBoxFor(clears: number): number
	if clears >= GOLD_BOX_CLEARS then
		return princessNo.item.goldBox
	end
	if clears >= SILVER_BOX_CLEARS then
		return princessNo.item.silverBox
	end
	return princessNo.item.copperBox
end

function princessNo.talkRewardAyame(npc: Npc, user: User)
	local run = user.partyQuest
	local state = if run ~= nil and user.fieldId == REWARD_ROOM then run.state else nil
	if state == nil then
		log(`{user.name} talked to the reward room Ayame outside a Princess No run, in field {user.fieldId}`)
		npc:sayOk(princessNo.text.rewardOutsideRun)
		return
	end
	local taken: { [number]: boolean } = state.boxTaken or {}
	state.boxTaken = taken
	if taken[user.id] then
		npc:sayOk(princessNo.text.rewardTaken)
		return
	end
	local box = jewelBoxFor(user:bossClears(GROUP))
	if not npc:askYesNo(princessNo.text.reward(box)) then
		return
	end
	if not user:canHold(box, SINGLE_DROP) or not user:gainItem(box, SINGLE_DROP) then
		npc:sayOk(princessNo.text.rewardUseFull)
		return
	end
	taken[user.id] = true
	user:leaveInstance()
end

function princessNo.openJewelBox(npc: Npc, user: User, box: Item)
	if not user:openBoxItem(box.id) then
		npc:sayOk(princessNo.text.boxNoRoom)
	end
end

function princessNo.useEffectCoupon(npc: Npc, user: User, coupon: Item)
	local effect = princessNo.item.effect
	if not user:exchange({ [coupon.id] = -1, [effect] = 1 }) then
		npc:sayOk(princessNo.text.effectCouponNoRoom)
		return
	end
	npc:sayOk(`You received #b#t{effect}##k.`)
end

local SECONDARY_UPGRADES: { [number]: SecondaryUpgrade } = {
	[2432802] = {
		className = "Mechanic",
		jobs = { 3500, 3510, 3511, 3512 },
		from = { 1352705, 1352703, 1352704, 1352702, 1352701, 1352700 },
		to = 1352707,
	},
	[2432828] = {
		className = "Kaiser",
		jobs = { 6100, 6110, 6111, 6112 },
		from = { 1352505, 1352503, 1352502, 1352501, 1352504, 1352500 },
		to = 1352506,
	},
	[2432829] = {
		className = "Angelic Buster",
		jobs = { 6500, 6510, 6511, 6512 },
		from = { 1352605, 1352604, 1352603, 1352602, 1352601, 1352600 },
		to = 1352606,
	},
	[2432830] = {
		className = "Demon Slayer",
		jobs = { 3100, 3110, 3111, 3112 },
		from = { 1099010, 1099004, 1099003, 1099002, 1099005, 1099000, 1099001 },
		to = 1099011,
	},
	[2432832] = {
		className = "Demon Avenger",
		jobs = { 3101, 3120, 3121, 3122 },
		from = { 1099009, 1099008, 1099007, 1099006 },
		to = 1099012,
	},
	[2433012] = {
		className = "Mihile",
		jobs = { 5100, 5110, 5111, 5112 },
		from = { 1098005, 1098003, 1098002, 1098001, 1098004, 1098000 },
		to = 1098006,
	},
}

local function heldSecondary(user: User, candidates: { number }): number?
	for _, itemId in candidates do
		if user:hasItem(itemId) then
			return itemId
		end
	end
	return nil
end

local function wearsSecondary(user: User, candidates: { number }): boolean
	for _, itemId in candidates do
		if user:isWearing(itemId) then
			return true
		end
	end
	return false
end

function princessNo.useUpgradeCoupon(npc: Npc, user: User, coupon: Item)
	local upgrade = SECONDARY_UPGRADES[coupon.id]
	if upgrade == nil then
		log(`{user.name} used {coupon.id}, which is no Princess No upgrade coupon`)
		return
	end
	if table.find(upgrade.jobs, user.job) == nil then
		npc:sayOk(`Only a #b{upgrade.className}#k can use this coupon.`)
		return
	end
	local held = heldSecondary(user, upgrade.from)
	if held == nil then
		if wearsSecondary(user, upgrade.from) then
			npc:sayOk("Take off your secondary weapon and keep it in your Equip inventory, then use the coupon again.")
		else
			npc:sayOk(`You need your current #b{upgrade.className}#k secondary weapon in your Equip inventory to use this coupon.`)
		end
		return
	end
	if not npc:askYesNo(`Upgrade your #b#t{held}##k to #b#t{upgrade.to}##k? Its scrolls, enhancements, Potentials, Bonus Potentials and Nebulites will be lost.`) then
		return
	end
	if not user:exchange({ [coupon.id] = -1, [held] = -1, [upgrade.to] = 1 }) then
		npc:sayOk("You need the coupon, your secondary weapon and a free Equip slot to upgrade.")
		return
	end
	if not user:setNewEquipPotential(upgrade.to, RARE_POTENTIAL_GRADE) then
		log(`{user.name} upgraded to {upgrade.to}, but its rare potential could not be set`)
	end
	npc:sayOk(`Your secondary weapon is now #b#t{upgrade.to}##k.`)
end

return princessNo
