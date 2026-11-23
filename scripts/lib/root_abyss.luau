--!strict
local boss = require("lib/boss")

local rootAbyss = {}

rootAbyss.HUB = 105200000
rootAbyss.KEY = 4033611
rootAbyss.SECLUDED_DOOR = 1064016

local LINK_COPIES = 9
local SHARED_INSTANCE = 0
local CAVE_PORTAL = "sp"
local RESET_TICKET_COOLDOWN_SECONDS = 7 * 24 * 60 * 60
local PLAYER_SPEAKS = { playerSpeaks = true }

export type BossLib = {
	boss: boss.Boss,
	[string]: any,
}

rootAbyss.text = {
	gardenLocked = "Please first get rid of the monsters in the garden.",
	leaveGarden = "The key has already been used. Do you want to leave?",
	resetTicketCooldown = "This item cannot be used again yet.",
	resetTicketDone = "Your entry has been reset.",
}

local function inRoom(base: number?, fieldId: number): boolean
	return base ~= nil and fieldId >= base and fieldId <= base + LINK_COPIES
end

function rootAbyss.inRoom(base: number?, fieldId: number): boolean
	return inRoom(base, fieldId)
end

function rootAbyss.modeOf(bossLib: BossLib, fieldId: number): boss.Mode?
	for _, mode in bossLib.boss.spec.modes do
		if inRoom(mode.garden, fieldId) or inRoom(mode.cave, fieldId) then
			return mode
		end
	end
	return nil
end

function rootAbyss.isGarden(mode: boss.Mode, fieldId: number): boolean
	return inRoom(mode.garden, fieldId)
end

function rootAbyss.isCave(mode: boss.Mode, fieldId: number): boolean
	return inRoom(mode.cave, fieldId)
end

function rootAbyss.door(user: User, bossLib: BossLib)
	bossLib.boss:openDoor(user)
end

function rootAbyss.gardenNext(user: User, bossLib: BossLib, portal: Portal?)
	local mode = rootAbyss.modeOf(bossLib, user.fieldId)
	if mode == nil or not inRoom(mode.garden, user.fieldId) or user.instanceId == SHARED_INSTANCE then
		log(`{user.name} used a Root Abyss garden exit outside a garden run, in field {user.fieldId}`)
		return
	end
	if user.field:mobCount() > 0 then
		user:progressMessage(rootAbyss.text.gardenLocked)
		if portal ~= nil then
			portal:refuse()
		end
		return
	end
	user:warp(mode.cave, CAVE_PORTAL)
end

function rootAbyss.leaveGarden(npc: Npc, user: User)
	if user.instanceId == SHARED_INSTANCE then
		log(`{user.name} used a Root Abyss garden exit outside a run, in field {user.fieldId}`)
		return
	end
	if npc:askYesNo(rootAbyss.text.leaveGarden, PLAYER_SPEAKS) then
		user:warp(rootAbyss.HUB)
	end
end

function rootAbyss.leaveBossRoom(npc: Npc, user: User, bossLib: BossLib)
	if rootAbyss.modeOf(bossLib, user.fieldId) == nil then
		log(`{user.name} used a Root Abyss boss room exit in field {user.fieldId}, which belongs to no mode`)
		return
	end
	bossLib.boss:leave(npc, user)
end

function rootAbyss.useResetTicket(npc: Npc, user: User, group: string, recordKey: string)
	local now = os.time()
	local lastUse = user:timedRecord(recordKey, "lifetime")
	if lastUse ~= 0 and now - lastUse < RESET_TICKET_COOLDOWN_SECONDS then
		npc:sayOk(rootAbyss.text.resetTicketCooldown)
		return
	end
	if not user:setTimedRecord(recordKey, "lifetime", now) then
		log(`{user.name} could not record a reset ticket use in {recordKey}, boss entry {group} left as it was`)
		return
	end
	if not user:resetBossEntry(group) then
		log(`{user.name} could not reset boss entry {group}`)
		if not user:setTimedRecord(recordKey, "lifetime", lastUse) then
			log(`{user.name} keeps a reset ticket cooldown in {recordKey} for a reset that failed`)
		end
		return
	end
	npc:sayOk(rootAbyss.text.resetTicketDone)
end

return rootAbyss
