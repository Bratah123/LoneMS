--!strict
-- The Demon Slayer tutorial scenes the field, portal, NPC and quest scripts share
local demon = require("lib/demon")
local direction = require("lib/direction")

local story = {}

export type Line = direction.Line

local balloonPath = "Effect/Direction6.img/effect/tuto/"
local scenePath = "Effect/Direction6.img/DemonTutorial/"

-- An Effect.wz Direction6 effect/tuto image (balloonMsg1/4, guide1/0, gateOpen/0, ...)
function story.effect(name: string): string
	return balloonPath .. name
end

-- A Direction6 DemonTutorial reserved scene (SceneLogo, Scene2, Scene3, Scene4)
function story.scene(name: string): string
	return scenePath .. name
end

-- A Map.wz Effect.img demonSlayer screen image (text0-text14, back, pendant, whiteOut)
function story.screen(user: User, name: string)
	user:screenEffect(`demonSlayer/{name}`)
end

-- A Sound.wz Field.img demonSlayer sound (31121000, openGate, punch, ...)
function story.sound(user: User, name: string)
	user:fieldSound(`demonSlayer/{name}`)
end

-- A tutorial field: a Demon who already left it goes to the Secret Plaza, a new one into its copy
function story.enter(user: User, field: Field, event: string)
	if not demon.isTutorialDemon(user) then
		user:warp(demon.field.secretPlaza)
	end
	demon.enterSolo(user, field.id, event)
end

-- A scene with dialogs: LP 600 only, so the dialog windows stay open
function story.begin(user: User)
	direction.begin(user, { lock = false })
end

-- A still scene with no dialog: the UI and keys locked as well
function story.beginStill(user: User)
	direction.begin(user)
end

-- Turns the avatar to face a way: a step of forced input, then none
function story.face(user: User, facing: string)
	user:forcedInput(facing)
	user:delay(30)
	user:forcedInput("none")
end

-- A speech balloon over the avatar for durationMs, then the same wait
function story.balloon(user: User, name: string, durationMs: number, waitMs: number?)
	direction.balloon(user, story.effect(name), durationMs)
	if waitMs ~= nil then
		user:delay(waitMs)
	end
end

function story.npcBalloon(user: User, objectId: number, name: string, durationMs: number)
	direction.npcBalloon(user, objectId, story.effect(name), durationMs)
end

-- An NPC's special action, by template, when it stands here
function story.npcAction(field: Field, templateId: number, action: string)
	local objectId = field:findNpc(templateId)
	if objectId ~= 0 then
		field:npcAction(objectId, action)
	end
end

-- Arkarium vanishes in his teleport and is removed once it played
local teleportMs = 570

function story.teleportAway(user: User, field: Field, templateId: number)
	story.npcAction(field, templateId, "teleportation")
	user:delay(teleportMs)
	demon.removeNpc(field, templateId)
end

-- Arkarium appears somewhere else with his summon action
function story.appear(field: Field, templateId: number, x: number, y: number): number
	local objectId = demon.spawnNpc(field, templateId, x, y)
	field:npcAction(objectId, "summon")
	return objectId
end

function story.talk(user: User, lines: { Line })
	direction.talk(user, lines)
end

-- Ends the scene and moves on: every warp of a scene goes after direction.finish
function story.moveOn(user: User, fieldId: number)
	direction.finish(user)
	user:warp(fieldId)
end

function story.teachPastSkills(user: User)
	for _, skill in demon.pastSkills do
		if user:skillLevel(skill) == 0 then
			user:teachSkill(skill, demon.skillLevel)
		end
	end
end

function story.teachLykaSkills(user: User)
	for _, skill in demon.lykaSkills do
		if user:skillLevel(skill) == 0 then
			user:teachSkill(skill, demon.skillLevel)
		end
	end
end

function story.forgetLykaSkills(user: User)
	for _, skill in demon.lykaSkills do
		if user:skillLevel(skill) > 0 then
			user:removeSkill(skill)
		end
	end
end

-- The guards are down (q23205e, Arkarium's click or the instance timer): the duel field next
function story.finishGuards(user: User)
	demon.finishHelper(user, demon.quest.defeatTheGuards)
	story.forgetLykaSkills(user)
	user:warp(demon.field.mainCorridor2)
end

-- Levels up one level at a time to 10, as the egg's EXP would, with the AP and SP of each level
function story.growToFirstJob(user: User)
	while user.level < 10 do
		local need = user:expToLevel(user.level + 1)
		if need <= 0 or not user:gainExp(need, false) then
			return
		end
	end
end

-- Fail-safe tries of a key pattern before the scene goes on anyway
local patternTries = 3

-- Ctrl taps (17#), act 2 the egg's wall or 4 the duel; the scene goes on after the tries
function story.tapControl(user: User, act: number)
	for _ = 1, patternTries do
		if user:patternInput("17#17#17#", act, 2, 3000) then
			return
		end
	end
end

-- The 1st job: Demon Slayer 3100 with Curse of Fury and the gifts, the AP into STR
function story.firstJob(user: User, speaker: Npc): boolean
	if not demon.isTutorialDemon(user) then
		return false
	end
	if not user:canExchange(demon.firstJobGifts) then
		speaker:sayOk("#b(I should make room in my Equip and Use inventories first.)#k", { playerSpeaks = true })
		return false
	end
	if not user:setJob(demon.job.slayer1) then
		return false
	end
	if user:skillLevel(demon.skill.curseOfFury) == 0 then
		user:teachSkill(demon.skill.curseOfFury, demon.skillLevel)
	end
	user:exchange(demon.firstJobGifts)
	user:resetAp("str")
	user:fieldSound("tutoCommon/JobChanged")
	local arrived = user:quest(demon.quest.arrivalRecord)
	if arrived.record ~= demon.arrivedRecord then
		arrived:setRecord(demon.arrivedRecord)
	end
	return true
end

return story
