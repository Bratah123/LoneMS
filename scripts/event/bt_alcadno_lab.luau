--!strict
-- 59236 / 59237: the Alcadno secret path 866605000, the ambush 866010674 and Alchem V's field 866606000
local labs = require("lib/beast_tamer_ossyria_labs")
local ossyria = require("lib/beast_tamer_ossyria")
local talk = require("lib/beast_tamer_ossyria_talk")

local rule = labs.alcadno
local path = ossyria.field.alcadnoPath
local arena = ossyria.field.alchemField
local victim = ossyria.mob.mechaVictim
local mutae = ossyria.mob.mutae

local function writeClear(user: User)
	local quest = user:quest(ossyria.quest.rescue2)
	if quest.state == ossyria.kStarted and quest:getEx(ossyria.clear) ~= ossyria.done then
		quest:setEx(ossyria.clear, ossyria.done)
		user:message(talk.lab.bossCleared)
	end
end

local function enterPath(instance: Instance)
	local state = instance.state
	if state.pathSpawned == true then
		return
	end
	state.pathSpawned = true
	for _, x in rule.victimXs do
		instance:spawnMobs(path, victim, x, rule.y)
	end
	for _, x in rule.mutaeXs do
		instance:spawnMobs(path, mutae, x, rule.y, rule.mutaePerX)
	end
end

local function enterArena(instance: Instance, user: User)
	local tripleVolt = user:quest(ossyria.quest.tripleVolt)
	if tripleVolt.state == ossyria.kNotStarted and user:questState(ossyria.quest.rescue2) == ossyria.kStarted then
		tripleVolt:start(ossyria.npc.alchemV)
	end
	local state = instance.state
	if state.alchemSpawned == true or user:questState(ossyria.quest.tripleVolt) ~= ossyria.kStarted then
		return
	end
	state.alchemSpawned = true
	instance:spawnMobs(arena, ossyria.mob.alchemV, rule.alchemX, rule.alchemY)
end

return {
	fields = rule.fields,
	returnField = ossyria.field.alcadnoRoom,
	timeLimit = rule.timeLimit,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if user.fieldId ~= fieldId then
			return
		end
		if instance.state.pathCleared == true then
			writeClear(user)
		end
		if fieldId == path then
			enterPath(instance)
		elseif fieldId == arena then
			enterArena(instance, user)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		local state = instance.state
		if fieldId ~= path or state.pathSpawned ~= true or state.pathCleared == true or instance:mobCount(path) > 0 then
			return
		end
		state.pathCleared = true
		instance:setTimer("ambush", rule.clearSeconds)
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "ambush" then
			instance:warpAll(ossyria.field.ambushScene)
		end
	end,
}
