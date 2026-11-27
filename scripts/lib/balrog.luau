--!strict
local boss = require("lib/boss")

local balrog = {}

local BOTTOM_OF_THE_TEMPLE = 105100100
local NORMAL_TOMB = 105100300
local NORMAL_BONUS = 105100301
local EASY_TOMB = 105100400
local EASY_BONUS = 105100401
local FIGHT_SECONDS = 20 * 60
local BONUS_SECONDS = 2 * 60
local LOOT_SECONDS = 15
local BONUS_WARP_TIMER = "bonusWarp"
local ANCHOR_X = 483
local ANCHOR_Y = 258
local FORM_SECONDS = 90
local SEAL_MIN_DAMAGE = 50000
local SEAL_BUFF_THAW = 1
local SEAL_BUFF_SECONDS = 30 * 60
local BONUS_NOTICE = "Balrog has vanished. Break the chest to claim your reward."
local BONUS_NOTICE_FLOAT_TYPE = 64
local BONUS_NOTICE_MS = 7000
local LEAVE_BONUS_EXP = 160000
local LEAVE_BONUS_LEATHER_COUNT = 1
local LEAVE_BONUS_NO_ROOM = "Make room in your Etc inventory for the Piece of Balrog Leather, then step into the portal again."

balrog.item = {
	undergroundTemplesSeal = 2022536,
	balrogLeather = 4001261,
}

balrog.mode = {
	normal = {
		key = "normal",
		label = "Normal Balrog",
		event = "balrog",
		difficulty = 0,
		fields = { NORMAL_TOMB, NORMAL_BONUS },
		bonusField = NORMAL_BONUS,
		encounter = {
			body = 8830000,
			armA = 8830001,
			armB = 8830002,
			sink = 8830003,
			spawner = 8830006,
			minion1 = 6400005,
			minion2 = 6400006,
			minion3 = 6400007,
			totem1 = 1058001,
			totem2 = 1058003,
			totem3 = 1058004,
			chest = 1052001,
			bonusField = NORMAL_BONUS,
			anchorX = ANCHOR_X,
			anchorY = ANCHOR_Y,
			sealSeconds = 600,
			formSeconds = FORM_SECONDS,
			lootSeconds = LOOT_SECONDS,
			sealMinDamage = SEAL_MIN_DAMAGE,
		},
	} :: boss.Mode,
	easy = {
		key = "easy",
		label = "Easy Balrog",
		event = "balrog_easy",
		fields = { EASY_TOMB, EASY_BONUS },
		bonusField = EASY_BONUS,
		encounter = {
			body = 8830007,
			armA = 8830008,
			armB = 8830009,
			sink = 8830010,
			spawner = 8830013,
			minion1 = 6400008,
			minion2 = 6400009,
			minion3 = 6400007,
			totem1 = 1058011,
			totem2 = 1058013,
			totem3 = 1058014,
			chest = 1052002,
			bonusField = EASY_BONUS,
			anchorX = ANCHOR_X,
			anchorY = ANCHOR_Y,
			sealSeconds = 305,
			formSeconds = FORM_SECONDS,
			lootSeconds = LOOT_SECONDS,
			sealMinDamage = SEAL_MIN_DAMAGE,
		},
	} :: boss.Mode,
}

local modes: { boss.Mode } = { balrog.mode.normal, balrog.mode.easy }
balrog.modes = modes

local function startLootWindow(instance: Instance, _mode: boss.Mode)
	instance:setTimeLimit(LOOT_SECONDS + BONUS_SECONDS)
	instance:setTimer(BONUS_WARP_TIMER, LOOT_SECONDS)
end

local function warpToBonus(instance: Instance, mode: boss.Mode, timer: string)
	if timer ~= BONUS_WARP_TIMER then
		return
	end
	instance:warpAll(mode.bonusField :: number)
	instance:setTimeLimit(BONUS_SECONDS)
end

local function showBonusNotice(_instance: Instance, user: User, mode: boss.Mode, fieldId: number)
	if fieldId ~= mode.bonusField then
		return
	end
	user:weatherNotice(BONUS_NOTICE, BONUS_NOTICE_FLOAT_TYPE, BONUS_NOTICE_MS)
	user:showClock(BONUS_SECONDS)
end

balrog.boss = boss.define({
	group = "balrog",
	modes = modes,
	pickMode = "menu",
	text = {
		menu = "Balrog is sealed behind that door. Which Balrog will your party face?",
		notLeader = "Only the party leader can lead the party into Balrog's Tomb. Form a party, and have its leader talk to me.",
		confirm = function(mode: boss.Mode): string
			return `Will your party enter #b{mode.label}#k's tomb? Your whole party will come along.`
		end,
		declined = "Come back when your party is ready to face Balrog.",
		leave = "Do you want to leave Balrog's Tomb? You will have to start over to come back.",
		stay = "Keep Balrog busy while I hold the seal!",
		notInside = "The revival of Balrog must be stopped at all costs.",
	},
	exit = "forcedReturn",
	fightSeconds = FIGHT_SECONDS,
	afterClear = "keepClock",
	showClock = false,
	startOn = "enter",
	nonLethalDrainFields = { NORMAL_TOMB, EASY_TOMB },
	reviveOnWarp = true,
	onEnter = showBonusNotice,
	onClear = startLootWindow,
	onTimer = warpToBonus,
})

function balrog.giveSealBuff(user: User)
	user:giveItemBuff(balrog.item.undergroundTemplesSeal, "thaw", SEAL_BUFF_THAW, SEAL_BUFF_SECONDS)
end

local function inBonusField(user: User): boolean
	return user.fieldId == NORMAL_BONUS or user.fieldId == EASY_BONUS
end

function balrog.leaveBonus(user: User)
	if inBonusField(user) then
		if not user:canHold(balrog.item.balrogLeather, LEAVE_BONUS_LEATHER_COUNT) then
			user:message(LEAVE_BONUS_NO_ROOM)
			return
		end
		if user:gainItem(balrog.item.balrogLeather, LEAVE_BONUS_LEATHER_COUNT) then
			user:gainExp(LEAVE_BONUS_EXP, true)
		else
			log(`balrog: the bonus leather for {user.name} ({user.id}) was refused, left with no exit reward`)
		end
	end
	user:warp(BOTTOM_OF_THE_TEMPLE)
end

return balrog
