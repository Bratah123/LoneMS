--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")
local common = require("lib/black_heaven_act1_common")

local F = common.field
local N = common.npc
local Q = common.quest

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	npc = {} :: { [string]: (Npc, User) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	hooks = {} :: { [string]: core.Hooks },
}

local denRunSeconds = 20 * 60
local denTimer = "den"
local chaseSeconds = 90
local chaseTimer = "chase"
local keypadCode = "0196"
local keypadStart = 2
local keypadRight = 0
local keypadWrong = 1
local keypadMaxTries = 10
local doorVanishMs = 2000
local floorY = 16
local cliffRunMs = 6500
local cliffFallMs = 1500
local chapterCreateGapMs = 3000
local airshipFloorY = 156
local wireFailKind = "wire"
local wireFallsBeforeLift = 3
local wireFallDedupSeconds = 3

local denOrder = { F.den1, F.den2, F.den3, F.den4, F.den5 }
local denNext: { [number]: number } = {
	[F.den1] = F.den2,
	[F.den2] = F.den3,
	[F.den3] = F.den4,
	[F.den4] = F.den5,
}

local function denIndex(fieldId: number): number?
	return table.find(denOrder, fieldId)
end

local soundPath = "SoundEff.img/blackHeaven/"

local function sound(user: User, name: string)
	user:fieldSound(soundPath .. name)
end

local function spawnSiblings(user: User, x: number, y: number)
	common.spawn(user, N.gupiActor, x, y)
	common.spawn(user, N.dolpiActor, x + 60, y)
	common.spawn(user, N.lepiActor, x + 120, y)
end

local function npcAction(user: User, templateId: number, action: string)
	local object = user.field:findNpc(templateId)
	if object ~= 0 then
		user.field:npcAction(object, action)
	end
end

part.enter["enter_350011000"] = function(user: User, _field: Field)
	direction.begin(user)
	user:setVanish(true)
	user:delay(800)
	user:monologue("\r\n\r\nFor weeks the Black Wings have been strangely quiet.")
	user:monologue("\r\nThe Cygnus Knights sent their best informant, #b10 Boogies#k, into Verne Mine to learn why.")
	user:monologue("\r\nThree days ago, her reports stopped coming.", true)
	common.screen(user, "mia")
	user:delay(3000)
	user:setVanish(false)
	core.go(user, F.defined)
end

part.enter["enter_350011001"] = function(user: User, _field: Field)
	direction.begin(user)
	user:setVanish(true)
	user:delay(600)
	user:monologue("\r\n\r\nHer last message held only two words.")
	user:monologue("\r\n\r\n                    #rBlack Heaven#k", true)
	user:delay(800)
	user:setVanish(false)
	common.next(user, "airship")
end

part.enter["enter_350011010"] = function(user: User, _field: Field)
	if user:questState(Q.bowmen) == 2 then
		return
	end
	spawnSiblings(user, 20, airshipFloorY)
	if common.seen(user, common.scene.airshipIntro) then
		user:message("Talk to Dolpi, then jump through the hatch on the right.")
		return
	end
	common.talkScene(user)
	common.say(user, N.gupi, 0, "So you're the one Neinheart picked. Good. We could use the extra muscle. Rah!")
	common.say(user, N.dolpi, 0, "10 Boogies went dark somewhere under Verne Mine. Nobody gets lost down there by accident.")
	common.say(user, N.lepi, 0, "We're dropping in from up here and sneaking into the Black Wings' den. Sorry. It's the only way in.")
	common.me(user, "Dropping in... from an airship?")
	common.say(user, N.dolpi, 1, "Talk to me when you're ready and I'll walk you through it.")
	common.endScene(user)
	common.markSeen(user, common.scene.airshipIntro)
	user:message("Talk to Dolpi.")
end

local function haloBriefing(user: User)
	common.say(user, N.dolpi, 0, "It's called a HALO jump. You fall a long, long way before the chute opens.")
	common.say(user, N.dolpi, 1, "Hold the Down key if you want to fall faster. The chute opens by itself, I promise.")
	common.say(user, N.gupi, 1, "Last one to the ground cleans up the guard robots. Rah!")
end

part.quest[Q.bowmen] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		common.talkScene(user)
		haloBriefing(user)
		local ready = core.ask(user, N.dolpi, 0, "Ready? The open hatch is on the right side of the deck.")
		common.endScene(user)
		if not ready then
			return
		end
		if quest.state == 0 then
			quest:forceStart()
		end
		user:message("Jump through the open hatch on the right side of the airship.")
	end,
}

part.portal["pt_haloJump"] = function(user: User, _portal: Portal)
	local bowmen = user:quest(Q.bowmen)
	if bowmen.state == 0 then
		common.talkScene(user)
		haloBriefing(user)
		common.say(user, N.dolpi, 1, "No time to waste, then. Jump!")
		common.endScene(user)
		bowmen:forceStart()
	end
	core.go(user, F.skyJump)
end

part.enter["enter_350011021"] = function(user: User, _field: Field)
	if user:questState(Q.bowmen) ~= 1 then
		return
	end
	common.talkScene(user)
	common.say(user, N.lepi, 1, "Don't look down! ...Okay, maybe look down a little. That's the mine.")
	common.say(user, N.gupi, 0, "Rah! See you at the bottom!")
	common.endScene(user)
	common.next(user, "mine")
end

part.portal["enter_mineMonpa"] = function(user: User, portal: Portal)
	if user:questState(Q.bowmen) == 0 then
		portal:refuse()
		return
	end
	common.next(user, "mine")
end

part.enter["enter_350011020"] = function(user: User, _field: Field)
	local state = common.state(user)
	if state == nil then
		return
	end
	if user:questState(Q.bowmen) == 1 and not common.flagOf(state, "landed") then
		user:signalInstance("landed")
		user:teleport("pt_landing")
		user:message("Your parachute opens. Hold Down to fall faster.")
		return
	end
	if common.flagOf(state, "denFailed") then
		user:message("The guards reset their posts. Enter the den on the right to start the run again.")
	end
end

part.portal["pt_landing"] = function(_user: User, _portal: Portal) end

local function denBriefing(user: User)
	if common.seen(user, common.scene.denBriefing) then
		return
	end
	common.talkScene(user)
	common.say(user, N.gupi, 0, "That entrance leads into the Black Wings' den. Five chambers, wall to wall with guard robots.")
	common.say(user, N.dolpi, 0, "The guard shift changes in twenty minutes. Clear all five dens before then, or we're spotted.")
	common.say(user, N.lepi, 0, "We'll cover you from the ledges. Sorry in advance if we miss.")
	common.endScene(user)
	common.markSeen(user, common.scene.denBriefing)
end

part.portal["enter_BHpark1"] = function(user: User, portal: Portal)
	local state = common.state(user)
	if state == nil then
		portal:refuse()
		return
	end
	local bowmen = user:quest(Q.bowmen)
	if bowmen.state == 1 then
		bowmen:forceComplete()
	end
	denBriefing(user)
	if common.flagOf(state, "denFailed") then
		common.enterChapterAt(user, "mine", F.den1)
		return
	end
	core.go(user, F.den1)
end

local stageEffect = "monsterPark/stageEff/stage"
local finalStageEffect = "monsterPark/stageEff/final"

part.enter["BHdungeon_stageEffect"] = function(user: User, _field: Field)
	local index = denIndex(user.fieldId)
	local state = common.state(user)
	if index == nil or state == nil then
		return
	end
	if index == #denOrder then
		user:screenEffect(finalStageEffect)
	else
		user:screenEffect(stageEffect)
		user:screenEffect(`monsterPark/stageEff/number/{index}`)
	end
	local remaining = denRunSeconds
	local deadline = state.denDeadline
	if type(deadline) == "number" then
		remaining = math.max(1, deadline - os.time())
	end
	user:showClock(remaining)
end

part.portal["BHdungeon_next"] = function(user: User, portal: Portal)
	local nextField = denNext[user.fieldId]
	if nextField == nil then
		portal:refuse()
		return
	end
	local left = user.field:mobCount()
	if left > 0 then
		user:message(`{left} guards are still standing. Clear the den first.`)
		portal:refuse()
		return
	end
	core.go(user, nextField)
end

part.portal["BHdungeon_out"] = function(user: User, portal: Portal)
	if denIndex(user.fieldId) == nil then
		portal:refuse()
		return
	end
	if not core.ask(user, N.dolpi, 0, "Pull out now? The guards would reset, and we'd have to clear the dens again.") then
		portal:refuse()
		return
	end
	core.go(user, F.landing)
end

part.portal["BHdungeon_done"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.den5 then
		portal:refuse()
		return
	end
	local left = user.field:mobCount()
	if left > 0 then
		user:message(`{left} enemies are still standing. Clear the den first.`)
		portal:refuse()
		return
	end
	user:signalInstance("denDone")
	common.talkScene(user)
	common.say(user, N.gupi, 1, "That's the last of them! Rah!")
	common.say(user, N.dolpi, 0, "The lower mine is right below us. If Boogies is anywhere, she's down there.")
	common.endScene(user)
	common.finishStep(user, common.step.lair, common.units.lair)
	common.next(user, "wire")
end

local denLines = {
	{ npc = N.gupi, text = "Covering fire, coming in hot! Rah!" },
	{ npc = N.dolpi, text = "I've got your back. Hit 'em hard!" },
	{ npc = N.lepi, text = "Sorry, robots! Nothing personal!" },
}

part.portal["pt_talk1"] = function(user: User, _portal: Portal)
	local index = denIndex(user.fieldId)
	local state = common.state(user)
	if index == nil or state == nil or state[`talk{user.fieldId}`] == true then
		return
	end
	local pick = (index - 1) % #denLines + 1
	user:signalInstance("talk", user.fieldId, common.item.coveringFire[pick])
	user:balloonMessage(denLines[pick].text, 3)
end

part.portal["pt_talk2"] = function(user: User, _portal: Portal)
	local state = common.state(user)
	if user.fieldId ~= F.den5 or state == nil or state[`talk{user.fieldId}`] == true then
		return
	end
	user:signalInstance("talk", user.fieldId, common.item.coveringFire[1])
	user:balloonMessage("That's Dargoth up ahead. He runs this den. Take him down!", 4)
end

local function denUsers(instance: Instance): { number }
	local ids: { number } = {}
	for _, fieldId in denOrder do
		local field = instance:field(fieldId)
		if field ~= nil then
			for _, entry in field:users() do
				table.insert(ids, entry.id)
			end
		end
	end
	return ids
end

local function failDenRun(instance: Instance, text: string, warpOut: boolean)
	local state = instance.state
	state.denRunning = false
	state.denFailed = true
	state.denDeadline = nil
	instance:cancelTimer(denTimer)
	for _, id in denUsers(instance) do
		instance:message(id, text)
		if warpOut then
			instance:warp(id, F.landing, 0)
		end
	end
end

part.hooks.mine = {
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = instance.state
		if fieldId == F.den1 and state.denRunning ~= true then
			state.denRunning = true
			state.denFailed = false
			state.denDeadline = os.time() + denRunSeconds
			instance:setTimer(denTimer, denRunSeconds)
		elseif fieldId == F.landing and state.denRunning == true then
			state.denRunning = false
			state.denFailed = true
			state.denDeadline = nil
			instance:cancelTimer(denTimer)
			instance:message(user.id, "The den run is over. Enter the den again to start from the first chamber.")
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == denTimer and instance.state.denRunning == true then
			failDenRun(instance, "The guard shift changed. You slip back to the landing site.", true)
		end
	end,
	onSignal = function(instance: Instance, name: string, characterId: number, a: any, b: any, _c: any, _d: any)
		local state = instance.state
		if name == "landed" then
			state.landed = true
		elseif name == "talk" and type(a) == "number" and state[`talk{a}`] ~= true then
			state[`talk{a}`] = true
			if type(b) == "number" and table.find(common.item.coveringFire, b) ~= nil then
				instance:applyItemEffect(characterId, b)
			end
		elseif name == "denDone" then
			state.denRunning = false
			state.denDeadline = nil
			instance:cancelTimer(denTimer)
		end
	end,
}

part.enter["enter_350011400"] = function(user: User, _field: Field)
	if common.seen(user, common.scene.wireRoute) then
		user:message("Read the Hint Note, then enter the code at the Wire Route Emergency Exit.")
		return
	end
	common.talkScene(user)
	common.say(user, N.lepi, 0, "This is the way to the lower shafts... and it's locked with a keypad. Of course it is.")
	common.say(user, N.dolpi, 1, "People who use keypads always leave the code lying around. Look for a note.")
	common.endScene(user)
	common.markSeen(user, common.scene.wireRoute)
	user:message("Read the Hint Note, then enter the code at the Wire Route Emergency Exit.")
end

part.portal["talk_350011400"] = function(user: User, _portal: Portal)
	local state = common.state(user)
	if state == nil or state.talkKeypad == true then
		return
	end
	user:signalInstance("keypadHint")
	user:balloonMessage("There's a scrap of paper pinned next to that door.", 3)
end

part.npc["numberpad_hint"] = function(npc: Npc, user: User)
	common.screen(user, "memo")
	npc:sayNext("A crumpled note. Someone scribbled #b9610#k on it.", { noEsc = true })
	npc:sayOk("Next to the numbers is a tiny bunny doodle... drawn upside down.", { noEsc = true })
end

part.npc["numberpad_go"] = function(npc: Npc, user: User)
	if user.fieldId ~= F.wireRoute then
		return
	end
	local answer = npc:askNumberKeypad(keypadStart)
	local tries = 1
	while answer ~= keypadCode do
		if answer == "" or tries >= keypadMaxTries then
			return
		end
		answer = npc:askNumberKeypad(keypadWrong)
		tries += 1
	end
	npc:askNumberKeypad(keypadRight)
	common.talkScene(user)
	npcAction(user, N.exitDoor, "vanish")
	user:delay(doorVanishMs)
	common.say(user, N.gupi, 1, "It opened! Rah! The lift is dead, though. Looks like we climb.")
	common.endScene(user)
	core.go(user, F.wireClimb)
end

part.enter["enter_350011410"] = function(user: User, _field: Field)
	if common.seen(user, common.scene.wireClimb) then
		return
	end
	common.talkScene(user)
	common.say(user, N.dolpi, 0, "No power in the shaft. Grab the cable and climb to the top.")
	common.endScene(user)
	common.markSeen(user, common.scene.wireClimb)
end

part.portal["pt_cableUp"] = function(user: User, _portal: Portal)
	core.go(user, F.railway)
end

part.enter["enter_350011420"] = function(user: User, _field: Field)
	if common.seen(user, common.scene.railway) then
		return
	end
	common.talkScene(user)
	common.say(user, N.lepi, 1, "Careful! Some of these cables are stripped bare. If you get zapped and fall, I'll catch... no, I won't. Just don't fall.")
	common.endScene(user)
	common.markSeen(user, common.scene.railway)
end

local function fellPast(user: User, portal: Portal): boolean
	return user.y < portal.y
end

part.portal["pt_ropeUp"] = function(user: User, portal: Portal)
	if common.state(user) == nil then
		return
	end
	user:signalInstance("ropeSave", portal.name)
	if not fellPast(user, portal) then
		user:message("A sturdy stretch of cable. Keep climbing!")
	end
end

local lastFallAt: { [number]: number } = {}

local function freshFall(user: User): boolean
	local now = os.time()
	local last = lastFallAt[user.id]
	if last ~= nil and now - last < wireFallDedupSeconds then
		return false
	end
	lastFallAt[user.id] = now
	return true
end

part.portal["pt_ropeOut"] = function(user: User, portal: Portal)
	local state = common.state(user)
	if state == nil or type(state.ropeSave) ~= "string" or not fellPast(user, portal) or not freshFall(user) then
		return
	end
	user:signalInstance("ropeFall")
	if core.addFailure(user, wireFailKind) < wireFallsBeforeLift then
		user:message("You lost your grip and fell. Grab the cable and climb back up.")
		return
	end
	if core.ask(user, N.lepi, 0, "That was a long fall! Want us to haul you up to the silo on our line?") then
		core.go(user, F.siloArrival)
	end
	user:message("Grab the cable and climb back up.")
end

part.portal["pt_ropeEnd"] = function(user: User, _portal: Portal)
	core.go(user, F.siloArrival)
end

part.hooks.wire = {
	onSignal = function(instance: Instance, name: string, _characterId: number, a: any, _b: any, _c: any, _d: any)
		if name == "ropeSave" and type(a) == "string" then
			instance.state.ropeSave = a
		elseif name == "ropeFall" then
			instance.state.ropeSave = nil
		elseif name == "keypadHint" then
			instance.state.talkKeypad = true
		end
	end,
}

part.enter["enter_350011430"] = function(user: User, _field: Field)
	core.flag(user, Q.siblingsFlag)
	common.talkScene(user)
	common.say(user, N.gupi, 0, "We made it to the silo. Everybody still have all their fingers? Good.")
	common.say(user, N.dolpi, 0, "Listen... chains rattling, further in. That has to be her.")
	common.endScene(user)
	common.next(user, "silo")
end

part.enter["enter_350011440"] = function(user: User, _field: Field)
	if common.seen(user, common.scene.siloChain) then
		common.talkScene(user)
		user:delay(chapterCreateGapMs)
		common.next(user, "escape")
		return
	end
	spawnSiblings(user, 1600, floorY)
	if user.field:findNpc(N.boogies) == 0 then
		user.field:spawnNpc(N.boogies, 1960, -170, { exact = true })
	end
	common.spawn(user, N.flickering, 1300, floorY)
	common.talkScene(user)
	common.say(user, N.dolpi, 1, "Up there! It's Boogies, chained to the ceiling!")
	common.say(user, N.gupi, 0, "Too high to reach. Unless... Brothers! Tower formation!")
	common.say(user, N.lepi, 1, "Not the tower again...")
	core.flag(user, Q.runFlag)
	npcAction(user, N.gupiActor, "tower")
	user:delay(2300)
	npcAction(user, N.gupiActor, "towerEnd")
	common.say(user, N.dolpi, 0, "Climb up on us and hit that chain! Keep hitting until it snaps!")
	common.endScene(user)
	while not core.input(user, 0) do
		if not core.ask(user, N.dolpi, 0, "The chain is still holding. Try again?") then
			user:message("Talk to Epic in the Conference Room when you want to try again.")
			core.go(user, core.hub)
		end
	end
	common.talkScene(user)
	sound(user, "metaldrop")
	npcAction(user, N.boogies, "awake")
	npcAction(user, N.flickering, "light")
	user:delay(2400)
	common.plain(user, N.boogies, "...Black... Heaven... They're almost... ready...")
	common.say(user, N.gupi, 1, "She's out cold, but she's breathing. I've got her.")
	npcAction(user, N.flickering, "lightup")
	user:delay(1500)
	common.spawn(user, N.pulverizer, 2250, floorY)
	npcAction(user, N.pulverizer, "appear")
	sound(user, "crusherMove")
	user:tremble(true, 0, 3)
	user:delay(2600)
	common.say(user, N.lepi, 1, "Um. What is THAT?!")
	common.say(user, N.dolpi, 1, "The Pulverizer! Everybody run!")
	common.endScene(user)
	common.markSeen(user, common.scene.siloChain)
	common.next(user, "escape")
end

local function chaseRetry(user: User)
	common.spawn(user, N.lepiActor, 1850, floorY)
	local pick = core.choice(user, N.lepi, 0, "You're back on your feet! That thing is still out there. Ready to run again?", {
		"Run for it again",
		"Rest in the Conference Room first",
	})
	if pick == 0 then
		core.go(user, F.chase)
	end
	user:message("Talk to Epic in the Conference Room when you want to run again.")
	core.go(user, core.hub)
end

local function startRun(user: User, quest: Quest)
	common.talkScene(user)
	common.say(user, N.lepi, 0, "Keep to the left. Always the left. Those blades will cut you clean in half.")
	common.say(user, N.dolpi, 0, "Falling rocks get marked before they drop. Two seconds, then boom.")
	common.say(user, N.lepi, 1, "And forget potions, the dust clogs everything. Ninety seconds and we're out. Go!")
	common.endScene(user)
	if quest.state == 0 then
		quest:forceStart()
	end
	core.go(user, F.chase)
end

part.enter["enter_350011450"] = function(user: User, _field: Field)
	local run = user:questState(Q.run)
	if run == 2 then
		if user:questState(common.step.boogies) ~= 2 then
			core.go(user, F.dropship)
		end
		core.nextAfterGap(user, common.number, "ereve")
		return
	end
	if run == 1 then
		chaseRetry(user)
		return
	end
	common.spawn(user, N.gupiActor, 1730, floorY)
	common.spawn(user, N.dolpiActor, 1790, floorY)
	common.spawn(user, N.lepiActor, 1850, floorY)
	core.record(user, Q.runFlag, "run", "1")
	if not common.seen(user, common.scene.siloRun) then
		common.talkScene(user)
		common.say(user, N.gupi, 0, "We've got Boogies. Now we just have to not get turned into paste.")
		common.say(user, N.lepi, 0, "There's only one way out: straight down the silo tunnel.")
		common.endScene(user)
		common.markSeen(user, common.scene.siloRun)
	end
	if core.ask(user, N.lepi, 0, "Ready to run for it?") then
		startRun(user, user:quest(Q.run))
		return
	end
	user:message("Talk to Lepi when you're ready to run.")
end

part.quest[Q.run] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		startRun(user, quest)
	end,
}

part.enter["enter_350011500"] = function(user: User, _field: Field)
	local state = common.state(user)
	if state == nil or user:questState(Q.run) ~= 1 then
		return
	end
	local remaining = chaseSeconds
	local deadline = state.chaseDeadline
	if state.chaseRunning == true and type(deadline) == "number" then
		remaining = math.max(1, deadline - os.time())
	end
	user:showClock(remaining)
	user:balloonMessage("Keep left! Don't let the Pulverizer catch you!", 3)
end

part.enter["enter_350011600"] = function(user: User, _field: Field)
	local run = user:quest(Q.run)
	if run.state ~= 1 then
		return
	end
	run:forceComplete()
	common.talkScene(user)
	common.say(user, N.dolpi, 1, "There's the dropship! Jump for it!")
	common.endScene(user)
	direction.begin(user)
	user:forcedInput("left")
	user:delay(cliffRunMs)
	user:forcedInput("none")
	user:delay(cliffFallMs)
	core.go(user, F.dropship)
end

part.enter["enter_350011700"] = function(user: User, _field: Field)
	if user:questState(common.step.boogies) == 2 then
		core.nextAfterGap(user, common.number, "ereve")
		return
	end
	common.talkScene(user)
	common.plain(user, N.boogies, "...Black Heaven... building it... Black Heaven...")
	common.say(user, N.gupi, 0, "She keeps saying that. Black Heaven. Over and over.")
	common.say(user, N.dolpi, 0, "Neinheart will want to hear this. Set course for Ereve!")
	common.me(user, "Black Heaven... What are the Black Wings planning?")
	common.endScene(user)
	common.finishStep(user, common.step.boogies, common.units.boogies)
	common.next(user, "ereve")
end

part.hooks.escape = {
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = instance.state
		if fieldId == F.chase and state.chaseRunning ~= true then
			state.chaseRunning = true
			state.chaseDeadline = os.time() + chaseSeconds
			instance:setTimer(chaseTimer, chaseSeconds)
		elseif fieldId == F.siloRun and state.chaseRunning == true then
			state.chaseRunning = false
			state.chaseDeadline = nil
			instance:cancelTimer(chaseTimer)
			instance:message(user.id, "The Pulverizer caught up with you. Catch your breath and run again.")
		end
	end,
	onTimer = function(instance: Instance, name: string)
		local state = instance.state
		if name ~= chaseTimer or state.chaseRunning ~= true then
			return
		end
		state.chaseRunning = false
		state.chaseDeadline = nil
		local field = instance:field(F.chase)
		if field == nil then
			return
		end
		for _, entry in field:users() do
			if entry.alive then
				instance:warp(entry.id, F.cliff, 0)
			end
		end
	end,
}

return part
