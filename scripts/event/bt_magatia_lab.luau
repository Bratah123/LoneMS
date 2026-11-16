--!strict
-- 59232 / 59233 The Missing: the hidden Zenumist labs 866603000 and 866604000, one copy per Beast Tamer
local labs = require("lib/beast_tamer_ossyria_labs")
local ossyria = require("lib/beast_tamer_ossyria")
local talk = require("lib/beast_tamer_ossyria_talk")

local rule = labs.lab
local outer = ossyria.field.hiddenLab1
local inner = ossyria.field.hiddenLab2
local victim = ossyria.mob.bioVictim
local rumo = ossyria.mob.tripleRumo

local function writeClear(user: User, questId: number)
	local quest = user:quest(questId)
	if quest.state == ossyria.kStarted and quest:getEx(ossyria.clear) ~= ossyria.done then
		quest:setEx(ossyria.clear, ossyria.done)
	end
end

local function enterOuter(instance: Instance, user: User)
	local state = instance.state
	if state.croak ~= true then
		state.croak = true
		if user.field:findNpc(ossyria.npc.croak) == 0 then
			user.field:spawnNpc(ossyria.npc.croak, rule.croakX, rule.y)
		end
	end
	if state.victim ~= true then
		state.victim = true
		state.outerNeeded = user:questState(ossyria.quest.theMissing1) == ossyria.kStarted
		if state.outerNeeded and instance:mobCount(outer, victim) == 0 then
			instance:spawnMobs(outer, victim, rule.victimX, rule.y)
		end
	end
	if state.outerCleared == true then
		writeClear(user, ossyria.quest.theMissing1)
		user:message(talk.lab.labCleared)
	end
end

local function enterInner(instance: Instance, user: User)
	local state = instance.state
	if state.innerSpawned ~= true then
		state.innerSpawned = true
		for _, x in rule.victimXs do
			instance:spawnMobs(inner, victim, x, rule.y)
		end
		for _, x in rule.rumoXs do
			instance:spawnMobs(inner, rumo, x, rule.y, rule.rumoPerX)
		end
	end
	if state.innerCleared == true then
		writeClear(user, ossyria.quest.theMissing2)
		user:message(talk.lab.roomCleared)
	end
end

return {
	fields = rule.fields,
	returnField = ossyria.field.unit103,
	timeLimit = rule.timeLimit,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if user.fieldId ~= fieldId then
			return
		end
		if fieldId == outer then
			enterOuter(instance, user)
		elseif fieldId == inner then
			enterInner(instance, user)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		local state = instance.state
		if fieldId == outer and templateId == victim and state.outerNeeded == true and state.outerCleared ~= true and instance:mobCount(outer, victim) == 0 then
			state.outerCleared = true
			instance:setTimer("outer", rule.clearSeconds)
		elseif fieldId == inner and state.innerSpawned == true and state.innerCleared ~= true and instance:mobCount(inner) == 0 then
			state.innerCleared = true
			instance:setTimer("inner", rule.clearSeconds)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "outer" then
			instance:warpAll(outer)
		elseif name == "inner" then
			instance:warpAll(inner)
		end
	end,
}
