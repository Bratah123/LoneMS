--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")
local mirror = require("lib/dimensional_mirror")

local acts: { core.Act } = {
	require("lib/black_heaven_act1"),
	require("lib/black_heaven_act2"),
	require("lib/black_heaven_act3"),
	require("lib/black_heaven_act4"),
	require("lib/black_heaven_act5"),
	require("lib/black_heaven_act6"),
}

local bh = {}

bh.core = core

local moco = core.moco
local mocoFace = 0
local heavenAgainBgm = "Bgm41/HeavenAgain"
local storyPortalFields = { 350020004, 350020005, 350020006, 350020007, 350020008, 350020009 }
local noTarget = 999999999

local function actOfField(fieldId: number): core.Act?
	local number = core.actOfField(fieldId)
	if number == nil then
		return nil
	end
	return acts[number]
end

local function findHandler<T>(fieldId: number, pick: (core.Act) -> { [string]: T }?, name: string): T?
	local own = actOfField(fieldId)
	if own == nil then
		return nil
	end
	local handlers = pick(own)
	if handlers == nil then
		return nil
	end
	return handlers[name]
end

local function allActsComplete(user: User): boolean
	for act = 1, core.actCount do
		if user:questState(core.actQuest(act)) ~= 2 then
			return false
		end
	end
	return true
end

local function settleGates(user: User)
	if user:questState(core.actQuest(core.actCount)) ~= 2 then
		return
	end
	if user:questState(core.quest.story) == 1 then
		core.complete(user, core.quest.story)
	end
	core.complete(user, core.quest.gate)
end

bh.settleGates = settleGates

function bh.enter(user: User, field: Field, script: string)
	local act = actOfField(field.id)
	if act ~= nil and not core.publicEntryAllowed(user, act, field.id) then
		return
	end
	local handler = findHandler(field.id, function(a: core.Act)
		return a.enter
	end, script)
	if handler == nil then
		log(`[BlackHeaven] no enter scene {script} in {field.id}`)
		return
	end
	handler(user, field)
end

function bh.portal(user: User, portal: Portal): boolean
	local fieldId = user.fieldId
	if core.actOfField(fieldId) == nil then
		return false
	end
	if table.find(storyPortalFields, fieldId) ~= nil and user.instanceId == 0 then
		return false
	end
	local handler = findHandler(fieldId, function(a: core.Act)
		return a.portal
	end, portal.script)
	if handler ~= nil then
		handler(user, portal)
		return true
	end
	if portal.targetField ~= noTarget and portal.targetField ~= 0 then
		log(`[BlackHeaven] no portal script {portal.script} in {fieldId}: following the WZ target`)
		user:warp(portal.targetField, portal.targetName)
		return true
	end
	log(`[BlackHeaven] no portal script {portal.script} in {fieldId}`)
	portal:refuse()
	return true
end

function bh.reactor(user: User, reactor: Reactor, action: string)
	local handler = findHandler(user.fieldId, function(a: core.Act)
		return a.reactor
	end, action)
	if handler == nil then
		log(`[BlackHeaven] no reactor script {action} in {user.fieldId}`)
		return
	end
	handler(user, reactor)
end

function bh.npc(npc: Npc, user: User, script: string)
	local handler = findHandler(user.fieldId, function(a: core.Act)
		return a.npc
	end, script)
	if handler == nil then
		log(`[BlackHeaven] no npc script {script} in {user.fieldId}`)
		return
	end
	handler(npc, user)
end

function bh.item(npc: Npc, user: User, item: Item)
	for _, act in acts do
		local handlers = act.item
		if handlers ~= nil and handlers[item.id] ~= nil then
			handlers[item.id](npc, user, item)
			return
		end
	end
	log(`[BlackHeaven] no item script for {item.id}`)
end

local function mayStartAct(user: User): boolean
	if user.isTester then
		return true
	end
	return user.instanceId == 0 and user.fieldId == core.hub
end

local function resumeAct(npc: Npc, user: User, act: number)
	if not mayStartAct(user) then
		log(`[BlackHeaven] act {act} start refused for {user.name} in {user.fieldId}`)
		return
	end
	local quest = user:quest(core.actQuest(act))
	if quest.state == 2 then
		return
	end
	if quest.state == 0 and not quest:canStart(core.checkNpc) and not user.isTester then
		log(`[BlackHeaven] act {act} start check failed for {user.name}`)
		return
	end
	if quest.state == 0 then
		quest:forceStart()
	end
	core.resumeAct(user, acts[act])
end

local function invite(npc: Npc, user: User, quest: Quest)
	local talk = npc:speaker(moco)
	if quest.state == 2 then
		talk:sayOk("The Alliance is waiting for you in the Conference Room.", { noEsc = true })
		return
	end
	talk:sayNext(`#face{mocoFace}#Hello there, #b{user.name}#k! I'm Moco, and I carry word for the Maple Alliance.`, { boxChat = true, noEsc = true })
	talk:sayNext(`#face{mocoFace}#The Black Wings are building something in the sky. The Alliance has a name for it: #rBlack Heaven#k.`, { boxChat = true, noEsc = true })
	if not talk:askYesNo(`#face{mocoFace}#The Cygnus Knights are asking every hero they can find. Will you help Maple World?`, { boxChat = true, noEsc = true }) then
		talk:sayOk(`#face{mocoFace}#Think it over. I'll be around when you're ready.`, { boxChat = true, noEsc = true })
		return
	end
	core.complete(user, quest.id)
	local story = user:quest(core.quest.story)
	if story.state == 0 then
		story:forceStart()
	end
	if talk:askYesNo(`#face{mocoFace}#Thank you! Shall I take you to the Conference Room of the Alliance right now?`, { boxChat = true, noEsc = true }) then
		mirror.enter(user, "alliance", core.hub)
	end
end

local function lingeringDarkness(npc: Npc, user: User, _quest: Quest)
	local talk = npc:speaker(moco)
	if user.fieldId == core.hub then
		talk:sayOk(`#face{mocoFace}#Talk to #bEpic#k here in the Conference Room to see where the story stands.`, { boxChat = true, noEsc = true })
		return
	end
	if user.instanceId ~= 0 then
		talk:sayOk(`#face{mocoFace}#Finish what you are doing first. I'll wait.`, { boxChat = true, noEsc = true })
		return
	end
	if talk:askYesNo(`#face{mocoFace}#The darkness over Maple World hasn't lifted. Shall I take you to the Conference Room of the Alliance?`, { boxChat = true, noEsc = true }) then
		mirror.enter(user, "alliance", core.hub)
	end
end

local function reminder(npc: Npc, user: User, quest: Quest)
	local talk = npc:speaker(moco)
	talk:sayOk(`#face{mocoFace}#You still have a part of the story to finish. Open the Epic window in the Conference Room and continue the act.`, { boxChat = true, noEsc = true })
	if quest.state == 0 then
		quest:forceStart()
	end
end

function bh.quest(npc: Npc, user: User, quest: Quest, phase: string)
	local id = quest.id
	if id >= core.actQuestBase and id < core.actQuestBase + core.actCount and phase == "s" then
		resumeAct(npc, user, id - core.actQuestBase + 1)
		return
	end
	if id == core.quest.invite and phase == "s" then
		invite(npc, user, quest)
		return
	end
	if id == core.quest.alarm and phase == "s" then
		lingeringDarkness(npc, user, quest)
		return
	end
	if (id == 33207 or id == 33208) and phase == "s" then
		reminder(npc, user, quest)
		return
	end
	for _, act in acts do
		local scripts = act.quest
		if scripts ~= nil and scripts[id] ~= nil then
			local entry = scripts[id]
			local handler: ((Npc, User, Quest) -> ())? = entry.s
			if phase == "e" then
				handler = entry.e
			end
			if handler ~= nil then
				handler(npc, user, quest)
				return
			end
		end
	end
	log(`[BlackHeaven] quest {id} has no {phase} scene`)
end

function bh.event(act: number, key: string): { [string]: any }
	return core.buildEvent(acts[act], key)
end

local function resetMenu(npc: Npc, user: User)
	local talk = npc:speaker(moco)
	local pick = talk:askMenu(`#face{mocoFace}#You've seen the whole story through. What would you like to do?`, {
		"Look at the story map",
		"Play the story again",
	}, { boxChat = true, noEsc = true })
	if pick == 0 then
		user:openUI(core.ui.window)
		return
	end
	if user.instanceId ~= 0 then
		talk:sayOk(`#face{mocoFace}#Not from here. Come back to the Conference Room first.`, { boxChat = true, noEsc = true })
		return
	end
	if user:storyResetLeft(core.storyKey) <= 0 then
		talk:sayOk(`#face{mocoFace}#You've already started the story over this week. You can do it again after the weekly reset.`, { boxChat = true, noEsc = true })
		return
	end
	if not talk:askYesNo(`#face{mocoFace}#Play every act again from the start? All six acts go back to the beginning.`, { boxChat = true, noEsc = true }) then
		return
	end
	if not talk:askYesNo(`#face{mocoFace}#Be sure: #rthe Lotus boss stays locked until you finish Act 6 again#k, and the medals, chair, helmet and mount are not given a second time. Start over?`, { boxChat = true, noEsc = true }) then
		return
	end
	if not user:resetStory(core.storyKey) then
		talk:sayOk(`#face{mocoFace}#Hmm, the story can't be started over right now.`, { boxChat = true, noEsc = true })
		return
	end
	local story = user:quest(core.quest.story)
	if story.state == 0 then
		story:forceStart()
	end
	talk:sayOk(`#face{mocoFace}#Done! Act 1 is waiting for you in the story map.`, { boxChat = true, noEsc = true })
end

function bh.epic(npc: Npc, user: User)
	if user.instanceId ~= 0 then
		npc:sayOk("The story map can only be opened in the Conference Room.")
		return
	end
	if allActsComplete(user) then
		resetMenu(npc, user)
		return
	end
	user:openUI(core.ui.window)
end

function bh.moco(npc: Npc, user: User)
	local talk = npc:speaker(moco)
	if not talk:askYesNo(`#face{mocoFace}#Do you want to leave for the Conference Room of the Alliance? I'll remember where you stopped.`, { boxChat = true, noEsc = true }) then
		return
	end
	core.go(user, core.hub)
end

function bh.hubEnter(user: User, _field: Field)
	settleGates(user)
	if allActsComplete(user) then
		user:changeBgm(heavenAgainBgm)
	end
end

function bh.input(user: User, index: number): boolean
	return core.input(user, index)
end

function bh.say(user: User, npcId: number, face: number, text: string, flip: boolean?)
	core.say(user, npcId, face, text, flip)
end

function bh.finishScene(user: User)
	direction.finish(user)
end

return bh
