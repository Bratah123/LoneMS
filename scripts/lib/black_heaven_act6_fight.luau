--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")
local common = require("lib/black_heaven_act6_common")
local story = require("lib/black_heaven_lotus_story")

local F = common.field
local N = common.npc
local S = common.step
local U = common.units

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	hooks = {} :: { [string]: core.Hooks },
	fights = {
		normal = story.normal,
		easy = story.easy,
	},
}

local lotusFailKind = "lotus"
local easyConfirmations = 3
local trembleKey = "tremble"
local trembleValue = "1"
local arrivalBalloonSeconds = 3
local arrivalPauseMs = 3200

type RoomSet = { rooms: { number }, quests: { number }, key: string }

local roomSets: { RoomSet } = {
	{ rooms = story.normal.fields, quests = common.tremble.normal, key = "fight" },
	{ rooms = story.easy.fields, quests = common.tremble.easy, key = "easy" },
}

local function roomSetOf(fieldId: number): RoomSet?
	for _, set in roomSets do
		if table.find(set.rooms, fieldId) ~= nil then
			return set
		end
	end
	return nil
end

local function isFightRoom(fieldId: number): boolean
	return roomSetOf(fieldId) ~= nil
end

local function isFirstRoom(fieldId: number): boolean
	local set = roomSetOf(fieldId)
	return set ~= nil and set.rooms[1] == fieldId
end

local function finalQuests(): { number }
	local ids: { number } = {}
	for _, set in roomSets do
		table.insert(ids, set.quests[#set.quests])
	end
	return ids
end

function part.fightCleared(user: User): boolean
	if user:questState(S.lotus) == 2 then
		return true
	end
	for _, id in finalQuests() do
		if user:questState(id) == 2 or user:questEx(id, trembleKey) == trembleValue then
			return true
		end
	end
	return false
end

local function enterFight(user: User, key: string)
	local chapter = core.chapter(common.theAct(), key)
	if chapter == nil then
		log(`[BlackHeaven] act 6 has no fight chapter {key} for {user.name}`)
		return
	end
	direction.finish(user)
	user:createInstance(core.eventName(common.number, key), chapter.entry, false)
end

local function countFailedAttempt(user: User)
	if not common.seen(user, common.scene.attempt) then
		return
	end
	common.unmark(user, common.scene.attempt)
	if part.fightCleared(user) then
		return
	end
	local failures = core.addFailure(user, lotusFailKind)
	user:message(`Lotus drove you back. Attempts lost so far: {failures}.`)
end

part.enter["bhb_scenario_enter"] = function(user: User, _field: Field)
	countFailedAttempt(user)
	if part.fightCleared(user) then
		user:message("The Core has gone quiet. Step through the door on the right.")
		return
	end
	if common.seen(user, common.scene.arrival) then
		user:message("The Core lies through the door on the right.")
		return
	end
	common.talk(user)
	user:balloonMessage("Everyone gave so much to get me this far...", arrivalBalloonSeconds)
	user:delay(arrivalPauseMs)
	user:balloonMessage("No turning back now. This ends here.", arrivalBalloonSeconds)
	user:delay(arrivalPauseMs)
	common.done(user)
	common.markSeen(user, common.scene.arrival)
end

local function offerEasy(user: User): boolean
	local failures = core.failures(user, lotusFailKind)
	if failures < core.failuresBeforeEasyLotus then
		return false
	end
	local questions = {
		`Lotus has thrown you back {failures} times. Thick power lines feed the Core from this room. Cut them to weaken him?`,
		"With the lines cut, Lotus fights at half strength. Cut the power lines?",
		"Last chance to change your mind. Face a weakened Lotus?",
	}
	for index = 1, easyConfirmations do
		if not common.ask(user, questions[index]) then
			return false
		end
	end
	return true
end

local function gelimerTaunt(user: User)
	common.talk(user)
	common.say(user, N.gelimer, 1, "Hee hee! The little hero crawled all the way up to my Core. How persistent.")
	common.say(user, N.gelimer, 0, "Then you shall have the honour of meeting my masterpiece.")
	common.say(user, N.gelimer, 0, "Black Heaven flies as long as Lotus stands. Break him, if you can.")
	common.say(user, N.gelimer, 1, "I wonder... will you even last a minute?")
	common.done(user)
end

local changeOfHeart: (User, Quest) -> ()

part.portal["bhb_scenario"] = function(user: User, portal: Portal)
	if user.instanceId == 0 or user.fieldId ~= F.lobby then
		portal:refuse()
		return
	end
	if user:questState(S.lotus) == 2 then
		common.next(user, "core")
		return
	end
	for _, id in finalQuests() do
		if user:questEx(id, trembleKey) == trembleValue and user:questState(id) ~= 2 then
			changeOfHeart(user, user:quest(id))
			return
		end
	end
	if not common.ask(user, "Something immensely powerful waits beyond this door. Charge in?\r\n#b(Choose Yes to enter the Core.)#k") then
		portal:refuse()
		return
	end
	local key = if offerEasy(user) then "easy" else "fight"
	gelimerTaunt(user)
	enterFight(user, key)
end

local function startFight(user: User, field: Field)
	if user.instanceId == 0 or not isFirstRoom(field.id) then
		return
	end
	if not part.fightCleared(user) then
		common.markSeen(user, common.scene.attempt)
	end
	if field.encounterRunning or field.encounterCleared then
		return
	end
	if not field:startEncounter() then
		log(`[BlackHeaven] the story Lotus fight did not start in {field.id} for {user.name}`)
	end
end

part.enter["blackHeavenBoss1_scenario"] = startFight
part.enter["bhb1_scenarioEasy"] = startFight
part.enter["bhb1_scEnterHp"] = startFight

local function laterRoom(user: User, field: Field)
	local set = roomSetOf(field.id)
	if user.instanceId == 0 or set == nil then
		return
	end
	if field.id == set.rooms[2] then
		user:message("Lotus himself steps out of the ruined Core.")
	elseif field.id == set.rooms[3] then
		user:message("The dome is torn open. Lotus's power is running wild.")
	end
end

part.enter["bhb2_scenario"] = laterRoom
part.enter["bhb3_scenario"] = laterRoom
part.enter["bhb2_scenarioEasy"] = laterRoom
part.enter["bhb3_scenarioEasy"] = laterRoom
part.enter["bhb2_scEnterHp"] = function(_user: User, _field: Field) end

local platformTargets: { [string]: string } = {
	bhb1_sc1 = "east00",
	bhb1_sc2 = "west00",
	bhb1_sc3 = "west01",
	bhb1_sc4 = "east01",
}

for name, target in platformTargets do
	part.portal[name] = function(user: User, portal: Portal)
		if user.instanceId == 0 or not isFirstRoom(user.fieldId) then
			portal:refuse()
			return
		end
		user:teleport(target)
	end
end

part.portal["bhb_scbossOut"] = function(user: User, portal: Portal)
	if user.instanceId == 0 or not isFightRoom(user.fieldId) then
		portal:refuse()
		return
	end
	if not common.ask(user, "Give up the fight and fall back to the Core Entrance?") then
		portal:refuse()
		return
	end
	direction.finish(user)
	user:leaveInstance()
end

local function inFightOrLobby(user: User): boolean
	return user.instanceId ~= 0 and (user.fieldId == F.lobby or isFightRoom(user.fieldId))
end

changeOfHeart = function(user: User, quest: Quest)
	common.questDone(quest)
	if user:questState(S.lotus) == 2 then
		return
	end
	core.finishStep(user, S.lotus, U.lotus)
	core.step(user, S.gelimer, false)
	if not inFightOrLobby(user) then
		core.setCheckpoint(user, common.number, "core")
		return
	end
	common.enterAt(user, "core", F.lotusWakes)
end

local function roomQuest(_npc: Npc, user: User, quest: Quest)
	common.questDone(quest)
	if inFightOrLobby(user) then
		user:balloonMessage("It's breaking apart! Keep going!", 3)
	end
end

for _, set in roomSets do
	for index, id in set.quests do
		if index == #set.quests then
			part.quest[id] = {
				s = function(_npc: Npc, user: User, quest: Quest)
					changeOfHeart(user, quest)
				end,
			}
		else
			part.quest[id] = { s = roomQuest }
		end
	end
end

local function markRoom(instance: Instance, questId: number)
	for _, id in instance:members() do
		if instance:questState(id, questId) ~= 2 then
			instance:setQuestEx(id, questId, trembleKey, trembleValue)
		end
	end
end

local function fightHooks(set: RoomSet, fight: story.StoryFight): core.Hooks
	local bodies = { fight.encounter.core, fight.encounter.body2 }
	return {
		onMobDie = function(instance: Instance, templateId: number, _fieldId: number, _killerId: number, _mobId: number)
			local index = table.find(bodies, templateId)
			if index ~= nil then
				markRoom(instance, set.quests[index])
			end
		end,
		onEncounterEnd = function(instance: Instance, result: string)
			if result == "cleared" then
				markRoom(instance, set.quests[#set.quests])
			end
		end,
	}
end

part.hooks.fight = fightHooks(roomSets[1], story.normal)
part.hooks.easy = fightHooks(roomSets[2], story.easy)

return part
