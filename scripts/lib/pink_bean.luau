--!strict
local boss = require("lib/boss")

local pinkBean = {}

pinkBean.npc = {
	kirston = 2141000,
}

local ENTRANCE = 270050000
local LIVES = 5
local KIRSTON_X = -240
local KIRSTON_Y = -42
local SHARED_INSTANCE = 0
local SOLO_PARTY_SIZE = 1
local RETURN_PORTAL = "sp"

local SUMMON_TEXT = "With only the Mirror of the Goddess... I can summon the Black Mage again!... Strange... why isn't it summoning the black mage? What's this energy? It's completely different from the black mage... Ahhhh!!\r\n\r\n#b(I placed my hands on Kirston's shoulders.)#k"

local function livesIn(fightRoom: number): boss.Lives
	return {
		count = LIVES,
		fields = { fightRoom },
		display = "deathCountInfo",
		respawn = "room",
	}
end

pinkBean.mode = {
	normal = {
		key = "normal",
		label = "Pink Bean",
		event = "pink_bean",
		difficulty = 1,
		fields = { 270050100, 270050200, 270050300 },
		fightRoom = 270050100,
		banRoom = 270050200,
		exitRoom = 270050300,
		encounter = {
			spawner = 8820008,
		},
		lives = livesIn(270050100),
	} :: boss.Mode,
	chaos = {
		key = "chaos",
		label = "Chaos Pink Bean",
		event = "pink_bean_chaos",
		difficulty = 3,
		fields = { 270051100, 270051200, 270051300 },
		fightRoom = 270051100,
		banRoom = 270051200,
		exitRoom = 270051300,
		encounter = {
			spawner = 8820108,
			bridge1 = 8820110,
			bridge2 = 8820111,
			bridge3 = 8820112,
			bridge4 = 8820113,
			bridge5 = 8820114,
		},
		lives = livesIn(270051100),
	} :: boss.Mode,
}

local modes: { boss.Mode } = { pinkBean.mode.normal, pinkBean.mode.chaos }
pinkBean.modes = modes

pinkBean.boss = boss.define({
	group = "pink_bean",
	modes = modes,
	pickMode = "menu",
	text = {
		menu = "Something stirs beyond the Twilight of the Gods. Which battle will your party face?",
		notLeader = "Only the party leader can lead the way to the Twilight of the Gods. Form a party, and have its leader talk to me.",
		confirm = function(mode: boss.Mode): string
			return `Will your party face #b{mode.label}#k? Your whole party will come along, and your #b#t{bossGradeReqItem("pink_bean", mode.difficulty)}##k will be used to open the way.`
		end,
		leave = "Do you want to leave the Twilight of the Gods? You will not be able to come back.",
		stay = "Then go back, and see this battle to its end.",
		noReqItem = function(itemId: number): string
			return `The way to the Twilight of the Gods opens only for a party leader who carries a #b#t{itemId}##k.`
		end,
	},
	exit = ENTRANCE,
	returnField = ENTRANCE,
	reqItem = "consume",
	fightSeconds = 30 * 60,
	afterClear = "loot",
	lootSeconds = 2 * 60,
	showClock = true,
	startOn = "script",
	encounter = {
		kirston = pinkBean.npc.kirston,
		kirstonX = KIRSTON_X,
		kirstonY = KIRSTON_Y,
	},
})

local function leadsSummon(user: User): boolean
	return user.partyLeader or #user:partyMembers() == SOLO_PARTY_SIZE
end

function pinkBean.summon(npc: Npc, user: User)
	local mode = pinkBean.boss:modeByField(user.fieldId)
	if mode == nil or user.fieldId ~= mode.fightRoom then
		log(`{user.name} talked to Kirston outside a Pink Bean fight room, in field {user.fieldId}`)
		return
	end
	if not leadsSummon(user) then
		npc:sayOk("Only the leader of your party can help me with this.")
		return
	end
	if npc:askAccept(SUMMON_TEXT) then
		pinkBean.boss:signal(user, "summon")
	end
end

function pinkBean.backFromBan(user: User)
	local mode = pinkBean.boss:modeByField(user.fieldId)
	local inBanRoom = mode ~= nil and user.fieldId == mode.banRoom and user.instanceId ~= SHARED_INSTANCE
	if mode ~= nil and inBanRoom then
		if user:outOfLivesIn(mode.fightRoom) then
			user:message("You have no lives left, and the Twilight of the Gods will not let you back in.")
			return
		end
		if pinkBean.boss:signal(user, "back") then
			return
		end
		user:warp(mode.fightRoom, RETURN_PORTAL)
	end
	user:warp(ENTRANCE)
end

function pinkBean.leaveExitRoom(user: User)
	user:warp(ENTRANCE)
end

return pinkBean
