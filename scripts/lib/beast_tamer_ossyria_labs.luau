--!strict
-- The Beast Tamer's Ariant and Magatia places: Bobo, the hidden labs, Alchem V and the scenes
local direction = require("lib/direction")
local ossyria = require("lib/beast_tamer_ossyria")
local talk = require("lib/beast_tamer_ossyria_talk")

local labs = {}

local kComeBack = "Come back when you're ready."
local kRoom = "Make some room in your inventory, then talk to me again."

local q = ossyria.quest
local n = ossyria.npc

-- Instance rules: spawn points on each field's Map.wz floor foothold
labs.bobo = {
	fields = { ossyria.field.boboHideout },
	timeLimit = 600,
	x = 60,
	y = 202,
	freeSeconds = 10,
}

labs.lab = {
	fields = { ossyria.field.hiddenLab1, ossyria.field.hiddenLab2 },
	timeLimit = 600,
	croakX = -100,
	victimX = -283,
	y = 308,
	victimXs = { -950, -820, -690, -560, -430, -300, -170, -40 },
	rumoXs = { -1100, -970, -840, -710, -580, -450, -320, -190, -60, 70 },
	rumoPerX = 3,
	clearSeconds = 2,
}

labs.alcadno = {
	fields = { ossyria.field.alcadnoPath, ossyria.field.ambushScene, ossyria.field.alchemField },
	timeLimit = 600,
	victimXs = { 300, 600 },
	mutaeXs = { -650, -500, -350, -200, -50, 100, 250, 450, 650, 800 },
	mutaePerX = 2,
	y = 167,
	alchemX = 150,
	alchemY = 157,
	clearSeconds = 2,
}

-- Bobo's NPC script akduk: the 59195 hand-in and the way to his back room
function labs.boboTalk(npc: Npc, user: User)
	local note = user:quest(q.fightMissing1)
	if note.state == ossyria.kStarted then
		if not user:hasItem(ossyria.item.secretNote) and not user:gainItem(ossyria.item.secretNote) then
			npc:sayOk("Make room in your #bEtc#k inventory first.")
			return
		end
		for _, line in talk.bobo.note do
			npc:sayNext(line)
		end
		if not note:complete(n.bobo) then
			npc:sayOk(kRoom)
			return
		end
		npc:sayOk(talk.bobo.afterNote, { playerSpeaks = true })
		return
	end
	local fight = user:quest(q.fightMissing2)
	if fight.state == ossyria.kStarted then
		if fight:canComplete(n.apex) then
			npc:sayOk(talk.bobo.beaten)
			return
		end
		npc:sayNext(talk.bobo.fight)
		user:createInstance("bt_bobo")
	end
	npc:sayOk(talk.idle[n.bobo])
end

local function inZenumistSecret(user: User): boolean
	local secret = user:questState(q.zenumistSecret2)
	return secret == ossyria.kStarted or (secret == ossyria.kCompleted and user:questState(q.theMissing2) ~= ossyria.kCompleted)
end

-- cellviki (261010001) and secretDoor (261010000): Vicky's cell during 59228-59233
function labs.toVickyCell(user: User)
	if not inZenumistSecret(user) then
		return
	end
	if user:questState(q.zenumistSecret2) == ossyria.kStarted and user:questEx(q.zenumistSecret2, ossyria.cellSeen) ~= ossyria.done then
		user:warp(ossyria.field.cellScene)
	end
	user:warp(ossyria.field.vickyCell)
end

-- zenu103hidden (261010003): the hidden lab copy while 59232 or 59233 is open
function labs.hiddenSwitch(user: User)
	if user:questState(q.theMissing1) == ossyria.kStarted or user:questState(q.theMissing2) == ossyria.kStarted then
		user:createInstance("bt_magatia_lab")
	end
	user:message(talk.lab.notOpen)
end

-- zenuhid1Tohid2 (866603000): the victims' room once 59233 is open
function labs.toInnerLab(user: User)
	if user:questState(q.theMissing2) == ossyria.kStarted then
		user:warp(ossyria.field.hiddenLab2)
	end
	user:message(talk.lab.enterRoom)
end

-- zenuhid2Tohid1 (866604000)
function labs.toOuterLab(user: User)
	user:warp(ossyria.field.hiddenLab1, "west00")
end

-- alcahidden (261020000): the Alcadno path copy, or straight to Alchem V once cleared
function labs.alcadnoPath(user: User)
	if user:questState(q.rescue2) ~= ossyria.kStarted then
		user:message(talk.alcadno.notYet)
		return
	end
	if not ossyria.alchemReady(user) then
		user:createInstance("bt_alcadno_lab")
	end
	if user:questState(q.tripleVolt) ~= ossyria.kCompleted then
		user:createInstance("bt_alcadno_lab", ossyria.field.alchemField)
	end
	user:message(talk.alcadno.sealed)
end

-- Alchem V 9390377 in 866606000, the field's only way out
function labs.alchemTalk(npc: Npc, user: User)
	local quest = user:quest(q.tripleVolt)
	if quest.state == ossyria.kStarted and quest:canComplete(npc.id) then
		ossyria.finish(npc, user, quest)
		return
	end
	if quest.state == ossyria.kNotStarted and user:questState(q.rescue2) == ossyria.kStarted then
		if not quest:start(npc.id) then
			npc:sayOk(kComeBack)
			return
		end
	end
	local open = user:questState(q.tripleVolt) == ossyria.kStarted
	if open and user.instanceId ~= 0 and user.field:mobCount(ossyria.mob.alchemV) == 0 then
		user.field:spawnMobs(ossyria.mob.alchemV, labs.alcadno.alchemX, labs.alcadno.alchemY)
		npc:sayOk(talk.alcadno.alchemFight)
		return
	end
	local choice = npc:askMenu(talk.alcadno.menu, { "Leave the Alcadno Lab", "Nothing" })
	if choice == 0 then
		user:warp(ossyria.field.alcadnoRoom, "tohidden")
	end
end

local function playScene(user: User, lines: { direction.Line })
	direction.begin(user, { lock = false })
	direction.talk(user, lines)
	direction.finish(user)
end

-- onUserEnter_866010671: the freed captives, after Bobo's death in 59196
function labs.freedScene(user: User)
	local fight = user:quest(q.fightMissing2)
	if fight.state == ossyria.kStarted and fight:canComplete(n.apex) then
		playScene(user, talk.scene.freedCaptives)
	end
	user:warp(ossyria.field.ariant)
end

-- onUserEnter_866010672: Vicky in her cell, once in 59228
function labs.cellScene(user: User)
	local secret = user:quest(q.zenumistSecret2)
	if secret.state == ossyria.kStarted and secret:getEx(ossyria.cellSeen) ~= ossyria.done then
		playScene(user, talk.scene.vickyCell)
		secret:setEx(ossyria.cellSeen, ossyria.done)
	end
	user:warp(ossyria.field.vickyCell)
end

-- onUserEnter_866010673: the way to the Alcadno side in 59234
function labs.alcadnoScene(user: User)
	if user:questState(q.offToAlcadno) == ossyria.kStarted then
		playScene(user, talk.scene.alcadnoWay)
	end
	user:warp(ossyria.field.alcadnoRoom)
end

-- onUserEnter_866010674: Alchem V's ambush, inside the bt_alcadno_lab copy only
function labs.ambushScene(user: User)
	if user.instanceId == 0 then
		user:warp(ossyria.field.alcadnoRoom, "tohidden")
	end
	if user:questState(q.rescue2) == ossyria.kStarted and user:questState(q.tripleVolt) ~= ossyria.kCompleted then
		playScene(user, talk.scene.ambush)
	end
	user:warp(ossyria.field.alchemField)
end

-- onUserEnter_866010675: home to Ereve after Magatia
function labs.homeScene(user: User)
	if user:questState(q.rescue2) == ossyria.kCompleted and user:questState(q.searchingWillpower) == ossyria.kNotStarted then
		playScene(user, talk.scene.magatiaHome)
	end
	user:warp(ossyria.field.ereve)
end

return labs
